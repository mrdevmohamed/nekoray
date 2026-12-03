#!/usr/bin/env bash
# Bundle the pinned upstream naiveproxy binary (external core) next to wasla_core.
#
# NaïveProxy stays an EXTERNAL core by Jana's decision: the GUI launches this
# binary through the existing ExtraCore mechanism (NaiveBean::BuildExternal),
# which falls back to this bundled binary when no user-supplied path is set.
# The default path stays empty and nothing is downloaded at runtime — this
# script only runs at build/packaging time.
#
# Source: klzgrad/naiveproxy stable release tag v154.0.8037.49-5 (never
# master — upstream rebases master on every Chrome release). Archives are
# verified against the SHA-256 values below, recorded 2026-12-04.
set -Eeuo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
source "${SCRIPT_DIR}/env_deploy.sh"

: "${GOOS:?Set GOOS (linux or windows)}"
: "${GOARCH:?Set GOARCH (amd64 or arm64)}"

NAIVE_VERSION="v154.0.8037.49-5"

case "${GOOS}/${GOARCH}" in
    windows/amd64) DEST="${DEPLOYMENT}/windows64"; ARCHIVE="naiveproxy-${NAIVE_VERSION}-win-x64.zip"; SHA256="36d14c117ed052c8d04d10a30db083423ad4e423c012c2ef2ca7286ec06afbbc"; BINARY="naiveproxy.exe" ;;
    windows/arm64) DEST="${DEPLOYMENT}/windows-arm64"; ARCHIVE="naiveproxy-${NAIVE_VERSION}-win-arm64.zip"; SHA256="68a7378ce6414df325f8d9d38fd8792906d63a601ae0b2f1c76d263bd917af5d"; BINARY="naiveproxy.exe" ;;
    linux/amd64)   DEST="${DEPLOYMENT}/linux64"; ARCHIVE="naiveproxy-${NAIVE_VERSION}-linux-x64.tar.xz"; SHA256="80214dfea1767f6ecf63a3a79dc9f48b203460f51abc609357fff48dd5844c7d"; BINARY="naiveproxy" ;;
    linux/arm64)   DEST="${DEPLOYMENT}/linux-arm64"; ARCHIVE="naiveproxy-${NAIVE_VERSION}-linux-arm64.tar.xz"; SHA256="8f4d917fa39a5d8cf1c17fc12ffd99ba84c015b62b43461d09cc074ca4114d8d"; BINARY="naiveproxy" ;;
    *)
        printf 'error: unsupported Go target: %s/%s\n' "${GOOS}" "${GOARCH}" >&2
        exit 2
        ;;
esac

mkdir -p -- "${DEST}"

WORK="$(mktemp -d)"
trap 'rm -rf -- "${WORK}"' EXIT

ARCHIVE_PATH="${WORK}/${ARCHIVE}"
curl --fail --location --silent --show-error \
    --retry 3 --retry-all-errors \
    --output "${ARCHIVE_PATH}" \
    "https://github.com/klzgrad/naiveproxy/releases/download/${NAIVE_VERSION}/${ARCHIVE}"

printf '%s  %s\n' "${SHA256}" "${ARCHIVE_PATH}" | sha256sum -c -

case "${ARCHIVE}" in
    *.tar.xz)
        tar --no-same-owner -xJf "${ARCHIVE_PATH}" -C "${WORK}"
        EXTRACTED="$(find "${WORK}" -maxdepth 2 -type f -name naive | head -n 1)"
        ;;
    *.zip)
        python3 -c "import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "${ARCHIVE_PATH}" "${WORK}"
        EXTRACTED="$(find "${WORK}" -type f -name naive.exe | head -n 1)"
        ;;
esac

if [[ -z "${EXTRACTED}" ]]; then
    printf 'error: naiveproxy binary not found in %s\n' "${ARCHIVE}" >&2
    exit 1
fi

cp -- "${EXTRACTED}" "${DEST}/${BINARY}"
if [[ "${GOOS}" == "linux" ]]; then
    chmod +x -- "${DEST}/${BINARY}"
fi

printf 'Bundled naiveproxy %s at %s\n' "${NAIVE_VERSION}" "${DEST}/${BINARY}"
