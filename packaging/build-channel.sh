#!/usr/bin/env bash
set -euo pipefail
umask 022
channel="$1"
version="$2"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name=leominigames
mkdir -p work out
# The official source ZIP excludes backend deployment material; source stores must too.
git -C source archive --format=tar.gz --prefix="$name-$version/" HEAD -- . ':(exclude)deployment' > "work/$name-$version.tar.gz"
case "$channel" in
  arch)
    # Reuse the exact release package rather than rebuilding the tested payload.
    test -f "out/leominigames-$version-1-x86_64.pkg.tar.zst"
    ;;
  alpine)
    cp automation/packaging/alpine/APKBUILD work/
    sed -i "s/VERSION_PLACEHOLDER/$version/" work/APKBUILD
    docker run --rm -e APK_SIGNING_PRIVATE_KEY -e APK_SIGNING_PUBLIC_KEY -e APK_SIGNING_KEY_NAME -v "$PWD/work:/work" -v "$PWD/out:/out" alpine:3.23 sh -euc '
      apk add alpine-sdk sudo cmake ninja qt6-qtbase-dev qt6-qtdeclarative-dev qt6-qtmultimedia-dev qt6-qtsvg-dev libsecret-dev pkgconf qt6-qtmultimedia-ffmpeg qt6-qtwayland qt6-qtimageformats font-dejavu
      adduser -D builder
      addgroup builder abuild
      printf "builder ALL=(ALL) NOPASSWD: ALL\n" > /etc/sudoers.d/builder
      chown -R builder:builder /work /out
      cd /work
      if [ -n "${APK_SIGNING_PRIVATE_KEY:-}" ]; then
        keyname="${APK_SIGNING_KEY_NAME:-younglion.rsa.pub}"
        case "$keyname" in *[!a-zA-Z0-9._-]*|*.pub.pub) exit 2;; esac
        case "$keyname" in *.rsa.pub) ;; *) exit 2;; esac
        mkdir -p /home/builder/.abuild
        key="/home/builder/.abuild/${keyname%.pub}"
        umask 077
        case "$APK_SIGNING_PRIVATE_KEY" in
          *"BEGIN "*) printf "%s\n" "$APK_SIGNING_PRIVATE_KEY" > "$key";;
          *) printf "%s" "$APK_SIGNING_PRIVATE_KEY" | base64 -d > "$key";;
        esac
        openssl pkey -in "$key" -pubout -out "$key.pub"
        test -n "${APK_SIGNING_PUBLIC_KEY:-}"
        case "$APK_SIGNING_PUBLIC_KEY" in
          *"BEGIN "*) printf "%s\n" "$APK_SIGNING_PUBLIC_KEY" > /tmp/expected.pub;;
          *) printf "%s" "$APK_SIGNING_PUBLIC_KEY" | base64 -d > /tmp/expected.pub;;
        esac
        openssl pkey -pubin -in /tmp/expected.pub -outform DER > /tmp/expected.der
        openssl pkey -pubin -in "$key.pub" -outform DER > /tmp/actual.der
        cmp /tmp/expected.der /tmp/actual.der
        printf "PACKAGER_PRIVKEY=%s\n" "$key" > /home/builder/.abuild/abuild.conf
        chown -R builder:builder /home/builder/.abuild
        chmod 644 "$key.pub"
        umask 022
        unset APK_SIGNING_PRIVATE_KEY
      else
        su builder -c "abuild-keygen -a -n"
      fi
      cp /home/builder/.abuild/*.pub /etc/apk/keys/
      su builder -c "abuild checksum && abuild -r"
      find /home/builder/packages \( -name "*.apk" -o -name "APKINDEX.tar.gz" \) -exec cp {} /out/ \;
      cp /home/builder/.abuild/*.pub /out/
      apk add /out/*.apk
      test -x /usr/bin/LeoMiniGames
      ldd /usr/bin/LeoMiniGames | tee /tmp/ldd
      ! grep -q "not found" /tmp/ldd
      chmod -R a+rX /out
    '
    ;;
  copr)
    cp automation/packaging/rpm/leominigames.spec work/
    sed -i "s/VERSION_PLACEHOLDER/$version/" work/*.spec
    docker run --rm -v "$PWD/work:/work" -v "$PWD/out:/out" fedora:43 bash -euc '
      dnf -y install rpm-build
      rpmbuild -bs --define "_sourcedir /work" --define "_srcrpmdir /out" /work/*.spec
      chmod -R a+rX /out
    '
    ;;
  obs)
    cp "work/$name-$version.tar.gz" out/
    sed "s/VERSION_PLACEHOLDER/$version/" automation/packaging/obs/leominigames.spec > "out/$name.spec"
    test -s "out/$name.spec"
    tar -tzf "out/$name-$version.tar.gz" >/dev/null
    ;;
  ppa)
    : "${PPA_SERIES:=resolute}"
    [[ "$PPA_SERIES" =~ ^[a-z]+$ ]]
    sudo apt-get update
    sudo apt-get install -y debhelper devscripts dpkg-dev dput
    tar -xzf "work/$name-$version.tar.gz" -C work
    cp "work/$name-$version.tar.gz" "work/${name}_${version}.orig.tar.gz"
    cd "work/$name-$version"
    cp -r ../../automation/packaging/debian .
    chmod +x debian/rules
    printf '%s (%s-1~%s1) %s; urgency=medium\n\n  * Upstream release %s.\n\n -- YoungLion <contact@younglion.xyz>  %s\n' "$name" "$version" "$PPA_SERIES" "$PPA_SERIES" "$version" "$(date -Ru)" > debian/changelog
    dpkg-buildpackage -S -sa -us -uc -d
    shopt -s nullglob
    changes=(../*_source.changes)
    descriptors=(../*.dsc)
    [[ "${#changes[@]}" == 1 && "${#descriptors[@]}" == 1 ]]
    # Copy exactly the files referenced by the generated package manifests.
    dcmd cp "${changes[0]}" ../../out/
    dcmd cp "${descriptors[0]}" ../../out/
    # Validate the complete source archive from the actual upload directory.
    verify_dir=$(mktemp -d)
    trap 'rm -rf "$verify_dir"' EXIT
    dpkg-source -x "../../out/${descriptors[0]##*/}" "$verify_dir/source"
    test -f "$verify_dir/source/debian/control"
    test -f "$verify_dir/source/CMakeLists.txt"
    rm -rf "$verify_dir"
    trap - EXIT
    ;;
  *) exit 2 ;;
esac
