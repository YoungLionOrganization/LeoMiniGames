#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
set -euo pipefail
: "${1:?usage: install_android_sdk.sh package ...}"

for attempt in 1 2 3; do
  if sdkmanager "$@"; then exit 0; else status=$?; fi
  echo "Android SDK installation failed (attempt $attempt/3): $*" >&2
  if (( attempt == 3 )); then exit "$status"; fi
  sleep "$((attempt * 10))"
done
