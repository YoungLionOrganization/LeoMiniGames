#!/usr/bin/env bash
set -euo pipefail
umask 077
case "$1" in
  copr)
    : "${COPR_CONFIG:?Missing COPR_CONFIG}"
    if [[ "${COPR_PROJECT:-}" != */* ]]; then
      : "${COPR_OWNER:?Missing COPR_OWNER or fully qualified COPR_PROJECT}"
      COPR_PROJECT="$COPR_OWNER/${COPR_PROJECT:-leominigames}"
    fi
    export COPR_PROJECT
    [[ "$COPR_PROJECT" =~ ^@?[a-zA-Z0-9._-]+/[a-zA-Z0-9._-]+$ ]]
    docker run --rm -e COPR_CONFIG -e COPR_PROJECT -v "$PWD/out:/out:ro" fedora:43 bash -euc '
      dnf -y install copr-cli
      mkdir -p ~/.config
      printf "%s\n" "$COPR_CONFIG" > ~/.config/copr
      chmod 600 ~/.config/copr
      python3 - << "PY"
import os
from copr.v3 import Client
from copr.v3.exceptions import CoprNoResultException

owner, project = os.environ["COPR_PROJECT"].split("/", 1)
client = Client.create_from_config_file()
try:
    client.project_proxy.get(ownername=owner, projectname=project)
except CoprNoResultException:
    print(f"Creating missing COPR project {owner}/{project}")
    client.project_proxy.add(
        ownername=owner, projectname=project,
        chroots=["fedora-43-x86_64", "fedora-43-aarch64"],
        description="Stable YoungLion application releases",
        homepage="https://younglion.xyz",
        exist_ok=True,
    )
PY
      copr-cli build "$COPR_PROJECT" /out/*.src.rpm
    '
    echo "COPR build command completed; verify the public project package list." >> "$GITHUB_STEP_SUMMARY"
    ;;
  ppa)
    : "${LAUNCHPAD_PPA:?Missing LAUNCHPAD_PPA owner/archive}" "${LAUNCHPAD_GPG_PRIVATE_KEY:?}" "${LAUNCHPAD_GPG_FINGERPRINT:?}"
    target=${LAUNCHPAD_PPA#ppa:}
    [[ "$target" =~ ^[a-zA-Z0-9+._-]+/[a-zA-Z0-9+._-]+$ ]]
    [[ "$LAUNCHPAD_GPG_FINGERPRINT" =~ ^([a-fA-F0-9]{40}|[a-fA-F0-9]{16})$ ]]
    export GNUPGHOME=$(mktemp -d)
    trap 'rm -rf "$GNUPGHOME"' EXIT
    case "$LAUNCHPAD_GPG_PRIVATE_KEY" in
      *"BEGIN PGP"*) printf "%s\n" "$LAUNCHPAD_GPG_PRIVATE_KEY";;
      *) printf "%s" "$LAUNCHPAD_GPG_PRIVATE_KEY" | base64 -d;;
    esac | gpg --batch --import
    gpg --batch --list-secret-keys "$LAUNCHPAD_GPG_FINGERPRINT" >/dev/null
    printf '%s\n' "${LAUNCHPAD_GPG_PASSPHRASE:-}" > "$GNUPGHOME/passphrase"
    cat > "$GNUPGHOME/gpg-wrapper" <<'EOF'
#!/bin/sh
exec gpg --batch --pinentry-mode loopback --passphrase-file "$GNUPGHOME/passphrase" "$@"
EOF
    chmod 700 "$GNUPGHOME/gpg-wrapper"
    changes=(out/*_source.changes)
    test "${#changes[@]}" -eq 1
    debsign -k"$LAUNCHPAD_GPG_FINGERPRINT" -p"$GNUPGHOME/gpg-wrapper" "${changes[0]}"
    # Verify the generated signatures directly before attempting remote upload.
    gpg --batch --verify "${changes[0]}"
    descriptors=(out/*.dsc)
    [[ "${#descriptors[@]}" == 1 ]]
    gpg --batch --verify "${descriptors[0]}"
    dput "ppa:$target" "${changes[0]}"
    echo "Launchpad upload submitted; source acceptance and binary publication are asynchronous: https://launchpad.net/~${target%/*}/+archive/ubuntu/${target#*/}" >> "$GITHUB_STEP_SUMMARY"
    ;;
  obs)
    : "${OBS_TRIGGER_TOKEN:?Missing OBS_TRIGGER_TOKEN}" "${OBS_PROJECT:?Missing OBS_PROJECT}" "${OBS_PACKAGE:?Missing OBS_PACKAGE}"
    [[ "$OBS_PROJECT" =~ ^[a-zA-Z0-9:._-]+$ && "$OBS_PACKAGE" =~ ^[a-zA-Z0-9._-]+$ ]]
    # A runservice token cannot create source packages or upload spec files.
    response=$(mktemp)
    trap 'rm -f "$response"' EXIT
    code=$(curl --silent --show-error --output "$response" --write-out '%{http_code}' --request POST \
      --header "Authorization: Token $OBS_TRIGGER_TOKEN" \
      "https://api.opensuse.org/trigger/runservice?project=$OBS_PROJECT&package=$OBS_PACKAGE")
    if [[ "$code" == 404 ]] && grep -q 'unknown_package' "$response"; then
      echo "::error::OBS package $OBS_PROJECT/$OBS_PACKAGE does not exist. Download the obs-source artifact and use packaging/obs/upload-source.sh with authenticated osc, or configure OBS_SOURCE_CONFIG for automatic source upload."
      echo "OBS publication blocked: source package must be created using source-write credentials, not a runservice token." >> "$GITHUB_STEP_SUMMARY"
      exit 1
    fi
    if [[ ! "$code" =~ ^2[0-9][0-9]$ ]]; then
      cat "$response" >&2
      echo "::error::OBS service trigger returned HTTP $code"
      exit 1
    fi
    echo "OBS source service requested; package build/publication not yet verified: https://build.opensuse.org/package/show/$OBS_PROJECT/$OBS_PACKAGE" >> "$GITHUB_STEP_SUMMARY"
    ;;
  *) exit 2 ;;
esac
