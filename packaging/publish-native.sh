#!/usr/bin/env bash
set -euo pipefail
umask 077
channel="$1"
tag="$2"
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
: "${R2_ENDPOINT:?}" "${R2_BUCKET_NAME:?}" "${PACKAGE_REPOSITORY_URL:?}" "${AWS_ACCESS_KEY_ID:?}" "${AWS_SECRET_ACCESS_KEY:?}"
[[ "$PACKAGE_REPOSITORY_URL" == https://packages.younglion.xyz ]]
case "$channel" in
  arch)
    : "${PACMAN_GPG_PRIVATE_KEY:?}" "${PACMAN_GPG_FINGERPRINT:?}" "${PACMAN_REPO_NAME:?}"
    [[ "$PACMAN_REPO_NAME" =~ ^[a-zA-Z0-9_-]+$ ]]
    [[ "$PACMAN_GPG_FINGERPRINT" =~ ^[a-fA-F0-9]{40}$ ]]
    docker run --rm -e PACMAN_GPG_PRIVATE_KEY -e PACMAN_GPG_PASSPHRASE -e PACMAN_GPG_FINGERPRINT -e PACMAN_REPO_NAME -v "$PWD/out:/out" archlinux:base-devel bash -euc '
      pacman -Syu --noconfirm --needed gnupg
      export GNUPGHOME=$(mktemp -d)
      trap "rm -rf $GNUPGHOME" EXIT
      case "$PACMAN_GPG_PRIVATE_KEY" in
        *"BEGIN PGP"*) printf "%s\n" "$PACMAN_GPG_PRIVATE_KEY";;
        *) printf "%s" "$PACMAN_GPG_PRIVATE_KEY" | base64 -d;;
      esac | gpg --batch --import
      gpg --batch --list-secret-keys "$PACMAN_GPG_FINGERPRINT" >/dev/null
      cd /out
      for pkg in *.pkg.tar.zst; do
        printf "%s\n" "${PACMAN_GPG_PASSPHRASE:-}" | gpg --batch --yes --pinentry-mode loopback --passphrase-fd 0 --local-user "$PACMAN_GPG_FINGERPRINT" --detach-sign "$pkg"
        gpg --batch --verify "$pkg.sig" "$pkg"
      done
      repo-add --include-sigs "$PACMAN_REPO_NAME.db.tar.gz" ./*.pkg.tar.zst
      for item in "$PACMAN_REPO_NAME.db" "$PACMAN_REPO_NAME.files"; do
        cp --dereference "$item" "$item.tmp"; mv -f "$item.tmp" "$item"
        printf "%s\n" "${PACMAN_GPG_PASSPHRASE:-}" | gpg --batch --yes --pinentry-mode loopback --passphrase-fd 0 --local-user "$PACMAN_GPG_FINGERPRINT" --detach-sign "$item"
        gpg --batch --verify "$item.sig" "$item"
      done
      gpg --armor --export "$PACMAN_GPG_FINGERPRINT" > pacman.asc
      chmod -R a+rX /out
    '
    arch=x86_64
    ;;
  alpine)
    : "${APK_SIGNING_KEY_NAME:?}"
    test -f "out/$APK_SIGNING_KEY_NAME"
    test -f out/APKINDEX.tar.gz
    arch=$(uname -m)
    ;;
  *) exit 2 ;;
esac
# Each app has its own snapshot; never replace the shared organization index.
prefix="leominigames/releases/$tag/extended/$GITHUB_RUN_ID-$GITHUB_RUN_ATTEMPT/$channel/$arch"
for file in out/*; do
  test -f "$file"
  filename=${file##*/}
  aws s3 cp "$file" "s3://$R2_BUCKET_NAME/$prefix/$filename" --endpoint-url "$R2_ENDPOINT" --only-show-errors
  curl --fail --silent --show-error --retry 5 "$PACKAGE_REPOSITORY_URL/$prefix/$filename" -o /tmp/younglion-verify
  cmp "$file" /tmp/younglion-verify
done
echo "Published and verified: $PACKAGE_REPOSITORY_URL/$prefix/" >> "$GITHUB_STEP_SUMMARY"
