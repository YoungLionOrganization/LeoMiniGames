#!/usr/bin/env bash
# Host-side comparison only. Never replaces the actual Android TLS test.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
version=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$root/release/release.json")
headers=$(mktemp)
trap 'rm -f "$headers"' EXIT
status=0
curl --silent --show-error --connect-timeout 10 --max-time 25 \
  --proto '=https' --user-agent "LeoMiniGames/$version" \
  --header 'Accept: application/json' --output /dev/null \
  --dump-header "$headers" --write-out 'HTTP %{http_code}; TLS verify %{ssl_verify_result}\n' \
  'https://leominigames.younglion.xyz/api/v1/mods?limit=1' || status=$?
grep -Ei '^(HTTP/|Server:|CF-Ray:|CF-Mitigated:|Content-Type:)' "$headers" || true
printf 'curl exit status: %s\n' "$status"
# Preserve the original emulator result; this step is diagnostic, not a gate.
