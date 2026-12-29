#!/usr/bin/env bash
set -euo pipefail
APK="${1:?usage: android_smoke_test.sh APK [output-directory]}"
OUT="${2:-android-smoke}"
APP_ID=xyz.younglion.leominigames
mkdir -p "$OUT"
adb wait-for-device
adb shell getprop ro.product.cpu.abilist > "$OUT/device-abis.txt"
adb shell getprop ro.build.version.sdk > "$OUT/device-api.txt"
sha256sum "$APK" | tee "$OUT/apk-sha256.txt"
adb install -r "$APK"
# API 35 may apply navigation and palette overlays to a newly installed APK
# after adb install returns. Sampling before installation misses this window
# and QtActivity can be recreated before its first interactive frame.
if [[ "$(tr -d '\r' < "$OUT/device-api.txt")" == 35 ]]; then
  previous=''
  stable=0
  for attempt in $(seq 1 15); do
    current="$(timeout 5 adb shell cmd overlay list --user 0 android | tr -d '\r')"
    printf '%s\n' "$current" > "$OUT/overlays-$attempt.txt"
    if [[ "$current" == *'[x]'* && "$current" == "$previous" ]]; then
      stable=$((stable + 1))
      if (( stable >= 3 )); then break; fi
    else
      stable=0
    fi
    previous="$current"
    sleep 2
  done
  if (( stable < 3 )); then
    echo 'Android system overlays did not stabilize before launch.' >&2
    exit 1
  fi
fi
adb logcat -c
adb shell am force-stop "$APP_ID"
ACTIVITY="$(adb shell cmd package resolve-activity --brief "$APP_ID" | tr -d '\r' | tail -n 1)"
[[ "$ACTIVITY" == "$APP_ID/"* ]] || { echo 'Launch activity could not be resolved.' >&2; exit 1; }
adb shell am start -W -n "$ACTIVITY" > "$OUT/launch.txt"
# This delay is a bounded application launch observation window.
sleep 10
adb logcat -d > "$OUT/logcat.txt"
adb shell pidof "$APP_ID" > "$OUT/pid.txt" || true
python3 "$(dirname "$0")/validate_android_logcat.py" "$OUT/logcat.txt" "$OUT/pid.txt"

python3 "$(dirname "$0")/android_interaction.py" "$OUT"
adb logcat -d > "$OUT/interactive-logcat.txt"
adb shell pidof "$APP_ID" > "$OUT/interactive-pid.txt"
cmp "$OUT/pid.txt" "$OUT/interactive-pid.txt"
python3 "$(dirname "$0")/validate_android_logcat.py" "$OUT/interactive-logcat.txt" "$OUT/interactive-pid.txt"

# Use the actual installed Qt/OpenSSL backend, not host curl or an ELF-only test.
launch_tls_probe() {
  adb shell am force-stop "$APP_ID"
  adb logcat -c
  adb shell am start -W -n "$ACTIVITY" --ez xyz.younglion.leominigames.tlsSmokeTest true > "$OUT/tls-launch.txt"
}
dns_retries=0
launch_tls_probe
# Allow both sequential JSON requests their 30-second deadlines.
for attempt in $(seq 1 70); do
  adb logcat -d > "$OUT/tls-logcat.txt"
  if grep -Fq 'PASS: HTTPS catalog probe; certificate validated;' "$OUT/tls-logcat.txt"; then
    echo 'PASS: installed APK completed a certificate-validated HTTPS catalog request'
    exit 0
  fi
  if grep -Eq 'FAIL: TLS backend unavailable|FAIL: HTTPS catalog probe' "$OUT/tls-logcat.txt"; then
    # A freshly booted emulator can report HostNotFound before DNS is ready.
    # Restart only this probe and retain the original polling bound.
    if (( dns_retries < 2 && attempt < 40 )) &&
       grep -Fq 'FAIL: HTTPS catalog probe: Host leominigames.younglion.xyz not found HTTP 0 encrypted= false' "$OUT/tls-logcat.txt" &&
       ! grep -Fq 'FAIL: TLS backend unavailable' "$OUT/tls-logcat.txt"; then
      dns_retries=$((dns_retries + 1))
      cp "$OUT/tls-logcat.txt" "$OUT/tls-dns-$dns_retries.txt"
      echo "Catalog DNS unavailable, retrying installed APK probe ($dns_retries/2)" >&2
      sleep "$((dns_retries * 2))"
      launch_tls_probe
      continue
    fi
    cat "$OUT/tls-logcat.txt"
    exit 1
  fi
  sleep 1
done
echo 'Android TLS probe did not report success; inspect tls-logcat.txt' >&2
exit 1
