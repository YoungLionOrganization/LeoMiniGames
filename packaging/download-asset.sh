#!/usr/bin/env bash
set -euo pipefail
tag="${1:?tag}" name="${2:?asset}" output="${3:?output}"
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ && "$name" =~ ^[A-Za-z0-9._-]+$ ]]
test ! -e "$output"
release=$(gh api "repos/$GITHUB_REPOSITORY/releases/tags/$tag")
jq -e --arg tag "$tag" '.tag_name == $tag and (.draft | not) and (.prerelease | not) and (.published_at != null)' <<< "$release" >/dev/null
digest=$(jq -er --arg name "$name" '[.assets[] | select(.name == $name and .state == "uploaded")] | if length == 1 then .[0].digest else error("asset unavailable") end' <<< "$release")
[[ "$digest" =~ ^sha256:[a-f0-9]{64}$ ]]
gh release download "$tag" --repo "$GITHUB_REPOSITORY" --pattern "$name" --output "$output"
printf '%s  %s\n' "${digest#sha256:}" "$output" | sha256sum --check
