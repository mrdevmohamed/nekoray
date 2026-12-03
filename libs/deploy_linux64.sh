#!/usr/bin/env bash
set -Eeuo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
source "${SCRIPT_DIR}/env_deploy.sh"

DEST="${DEPLOYMENT}/linux64"
rm -rf -- "${DEST}"
mkdir -p -- "${DEST}/usr/lib" "${DEST}/usr/plugins"

#### Copy binary ####
if [[ ! -f "${BUILD}/wasla" ]]; then
    printf 'error: C++ executable is missing: %s\n' "${BUILD}/wasla" >&2
    exit 1
fi
cp -- "${BUILD}/wasla" "${DEST}/"

#### Bundle the system Qt 6 runtime ####
# The old script downloaded a pinned Qt 5.12 runtime bundle from a
# third-party fork. Wasla builds against the Ubuntu 24.04
# system Qt 6, so the deployed bundle now carries the Qt 6 libraries and
# plugins from the build machine instead. The launcher sets
# LD_LIBRARY_PATH=./usr/lib and QT_PLUGIN_PATH=./usr/plugins, so the
# bundled copies win over the target system's Qt.
#
# Base system libraries (libc, libstdc++, ...) stay out of the bundle:
# the target system provides them.

QT_LIB_DIR="$(dirname -- "$(ldconfig -p | awk '/libQt6Core\.so\.6 /{print $NF; exit}')")"
if [[ -z "${QT_LIB_DIR}" || ! -d "${QT_LIB_DIR}" ]]; then
    printf 'error: could not locate the system Qt 6 library directory\n' >&2
    exit 1
fi

# Copy every library the binary links (dereferencing symlinks so the
# copied files are usable under their SONAMEs), except the base runtime.
while IFS= read -r lib; do
    case "$(basename -- "${lib}")" in
        ld-linux*|libc.so.*|libm.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libgcc_s.so.*|libstdc++.so.*)
            continue
            ;;
    esac
    cp -L -- "${lib}" "${DEST}/usr/lib/"
done < <(ldd "${BUILD}/wasla" | grep -o '/[^ ]*' | sort -u)

# Qt plugins (platform integration, image formats, TLS, styles, ...).
if [[ -d "${QT_LIB_DIR}/qt6/plugins" ]]; then
    cp -a -- "${QT_LIB_DIR}/qt6/plugins/." "${DEST}/usr/plugins/"
elif [[ -d "${QT_LIB_DIR}/../qt6/plugins" ]]; then
    cp -a -- "${QT_LIB_DIR}/../qt6/plugins/." "${DEST}/usr/plugins/"
else
    printf 'error: Qt 6 plugins directory not found under %s\n' "${QT_LIB_DIR}" >&2
    exit 1
fi

# Qt plugins may link Qt modules the binary itself does not (for example
# the SVG image-format plugin links libQt6Svg), so resolve the plugins'
# own dependencies too and ship those libraries as well.
while IFS= read -r plugin; do
    while IFS= read -r lib; do
        case "$(basename -- "${lib}")" in
            ld-linux*|libc.so.*|libm.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libgcc_s.so.*|libstdc++.so.*)
                continue
                ;;
        esac
        cp -L -- "${lib}" "${DEST}/usr/lib/"
    done < <(ldd "${plugin}" | grep -o '/[^ ]*' | sort -u)
done < <(find "${DEST}/usr/plugins" -name '*.so' -type f | sort -u)
