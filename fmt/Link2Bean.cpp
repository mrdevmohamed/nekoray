#include "db/ProxyEntity.hpp"
#include "fmt/includes.h"

#include <QUrlQuery>

namespace WaslaGui_fmt {

#define DECODE_V2RAY_N_1                                                                                                        \
    QString linkN = DecodeB64IfValid(SubStrBefore(SubStrAfter(link, "://"), "#"), QByteArray::Base64Option::Base64UrlEncoding); \
    if (linkN.isEmpty()) return false;                                                                                          \
    auto hasRemarks = link.contains("#");                                                                                       \
    if (hasRemarks) linkN += "#" + SubStrAfter(link, "#");                                                                      \
    auto url = QUrl("https://" + linkN);

    bool SocksHttpBean::TryParseLink(const QString &link) {
        auto url = QUrl(link);
        if (!url.isValid()) return false;
        auto query = GetQuery(url);

        if (link.startsWith("socks4")) socks_http_type = type_Socks4;
        if (link.startsWith("http")) socks_http_type = type_HTTP;
        name = url.fragment(QUrl::FullyDecoded);
        serverAddress = url.host();
        serverPort = url.port();
        username = url.userName();
        password = url.password();
        if (serverPort == -1) serverPort = socks_http_type == type_HTTP ? 443 : 1080;

        // v2rayN fmt
        if (password.isEmpty() && !username.isEmpty()) {
            QString n = DecodeB64IfValid(username);
            if (!n.isEmpty()) {
                username = SubStrBefore(n, ":");
                password = SubStrAfter(n, ":");
            }
        }

        stream->security = GetQueryValue(query, "security", "");
        stream->sni = GetQueryValue(query, "sni");
        if (link.startsWith("https")) stream->security = "tls";

        return !serverAddress.isEmpty();
    }

    bool TrojanVLESSBean::TryParseLink(const QString &link) {
        auto url = QUrl(link);
        if (!url.isValid()) return false;
        auto query = GetQuery(url);

        name = url.fragment(QUrl::FullyDecoded);
        serverAddress = url.host();
        serverPort = url.port();
        password = url.userName();
        if (serverPort == -1) serverPort = 443;

        // security

        auto type = GetQueryValue(query, "type", "tcp");
        if (type == "h2") {
            type = "http";
        }
        stream->network = type;

        if (proxy_type == proxy_Trojan) {
            stream->security = GetQueryValue(query, "security", "tls").replace("reality", "tls").replace("none", "");
        } else {
            stream->security = GetQueryValue(query, "security", "").replace("reality", "tls").replace("none", "");
        }
        auto sni1 = GetQueryValue(query, "sni");
        auto sni2 = GetQueryValue(query, "peer");
        if (!sni1.isEmpty()) stream->sni = sni1;
        if (!sni2.isEmpty()) stream->sni = sni2;
        stream->alpn = GetQueryValue(query, "alpn");
        if (!query.queryItemValue("allowInsecure").isEmpty()) stream->allow_insecure = true;
        stream->reality_pbk = GetQueryValue(query, "pbk", "");
        stream->reality_sid = GetQueryValue(query, "sid", "");
        stream->reality_spx = GetQueryValue(query, "spx", "");
        stream->utlsFingerprint = GetQueryValue(query, "fp", "");
        if (stream->utlsFingerprint.isEmpty()) {
            stream->utlsFingerprint = WaslaGui::dataStore->utlsFingerprint;
        }

        // type
        if (stream->network == "ws") {
            stream->path = GetQueryValue(query, "path", "");
            stream->host = GetQueryValue(query, "host", "");
        } else if (stream->network == "http") {
            stream->path = GetQueryValue(query, "path", "");
            stream->host = GetQueryValue(query, "host", "").replace("|", ",");
        } else if (stream->network == "httpupgrade") {
            stream->path = GetQueryValue(query, "path", "");
            stream->host = GetQueryValue(query, "host", "");
        } else if (stream->network == "grpc") {
            stream->path = GetQueryValue(query, "serviceName", "");
        } else if (stream->network == "tcp") {
            if (GetQueryValue(query, "headerType") == "http") {
                stream->header_type = "http";
                stream->host = GetQueryValue(query, "host", "");
                stream->path = GetQueryValue(query, "path", "");
            }
        }

        // protocol
        if (proxy_type == proxy_VLESS) {
            flow = GetQueryValue(query, "flow", "");
        }

        return !(password.isEmpty() || serverAddress.isEmpty());
    }

    bool ShadowSocksBean::TryParseLink(const QString &link) {
        if (SubStrBefore(link, "#").contains("@")) {
            // SS
            auto url = QUrl(link);
            if (!url.isValid()) return false;

            name = url.fragment(QUrl::FullyDecoded);
            serverAddress = url.host();
            serverPort = url.port();

            if (url.password().isEmpty()) {
                // traditional format
                auto method_password = DecodeB64IfValid(url.userName(), QByteArray::Base64Option::Base64UrlEncoding);
                if (method_password.isEmpty()) return false;
                method = SubStrBefore(method_password, ":");
                password = SubStrAfter(method_password, ":");
            } else {
                // 2022 format
                method = url.userName();
                password = url.password();
            }

            auto query = GetQuery(url);
            plugin = query.queryItemValue("plugin").replace("simple-obfs;", "obfs-local;");
        } else {
            // v2rayN
            DECODE_V2RAY_N_1

            if (hasRemarks) name = url.fragment(QUrl::FullyDecoded);
            serverAddress = url.host();
            serverPort = url.port();
            method = url.userName();
            password = url.password();
        }
        return !(serverAddress.isEmpty() || method.isEmpty() || password.isEmpty());
    }

    bool VMessBean::TryParseLink(const QString &link) {
        // V2RayN Format
        auto linkN = DecodeB64IfValid(SubStrAfter(link, "vmess://"));
        if (!linkN.isEmpty()) {
            auto objN = QString2QJsonObject(linkN);
            if (objN.isEmpty()) return false;
            // REQUIRED
            uuid = objN["id"].toString();
            serverAddress = objN["add"].toString();
            serverPort = objN["port"].toVariant().toInt();
            // OPTIONAL
            name = objN["ps"].toString();
            aid = objN["aid"].toVariant().toInt();
            stream->host = objN["host"].toString();
            stream->path = objN["path"].toString();
            stream->sni = objN["sni"].toString();
            stream->header_type = objN["type"].toString();
            auto net = objN["net"].toString();
            if (!net.isEmpty()) {
                if (net == "h2") {
                    net = "http";
                }
                stream->network = net;
            }
            auto scy = objN["scy"].toString();
            if (!scy.isEmpty()) security = scy;
            // TLS (XTLS?)
            stream->security = objN["tls"].toString();
            // TODO quic & kcp
            return true;
        } else {
            // https://github.com/XTLS/Xray-core/discussions/716
            auto url = QUrl(link);
            if (!url.isValid()) return false;
            auto query = GetQuery(url);

            name = url.fragment(QUrl::FullyDecoded);
            serverAddress = url.host();
            serverPort = url.port();
            uuid = url.userName();
            if (serverPort == -1) serverPort = 443;

            aid = 0; // “此分享标准仅针对 VMess AEAD 和 VLESS。”
            security = GetQueryValue(query, "encryption", "auto");

            // security
            auto type = GetQueryValue(query, "type", "tcp");
            if (type == "h2") {
                type = "http";
            }
            stream->network = type;
            stream->security = GetQueryValue(query, "security", "tls").replace("reality", "tls");
            auto sni1 = GetQueryValue(query, "sni");
            auto sni2 = GetQueryValue(query, "peer");
            if (!sni1.isEmpty()) stream->sni = sni1;
            if (!sni2.isEmpty()) stream->sni = sni2;
            if (!query.queryItemValue("allowInsecure").isEmpty()) stream->allow_insecure = true;
            stream->reality_pbk = GetQueryValue(query, "pbk", "");
            stream->reality_sid = GetQueryValue(query, "sid", "");
            stream->reality_spx = GetQueryValue(query, "spx", "");
            stream->utlsFingerprint = GetQueryValue(query, "fp", "");
            if (stream->utlsFingerprint.isEmpty()) {
                stream->utlsFingerprint = WaslaGui::dataStore->utlsFingerprint;
            }

            // type
            if (stream->network == "ws") {
                stream->path = GetQueryValue(query, "path", "");
                stream->host = GetQueryValue(query, "host", "");
            } else if (stream->network == "http") {
                stream->path = GetQueryValue(query, "path", "");
                stream->host = GetQueryValue(query, "host", "").replace("|", ",");
            } else if (stream->network == "httpupgrade") {
                stream->path = GetQueryValue(query, "path", "");
                stream->host = GetQueryValue(query, "host", "");
            } else if (stream->network == "grpc") {
                stream->path = GetQueryValue(query, "serviceName", "");
            } else if (stream->network == "tcp") {
                if (GetQueryValue(query, "headerType") == "http") {
                    stream->header_type = "http";
                    stream->path = GetQueryValue(query, "path", "");
                    stream->host = GetQueryValue(query, "host", "");
                }
            }
            return !(uuid.isEmpty() || serverAddress.isEmpty());
        }

        return false;
    }

    bool NaiveBean::TryParseLink(const QString &link) {
        auto url = QUrl(link);
        if (!url.isValid()) return false;

        protocol = url.scheme().replace("naive+", "");
        if (protocol != "https" && protocol != "quic") return false;

        name = url.fragment(QUrl::FullyDecoded);
        serverAddress = url.host();
        serverPort = url.port();
        username = url.userName();
        password = url.password();

        return !(username.isEmpty() || password.isEmpty() || serverAddress.isEmpty());
    }

    bool SSHBean::TryParseLink(const QString &link) {
        // ssh://[user[:password]@]host[:port][?params]#name
        // Private keys are never in links; unknown query params are
        // ignored (forward-compat for Phase 2 transport params).
        auto url = QUrl(link);
        if (!url.isValid()) return false;
        auto query = GetQuery(url);

        name = url.fragment(QUrl::FullyDecoded);
        serverAddress = url.host();
        serverPort = url.port();
        user = url.userName();
        password = url.password();
        if (serverPort == -1) serverPort = 22;

        // Optional host-key pin (design §5: fingerprint=...).
        auto fingerprint = GetQueryValue(query, "fingerprint", "");
        if (!fingerprint.isEmpty()) host_key = fingerprint;

        // Phase 2b transport params (design §5): transport=tls&sni=...
        // Unknown transport values are ignored (forward-compat for
        // later phases); keys are never in links.
        auto transport = GetQueryValue(query, "transport", "");
        if (transport == "tls") {
            transport_type = "tls";
            transport_sni = GetQueryValue(query, "sni", "");
            transport_insecure = QStringList{"1", "true"}.contains(GetQueryValue(query, "insecure", ""));
            transport_alpn = GetQueryValue(query, "alpn", "");
            transport_utls_fingerprint = GetQueryValue(query, "utls", "");
        } else if (transport == "http") {
            // Phase 2a: transport=http&proxy=host:port[&proxy_user=...].
            // The proxy password is NEVER in links (same rule as
            // private keys) — it is re-entered in the editor.
            transport_type = "http";
            auto proxy = GetQueryValue(query, "proxy", "");
            auto sep = proxy.lastIndexOf(':');
            if (sep > 0) {
                transport_proxy_server = proxy.left(sep);
                auto port = proxy.mid(sep + 1).toInt();
                transport_proxy_port = port > 0 ? port : 80;
            } else if (!proxy.isEmpty()) {
                transport_proxy_server = proxy;
                transport_proxy_port = 80;
            }
            transport_proxy_user = GetQueryValue(query, "proxy_user", "");
        } else if (transport == "payload") {
            // Phase 2c: transport=payload&payload=<URL-encoded
            // template>&proxy=host:port&ssh_host=&ssh_port=
            // [&check_response=0]. The payload may also be base64
            // with a `b64:` prefix. The proxy password is NEVER in
            // links (same rule as private keys) — if the front needs
            // auth, the template itself carries a
            // Proxy-Authorization header.
            transport_type = "payload";
            auto payloadParam = GetQueryValue(query, "payload", "");
            if (payloadParam.startsWith("b64:")) {
                transport_payload = QString::fromUtf8(QByteArray::fromBase64(payloadParam.mid(4).toUtf8()));
            } else {
                transport_payload = payloadParam;
            }
            // proxy=host:port names the front endpoint (same value
            // as the authority — kept for symmetry with
            // transport=http); it wins over the authority when both
            // are present.
            auto proxy = GetQueryValue(query, "proxy", "");
            auto sep = proxy.lastIndexOf(':');
            if (sep > 0) {
                serverAddress = proxy.left(sep);
                auto port = proxy.mid(sep + 1).toInt();
                if (port > 0) serverPort = port;
            } else if (!proxy.isEmpty()) {
                serverAddress = proxy;
            }
            transport_ssh_host = GetQueryValue(query, "ssh_host", "");
            auto sshPort = GetQueryValue(query, "ssh_port", "").toInt();
            transport_ssh_port = sshPort > 0 ? sshPort : 22;
            auto check = GetQueryValue(query, "check_response", "");
            transport_check_response = check.isEmpty() || QStringList{"1", "true"}.contains(check);
        } else if (transport == "tls+payload") {
            // Phase 2e: transport=tls+payload&sni=...&insecure=1
            // &alpn=...&utls=...&payload=<URL-encoded template>
            // &proxy=host:port&ssh_host=&ssh_port=[&check_response=0].
            // The union of the tls and payload import forms: the
            // payload also accepts a `b64:` prefix, the proxy=
            // host:port names the front endpoint (same value as the
            // authority — it wins over the authority when both are
            // present), and the proxy password / private keys are
            // NEVER in links.
            transport_type = "tls+payload";
            transport_sni = GetQueryValue(query, "sni", "");
            transport_insecure = QStringList{"1", "true"}.contains(GetQueryValue(query, "insecure", ""));
            transport_alpn = GetQueryValue(query, "alpn", "");
            transport_utls_fingerprint = GetQueryValue(query, "utls", "");
            auto payloadParam = GetQueryValue(query, "payload", "");
            if (payloadParam.startsWith("b64:")) {
                transport_payload = QString::fromUtf8(QByteArray::fromBase64(payloadParam.mid(4).toUtf8()));
            } else {
                transport_payload = payloadParam;
            }
            auto proxy = GetQueryValue(query, "proxy", "");
            auto sep = proxy.lastIndexOf(':');
            if (sep > 0) {
                serverAddress = proxy.left(sep);
                auto port = proxy.mid(sep + 1).toInt();
                if (port > 0) serverPort = port;
            } else if (!proxy.isEmpty()) {
                serverAddress = proxy;
            }
            transport_ssh_host = GetQueryValue(query, "ssh_host", "");
            auto sshPort = GetQueryValue(query, "ssh_port", "").toInt();
            transport_ssh_port = sshPort > 0 ? sshPort : 22;
            auto check = GetQueryValue(query, "check_response", "");
            transport_check_response = check.isEmpty() || QStringList{"1", "true"}.contains(check);
        } else if (transport == "ws" || transport == "wss") {
            // Phase 2d: transport=ws|wss&path=/...&host=<WS Host
            // header>[&sni=...&insecure=1&alpn=...&utls=... for wss]
            // [&ssh_host=&ssh_port=]. The authority is the front
            // WS endpoint; the sshd defaults to front host / 22.
            // Extra ws_headers are not in links — they are set in
            // the editor. Private keys are NEVER in links.
            transport_type = transport;
            auto path = GetQueryValue(query, "path", "");
            transport_ws_path = path.isEmpty() ? "/" : path;
            transport_ws_host = GetQueryValue(query, "host", "");
            transport_ssh_host = GetQueryValue(query, "ssh_host", "");
            auto sshPort = GetQueryValue(query, "ssh_port", "").toInt();
            transport_ssh_port = sshPort > 0 ? sshPort : 22;
            if (transport == "wss") {
                transport_sni = GetQueryValue(query, "sni", "");
                transport_insecure = QStringList{"1", "true"}.contains(GetQueryValue(query, "insecure", ""));
                transport_alpn = GetQueryValue(query, "alpn", "");
                transport_utls_fingerprint = GetQueryValue(query, "utls", "");
            }
        }

        auth_method = auth_Password;
        return !(user.isEmpty() || serverAddress.isEmpty());
    }

    bool QUICBean::TryParseLink(const QString &link) {
        auto url = QUrl(link);
        auto query = QUrlQuery(url.query());
        if (url.host().isEmpty() || url.port() == -1) return false;

        if (url.scheme() == "tuic") {
            // by daeuniverse
            // https://github.com/daeuniverse/dae/discussions/182

            name = url.fragment(QUrl::FullyDecoded);
            serverAddress = url.host();
            if (serverPort == -1) serverPort = 443;
            serverPort = url.port();

            uuid = url.userName();
            password = url.password();

            congestionControl = query.queryItemValue("congestion_control");
            alpn = query.queryItemValue("alpn");
            sni = query.queryItemValue("sni");
            udpRelayMode = query.queryItemValue("udp_relay_mode");
            allowInsecure = query.queryItemValue("allow_insecure") == "1";
            disableSni = query.queryItemValue("disable_sni") == "1";
        } else if (QStringList{"hy2", "hysteria2"}.contains(url.scheme())) {
            name = url.fragment(QUrl::FullyDecoded);
            serverAddress = url.host();
            serverPort = url.port();
            hopPort = query.queryItemValue("mport");
            obfsPassword = query.queryItemValue("obfs-password");
            allowInsecure = QStringList{"1", "true"}.contains(query.queryItemValue("insecure"));

            if (url.password().isEmpty()) {
                password = url.userName();
            } else {
                password = url.userName() + ":" + url.password();
            }

            sni = query.queryItemValue("sni");
        }

        return true;
    }

} // namespace WaslaGui_fmt