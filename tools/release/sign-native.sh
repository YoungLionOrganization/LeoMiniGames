#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
umask 077

fail() {
    printf '%s\n' "$*" >&2
    exit 1
}

[[ $# == 2 ]] || fail "Usage: sign-native.sh asset-directory output-directory"
assets=$(realpath -e -- "$1")
output=$(realpath -m -- "$2")
[[ -d $assets && ! -e $output && ! -L $2 ]] || fail "Provide an asset directory and a new output path"

for tool in apt-ftparchive dpkg-deb dpkg-scanpackages gzip gpg gpgconf gpgv rpm rpmsign rpmkeys createrepo_c; do
    command -v "$tool" >/dev/null || fail "Missing builder tool $tool"
done

shopt -s nullglob
deb_files=("$assets"/*.deb)
rpm_files=("$assets"/*.rpm)
(("${#deb_files[@]}" > 0 && "${#rpm_files[@]}" > 0)) || fail "The release must contain Debian and RPM packages"

: "${APT_GPG_PRIVATE_KEY:?APT signing key is required}"
: "${RPM_GPG_PRIVATE_KEY:?RPM signing key is required}"
: "${RPM_GPG_FINGERPRINT:?RPM signing fingerprint is required}"

scratch=$(mktemp -d /tmp/leominigames-native.XXXXXXXX)
trap 'gpgconf --homedir "$scratch/apt-gpg" --kill gpg-agent || true
      gpgconf --homedir "$scratch/rpm-gpg" --kill gpg-agent || true
      rm -rf -- "$scratch"' EXIT
apt_home="$scratch/apt-gpg"
rpm_home="$scratch/rpm-gpg"
mkdir "$apt_home" "$rpm_home"
mkdir -p "$scratch/tree"/{apt,rpm}
apt_root="$scratch/tree/apt"
rpm_root="$scratch/tree/rpm"

save_key() {
    local key=$1 destination=$2
    if [[ $key == *'-----BEGIN PGP PRIVATE KEY BLOCK-----'* ]]; then
        printf '%s\n' "$key" >"$destination"
    else
        printf '%s' "$key" | base64 --decode >"$destination"
    fi
}

save_key "$APT_GPG_PRIVATE_KEY" "$scratch/apt.key"
save_key "$RPM_GPG_PRIVATE_KEY" "$scratch/rpm.key"
printf '%s\n' "${APT_GPG_PASSPHRASE:-}" >"$scratch/apt.pass"
printf '%s\n' "${RPM_GPG_PASSPHRASE:-}" >"$scratch/rpm.pass"
unset APT_GPG_PRIVATE_KEY RPM_GPG_PRIVATE_KEY APT_GPG_PASSPHRASE RPM_GPG_PASSPHRASE

import_key() {
    local home=$1 source=$2 fingerprints
    gpg --homedir "$home" --batch --import "$source" >&2
    rm -- "$source"
    fingerprints=$(gpg --homedir "$home" --batch --with-colons --list-secret-keys |
        awk -F: '$1 == "sec" { primary = 1; next } $1 == "fpr" && primary { print $10; primary = 0 }')
    [[ $fingerprints =~ ^([A-F0-9]{40}|[A-F0-9]{64})$ ]] || fail "Expected exactly one primary signing key"
    printf '%s\n' "$fingerprints"
}

apt_fingerprint=$(import_key "$apt_home" "$scratch/apt.key")
rpm_fingerprint=$(import_key "$rpm_home" "$scratch/rpm.key")
[[ $rpm_fingerprint == "${RPM_GPG_FINGERPRINT^^}" ]] || fail "Imported RPM key does not match the configured fingerprint"
if [[ -n ${APT_GPG_FINGERPRINT:-} ]]; then
    [[ $apt_fingerprint == "${APT_GPG_FINGERPRINT^^}" ]] || fail "Imported APT key does not match the configured fingerprint"
fi
sign() {
    local home=$1 fingerprint=$2 password_file=$3
    shift 3
    gpg --homedir "$home" --batch --pinentry-mode loopback --passphrase-file "$password_file" \
        --digest-algo SHA256 --local-user "$fingerprint" "$@"
}

declare -A apt_arches=() rpm_arches=()
for package in "${deb_files[@]}"; do
    [[ -f $package && ! -L $package ]] || fail "Expected regular Debian package"
    name=$(dpkg-deb --field "$package" Package)
    arch=$(dpkg-deb --field "$package" Architecture)
    [[ $name == leominigames && $arch =~ ^(amd64|arm64)$ ]] || fail "Unexpected Debian package metadata"
    apt_arches[$arch]=1
    mkdir -p "$apt_root/pool/$arch"
    cp -- "$package" "$apt_root/pool/$arch/"
done

for package in "${rpm_files[@]}"; do
    [[ -f $package && ! -L $package ]] || fail "Expected regular RPM package"
    name=$(rpm -qp --queryformat '%{NAME}' "$package")
    arch=$(rpm -qp --queryformat '%{ARCH}' "$package")
    [[ $name == leominigames && $arch =~ ^(x86_64|aarch64)$ ]] || fail "Unexpected RPM package metadata"
    rpm_arches[$arch]=1
    mkdir -p "$rpm_root/$arch/Packages"
    cp -- "$package" "$rpm_root/$arch/Packages/"
done

printf '%s\n' "${!apt_arches[@]}" | sort >"$scratch/apt-arches"
mapfile -t sorted_apt_arches <"$scratch/apt-arches"
(
    cd "$apt_root"
    for arch in "${sorted_apt_arches[@]}"; do
        directory="dists/stable/main/binary-$arch"
        mkdir -p "$directory"
        dpkg-scanpackages --multiversion "pool/$arch" >"$directory/Packages"
        gzip -n -c "$directory/Packages" >"$directory/Packages.gz"
    done

    apt-ftparchive \
        -o APT::FTPArchive::Release::Origin=YoungLion \
        -o 'APT::FTPArchive::Release::Label=LeoMiniGames' \
        -o APT::FTPArchive::Release::Suite=stable \
        -o APT::FTPArchive::Release::Codename=stable \
        -o "APT::FTPArchive::Release::Architectures=${sorted_apt_arches[*]}" \
        -o APT::FTPArchive::Release::Components=main \
        release dists/stable >"$scratch/apt.Release"
    mv -- "$scratch/apt.Release" dists/stable/Release

    sign "$apt_home" "$apt_fingerprint" "$scratch/apt.pass" --clearsign \
        --output dists/stable/InRelease dists/stable/Release
    sign "$apt_home" "$apt_fingerprint" "$scratch/apt.pass" --armor --detach-sign \
        --output dists/stable/Release.gpg dists/stable/Release
    gpg --homedir "$apt_home" --batch --armor --export "$apt_fingerprint" >signing-key.asc
    gpg --homedir "$apt_home" --batch --export "$apt_fingerprint" >"$scratch/apt-public.gpg"
    gpgv --keyring "$scratch/apt-public.gpg" dists/stable/InRelease
    gpgv --keyring "$scratch/apt-public.gpg" dists/stable/Release.gpg dists/stable/Release
)

gpg --homedir "$rpm_home" --batch --armor --export "$rpm_fingerprint" >"$rpm_root/signing-key.asc"
gpg --homedir "$rpm_home" --batch --export "$rpm_fingerprint" >"$scratch/rpm-public.gpg"
rpmkeys --dbpath "$scratch/rpmdb" --import "$rpm_root/signing-key.asc"
for arch in "${!rpm_arches[@]}"; do
    directory="$rpm_root/$arch"
    packages=("$directory/Packages"/*.rpm)
    GNUPGHOME="$rpm_home" rpmsign \
        --define "__gpg $(command -v gpg)" \
        --define "_gpg_name $rpm_fingerprint" \
        --define "_gpg_digest_algo sha256" \
        --define "_gpg_sign_cmd_extra_args --batch --pinentry-mode loopback --passphrase-file $scratch/rpm.pass" \
        --addsign "${packages[@]}"
    rpmkeys --dbpath "$scratch/rpmdb" --define "_pkgverify_level signature" --checksig "${packages[@]}"
    createrepo_c --checksum sha256 "$directory"
    index="$directory/repodata/repomd.xml"
    sign "$rpm_home" "$rpm_fingerprint" "$scratch/rpm.pass" --armor --detach-sign \
        --output "$index.asc" "$index"
    gpgv --keyring "$scratch/rpm-public.gpg" "$index.asc" "$index"
done

chmod -R a+rX "$scratch/tree"
mkdir -p -- "$(dirname -- "$output")"
mv -T -- "$scratch/tree" "$output"
