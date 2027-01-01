#!/bin/bash
# Run inside a fresh distribution container after make install into build/stage.
set -euo pipefail
target=$1
version=$(QT_QPA_PLATFORM=offscreen build/lantern-share --version | cut -d' ' -f2)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
stage=$PWD/build/stage
install -Dm644 -t "$stage/usr/share/doc/lantern-share" README.md SECURITY.md
export PATH="/usr/sbin:$PATH"
case $target in
    debian-12|ubuntu-24.04)
        # Resolve the exact Qt library names, including Ubuntu's t64 suffix.
        mkdir -p build/debian
        touch build/debian/control
        libs=$(cd build && dpkg-shlibdeps -O stage/usr/bin/lantern-share | sed -n 's/^shlibs:Depends=//p')
        [[ $libs == *libqt6widgets* ]]
        mkdir -p "$stage/DEBIAN"
        cat > "$stage/DEBIAN/control" <<EOF
Package: lantern-share
Version: $version-1
Section: net
Priority: optional
Architecture: amd64
Maintainer: realHKV <119872245+realHKV@users.noreply.github.com>
Homepage: https://github.com/realHKV/LinuxFileAccess
Depends: $libs, qt6-qpa-plugins, samba, samba-common-bin, python3, pkexec
Recommends: qt6-wayland
Suggests: avahi-daemon, ufw
Description: Share selected Linux folders on the local network
 A native Qt desktop app for temporary, password-protected SMB shares.
EOF
        package="build/lantern-share-${version}-${target}_amd64.deb"
        strip "$stage/usr/bin/lantern-share"
        dpkg-deb --root-owner-group --build "$stage" "$package"
        DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "./$package"
        ;;
    fedora)
        rpmbuild -bb --define "_topdir $PWD/build/rpm" --define "appver $version" \
            --define "stagedir $stage" packaging/lantern-share.spec
        cp build/rpm/RPMS/x86_64/lantern-share-"$version"-1.x86_64.rpm build/
        dnf install -y "./build/lantern-share-$version-1.x86_64.rpm"
        ;;
    *) exit 2 ;;
esac
for tool in smbd nmbd smbpasswd pkexec python3; do command -v "$tool"; done
QT_QPA_PLATFORM=offscreen /usr/bin/lantern-share --version
