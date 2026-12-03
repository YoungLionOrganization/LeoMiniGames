#!/usr/bin/env bash
set -euo pipefail
umask 077
tag="$1"
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
: "${FLATPAK_GPG_PRIVATE_KEY:?}" "${FLATPAK_GPG_FINGERPRINT:?}" "${R2_ENDPOINT:?}" "${R2_BUCKET_NAME:?}" "${AWS_ACCESS_KEY_ID:?}" "${AWS_SECRET_ACCESS_KEY:?}"
[[ "$PACKAGE_REPOSITORY_URL" == https://packages.younglion.xyz ]]
[[ "$FLATPAK_GPG_FINGERPRINT" =~ ^[a-fA-F0-9]{40}$ ]]
export GNUPGHOME=$(mktemp -d)
trap 'gpgconf --kill gpg-agent; rm -rf "$GNUPGHOME"' EXIT
case "$FLATPAK_GPG_PRIVATE_KEY" in
  *"BEGIN PGP"*) printf '%s\n' "$FLATPAK_GPG_PRIVATE_KEY";;
  *) printf '%s' "$FLATPAK_GPG_PRIVATE_KEY" | base64 -d;;
esac | gpg --batch --import
gpg --batch --list-secret-keys "$FLATPAK_GPG_FINGERPRINT" >/dev/null
# Warm the signing agent without printing the passphrase.
printf '%s\n' "${FLATPAK_GPG_PASSPHRASE:-}" | gpg --batch --yes --pinentry-mode loopback --passphrase-fd 0 --local-user "$FLATPAK_GPG_FINGERPRINT" --detach-sign --output "$GNUPGHOME/probe.sig" /dev/null
for arch in x86_64 aarch64; do
  flatpak build-sign --arch="$arch" --gpg-sign="$FLATPAK_GPG_FINGERPRINT" --gpg-homedir="$GNUPGHOME" out/repo xyz.younglion.leominigames
done
flatpak build-update-repo --gpg-sign="$FLATPAK_GPG_FINGERPRINT" --gpg-homedir="$GNUPGHOME" out/repo
gpg --batch --export "$FLATPAK_GPG_FINGERPRINT" > out/repo/younglion.gpg
prefix="leominigames/releases/$tag/extended/$GITHUB_RUN_ID-$GITHUB_RUN_ATTEMPT/flatpak"
aws s3 sync out/repo "s3://$R2_BUCKET_NAME/$prefix" --endpoint-url "$R2_ENDPOINT" --only-show-errors --no-follow-symlinks
flatpak remote-add --user --gpg-import=out/repo/younglion.gpg younglion-verification "$PACKAGE_REPOSITORY_URL/$prefix"
for arch in x86_64 aarch64; do
  flatpak remote-info --user --arch="$arch" younglion-verification xyz.younglion.leominigames
done
echo "Signed Flatpak remote verified: $PACKAGE_REPOSITORY_URL/$prefix" >> "$GITHUB_STEP_SUMMARY"
