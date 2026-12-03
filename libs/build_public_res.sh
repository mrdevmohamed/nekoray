#!/usr/bin/env bash
set -Eeuo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
source "${SCRIPT_DIR}/env_deploy.sh"

DEST="${DEPLOYMENT}/public_res"
rm -rf -- "${DEST}"
mkdir -p -- "${DEST}"

download_file() {
    local filename="$1"
    local url="$2"
    curl --fail --location --silent --show-error \
        --retry 3 --retry-all-errors \
        --output "${DEST}/${filename}" "${url}"
}

#### Download geodata ####
# geoip.dat / geosite.dat are still used by the GUI routes dialog.
download_file "geoip.dat" "https://github.com/Loyalsoldier/v2ray-rules-dat/releases/latest/download/geoip.dat"
download_file "geosite.dat" "https://github.com/v2fly/domain-list-community/releases/latest/download/dlc.dat"

#### Download rule-sets (.srs) for the sing-box 1.14 config ####
# geoip.db / geosite.db are gone (sing-box removed geoip/geosite databases
# in 1.12). The core now uses local binary rule-sets, shipped here. The
# files live on the `rule-set` branch of each repo (releases only ship the
# .db files); like the old `releases/latest` downloads these track the
# branch tip. geoip:private has no .srs file — the config generator turns
# it into an {ip_is_private:true} rule instead.
download_file "geoip-cn.srs" "https://raw.githubusercontent.com/SagerNet/sing-geoip/rule-set/geoip-cn.srs"
download_file "geosite-cn.srs" "https://raw.githubusercontent.com/SagerNet/sing-geosite/rule-set/geosite-cn.srs"
download_file "geosite-category-ads-all.srs" "https://raw.githubusercontent.com/SagerNet/sing-geosite/rule-set/geosite-category-ads-all.srs"

#### Copy public resources ####
if [[ ! -d "${SRC_ROOT}/res/public" ]]; then
    printf 'error: public resource directory is missing: %s\n' "${SRC_ROOT}/res/public" >&2
    exit 1
fi
cp -a -- "${SRC_ROOT}/res/public/." "${DEST}/"
