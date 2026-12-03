#!/usr/bin/env bash
set -Eeuo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
source "${SCRIPT_DIR}/env_deploy.sh"

# Qt 6 only. DL_QT_VER is the Qt version installed by install-qt-action
# (for example 6.7.2); it is only used as a sanity check here.
: "${DL_QT_VER:?DL_QT_VER must identify the Qt SDK version (Qt 6.x)}"
case "${DL_QT_VER}" in
    6.*) ;;
    *)
        printf 'error: unsupported Qt version: %s (Wasla requires Qt 6)\n' "${DL_QT_VER}" >&2
        exit 2
        ;;
esac

DEST="${DEPLOYMENT}/windows64"
rm -rf -- "${DEST}"
mkdir -p -- "${DEST}"

#### Copy executable ####
if [[ ! -f "${BUILD}/wasla.exe" ]]; then
    printf 'error: C++ executable is missing: %s\n' "${BUILD}/wasla.exe" >&2
    exit 1
fi
cp -- "${BUILD}/wasla.exe" "${DEST}/"

#### Deploy Qt and DLL runtime ####
(
    cd "${DEST}"
    windeployqt wasla.exe --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw --verbose 2
    rm -rf -- translations
    rm -f -- libEGL.dll libGLESv2.dll Qt6Pdf.dll

    # OpenSSL DLLs for TLS (subscriptions, update checks). They ship with
    # the official Qt SDK installed by install-qt-action; windeployqt does
    # not copy them. Fall back to the old local SDK layout for manual runs.
    if [[ -n "${Qt6_DIR:-}" && -f "${Qt6_DIR}/bin/libcrypto-3-x64.dll" ]]; then
        cp -- "${Qt6_DIR}/bin/libcrypto-3-x64.dll" "${Qt6_DIR}/bin/libssl-3-x64.dll" .
    elif [[ -f "${SRC_ROOT}/qtsdk/Qt/bin/libcrypto-3-x64.dll" ]]; then
        cp -- "${SRC_ROOT}/qtsdk/Qt/bin/libcrypto-3-x64.dll" "${SRC_ROOT}/qtsdk/Qt/bin/libssl-3-x64.dll" .
    else
        printf 'warning: OpenSSL DLLs not found in the Qt SDK; TLS will be unavailable in this bundle\n' >&2
    fi
)

#### Copy optional debug symbols ####
shopt -s nullglob
pdb_files=("${BUILD}"/*.pdb)
if (( ${#pdb_files[@]} > 0 )); then
    cp -- "${pdb_files[@]}" "${DEPLOYMENT}/"
fi
