#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:?usage: android_build_with_retry.sh <build-dir> <target>}"
TARGET="${2:?usage: android_build_with_retry.sh <build-dir> <target>}"
MAX_ATTEMPTS="${LMG_ANDROID_BUILD_RETRIES:-5}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
[[ -d "$BUILD_DIR" ]] || { echo "Android build directory not found: $BUILD_DIR" >&2; exit 2; }
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"
# Both CI and release packaging call this helper. Keep Qt's already aligned
# native libraries intact when Android Gradle Plugin assembles APKs and AABs.
# The isolated Gradle home keeps this override out of other projects.
export GRADLE_USER_HOME="$BUILD_DIR/.lmg-gradle-home"
mkdir -p "$GRADLE_USER_HOME/init.d"
cp "$ROOT/tools/ci/preserve_android_native_alignment.gradle" \
   "$GRADLE_USER_HOME/init.d/preserve_android_native_alignment.gradle"

if ! [[ "$MAX_ATTEMPTS" =~ ^[1-9][0-9]?$ ]] || (( MAX_ATTEMPTS > 10 )); then
  echo "Invalid LMG_ANDROID_BUILD_RETRIES: $MAX_ATTEMPTS" >&2
  exit 64
fi

is_rate_limited() {
  grep -Eqi 'status code 429|HTTP response code: 429|HTTP/[0-9.]+ 429|429 Too Many Requests' "$1"
}

is_transient_gradle_failure() {
  local log="$1"
  # Gradle also reports "Could not GET" for permanent client errors.
  if grep -Eqi '(status code |HTTP response code: |HTTP/[0-9.]+ )(400|401|403|404|410)([^0-9]|$)' "$log"; then
    return 1
  fi
  is_rate_limited "$log" || grep -Eqi \
    'gradle-distributions|services\.gradle\.org/distributions|github\.com/gradle/gradle-distributions|Server returned HTTP response code: 5[0-9]{2}|HTTP/[0-9.]+ 5[0-9]{2}|status code 5[0-9]{2}|Read timed out|Connection reset|Connection refused|Temporary failure|Could not GET|Could not HEAD|Remote host terminated the handshake' \
    "$log"
}

cleanup_partial_gradle_downloads() {
  local gradle_home="${GRADLE_USER_HOME:-$HOME/.gradle}"
  local dists="$gradle_home/wrapper/dists"
  [[ -d "$dists" ]] || return 0
  find "$dists" -type f \( -name '*.part' -o -name '*.lck' \) -print -delete 2>/dev/null || true
}

attempt=1
while (( attempt <= MAX_ATTEMPTS )); do
  log="${RUNNER_TEMP:-${TMPDIR:-/tmp}}/lmg-android-${TARGET}-attempt-${attempt}.log"
  echo "[Android build] target=$TARGET attempt=$attempt/$MAX_ATTEMPTS"

  set +e
  cmake --build "$BUILD_DIR" --target "$TARGET" --parallel 2>&1 | tee "$log"
  rc=${PIPESTATUS[0]}
  set -e

  if (( rc == 0 )); then
    exit 0
  fi

  if (( attempt >= MAX_ATTEMPTS )) || ! is_transient_gradle_failure "$log"; then
    echo "Android build failed with a non-retryable error (or retry budget exhausted)." >&2
    exit "$rc"
  fi

  echo "Transient Gradle/network failure detected; cleaning partial wrapper downloads before retry." >&2
  cleanup_partial_gradle_downloads
  if is_rate_limited "$log"; then
    # Exponential cooldown plus jitter avoids synchronized retries across ABIs.
    delay=$((30 * (2 ** (attempt - 1))))
    if (( delay > 240 )); then delay=240; fi
    # Only accept explicit delta-seconds. Avoid shell arithmetic on raw log text.
    retry_after=$(awk '
      tolower($1) == "retry-after:" && NF == 2 {
        sub(/\r$/, "", $2)
        if ($2 ~ /^[0-9]+$/ && $2 + 0 > largest) largest = $2 + 0
      }
      END { print (largest > 240 ? 241 : largest + 0) }
    ' "$log")
    if (( retry_after > 240 )); then
      echo "HTTP 429: Retry-After exceeds the 240s cooldown budget." >&2
      exit "$rc"
    fi
    if (( retry_after > delay )); then delay=$retry_after; fi
    delay=$((delay + RANDOM % 16))
    echo "HTTP 429: cooling down for ${delay}s before retry." >&2
  else
    delay=$((attempt * 10))
  fi
  sleep "$delay"
  ((attempt += 1))
done

exit 1
