#!/usr/bin/env bash
set -Eeuo pipefail

APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
APPIMAGETOOL="appimagetool-x86_64.AppImage"
APPDIR="wasla.AppDir"
OUTPUT="wasla-x86_64.AppImage"

cleanup() {
    rm -f "${APPIMAGETOOL}"
    rm -rf "${APPDIR}"
}
trap cleanup EXIT

sudo apt-get install fuse -y

rm -rf "${APPDIR}"
cp -a linux64 "${APPDIR}"

# Prepare the AppImage desktop entry and launcher.
rm -f "${APPDIR}/launcher"

cat > "${APPDIR}/wasla.desktop" <<'EOF'
[Desktop Entry]
Name=Wasla
Exec=echo "wasla started"
Icon=wasla
Type=Application
Categories=Network
EOF

cat > "${APPDIR}/AppRun" <<'EOF'
#!/bin/bash
echo "PATH: ${PATH}"
echo "wasla running on: $APPDIR"
LD_LIBRARY_PATH=${APPDIR}/usr/lib QT_PLUGIN_PATH=${APPDIR}/usr/plugins ${APPDIR}/wasla -appdata "$@"
EOF

chmod +x "${APPDIR}/AppRun"

# AppImageKit's old AppImageKit release is explicitly marked obsolete.
# Use the maintained appimagetool continuous release instead.
curl \
    --fail \
    --location \
    --show-error \
    --silent \
    --retry 5 \
    --retry-all-errors \
    --retry-delay 2 \
    --retry-max-time 120 \
    --connect-timeout 20 \
    --max-time 300 \
    --output "${APPIMAGETOOL}" \
    "${APPIMAGETOOL_URL}"

if [[ ! -s "${APPIMAGETOOL}" ]]; then
    echo "error: appimagetool download is empty" >&2
    exit 1
fi

chmod +x "${APPIMAGETOOL}"
# Without an explicit destination, appimagetool names the file from the
# desktop file's Name= entry (Wasla), producing Wasla-x86_64.AppImage,
# while the release workflow expects wasla-x86_64.AppImage. Pass the
# output name explicitly so the result is deterministic.
"./${APPIMAGETOOL}" "${APPDIR}" "${OUTPUT}"

if [[ ! -s "${OUTPUT}" ]]; then
    echo "error: appimagetool did not create ${OUTPUT}" >&2
    exit 1
fi
