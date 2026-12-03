#!/usr/bin/env bash
# Upload only LeoMiniGames' release sources using an authenticated osc client.
# A runservice token alone is intentionally not accepted for source writes.
set -euo pipefail
project="$1"
package="$2"
version="$3"
bundle=$(realpath "$4")
[[ "$project" =~ ^[A-Za-z0-9:._-]+$ && "$package" =~ ^[A-Za-z0-9._-]+$ ]]
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
archive="leominigames-$version.tar.gz"
spec=leominigames.spec
test -f "$bundle/$archive"
test -f "$bundle/$spec"
command -v osc >/dev/null
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
client=(osc -A https://api.opensuse.org)
if [[ -n "${OBS_SOURCE_CONFIG_FILE:-}" ]]; then
  client+=(--config "$OBS_SOURCE_CONFIG_FILE")
fi
meta="/source/$project/$package/_meta"
if ! "${client[@]}" api "$meta" > "$scratch/meta.xml" 2> "$scratch/error"; then
  if ! grep -Eqi '404|unknown_package|not found' "$scratch/error"; then
    cat "$scratch/error" >&2
    exit 1
  fi
  printf '<package name="%s" project="%s"><title>LeoMiniGames</title><description>Modular Qt mini-game platform</description></package>\n' "$package" "$project" > "$scratch/meta.xml"
  "${client[@]}" api -X PUT -T "$scratch/meta.xml" "$meta"
fi
cd "$scratch"
"${client[@]}" checkout "$project" "$package"
cd "$project/$package"
# Do not overwrite a package that is maintained by a different source mechanism.
if [[ -e _service || -e _link ]]; then
  echo "Existing OBS package uses a source service or link; refusing to replace it." >&2
  exit 1
fi
shopt -s nullglob
for old in leominigames-*.tar.gz; do
  if [[ "$old" != "$archive" && "$old" =~ ^leominigames-[0-9]+\.[0-9]+\.[0-9]+\.tar\.gz$ ]]; then
    "${client[@]}" rm "$old"
  fi
done
for file in "$archive" "$spec"; do
  existed=false
  [[ ! -e "$file" ]] || existed=true
  cp "$bundle/$file" "$file"
  if [[ "$existed" == false ]]; then
    "${client[@]}" add "$file"
  fi
done
if [[ -n "$("${client[@]}" status)" ]]; then
  "${client[@]}" commit -m "Publish LeoMiniGames v$version"
fi
echo "OBS source revision submitted: https://build.opensuse.org/package/show/$project/$package"
