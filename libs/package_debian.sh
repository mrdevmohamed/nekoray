#!/bin/bash
set -Eeuo pipefail

if [[ $# -ne 1 || -z "${1//[[:space:]]/}" ]]; then
    printf 'Usage: %s <version>\n' "$0" >&2
    exit 2
fi

version="$1"

# Debian package versions must start with a digit. Release tags commonly use
# a leading "v" (for example v1.0.0), so remove it only for DEBIAN/control.
debian_version="${version#[vV]}"
if [[ ! "${debian_version}" =~ ^[0-9][A-Za-z0-9.+:~-]*$ ]]; then
    printf 'error: invalid Debian package version: %s (from release tag %s)\n' "${debian_version}" "${version}" >&2
    exit 2
fi

mkdir -p wasla/DEBIAN
mkdir -p wasla/opt
cp -r linux64 wasla/opt/
mv wasla/opt/linux64 wasla/opt/wasla
rm -rf wasla/opt/wasla/usr
rm wasla/opt/wasla/launcher

# basic
cat >wasla/DEBIAN/control <<-EOF
Package: wasla
Version: ${debian_version}
Architecture: amd64
Maintainer: mrdevmohamed
Depends: libxcb-xinerama0, libqt5core5a, libqt5gui5, libqt5network5, libqt5widgets5, libqt5svg5, libqt5x11extras5, desktop-file-utils
Description: Qt based cross-platform GUI proxy configuration manager (backend: v2ray / sing-box)
EOF

cat >wasla/DEBIAN/postinst <<-EOF
if [ ! -s /usr/share/applications/wasla.desktop ]; then
    cat >/usr/share/applications/wasla.desktop<<-END
[Desktop Entry]
Name=Wasla
Comment=Qt based cross-platform GUI proxy configuration manager (backend: sing-box)
Exec=sh -c "PATH=/opt/wasla:\\$PATH /opt/wasla/wasla -appdata"
Icon=/opt/wasla/wasla.png
Terminal=false
Type=Application
Categories=Network;Application;
END
fi

setcap cap_net_admin=ep /opt/wasla/wasla_core

update-desktop-database
EOF

sudo chmod 0755 wasla/DEBIAN/postinst

# desktop && PATH

sudo dpkg-deb -Zxz --build wasla
