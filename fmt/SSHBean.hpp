#pragma once

#include "fmt/AbstractBean.hpp"

namespace WaslaGui_fmt {
    class SSHBean : public AbstractBean {
    public:
        static constexpr const char *auth_Password = "password";
        static constexpr const char *auth_PrivateKey = "private_key";
        static constexpr const char *auth_KeyAndPassphrase = "key+passphrase";

        QString user = "";
        QString password = "";
        QString auth_method = auth_Password;
        QString private_key = "";
        QString private_key_path = "";
        QString private_key_passphrase = "";
        QString host_key = "";
        QString client_version = "";

        // Phase 2b transport (TLS/SNI). transport_type "" == direct
        // (stock behavior, no `transport` object emitted). "tls" wraps
        // the SSH handshake in TLS to the front (serverAddress).
        // Later phases add "payload"/"ws"/"wss"/"tls+payload".
        QString transport_type = "";
        QString transport_sni = "";
        bool transport_insecure = false;
        QString transport_alpn = "";
        QString transport_utls_fingerprint = "";

        // Phase 2a transport (HTTP proxy / CONNECT). transport_type
        // "http" dials the sshd through a stock sing-box `http`
        // outbound (CONNECT, with proxy auth) via `detour` — no core
        // change, no `transport` object. The proxy is the front
        // endpoint; serverAddress/serverPort stay the sshd address.
        QString transport_proxy_server = "";
        int transport_proxy_port = 80;
        QString transport_proxy_user = "";
        QString transport_proxy_password = "";

        SSHBean() : AbstractBean(0) {
            // SSH default port, not the AbstractBean default (1080).
            serverPort = 22;
            _add(new configItem("user", &user, itemType::string));
            _add(new configItem("pass", &password, itemType::string));
            _add(new configItem("auth_method", &auth_method, itemType::string));
            _add(new configItem("private_key", &private_key, itemType::string));
            _add(new configItem("private_key_path", &private_key_path, itemType::string));
            _add(new configItem("private_key_passphrase", &private_key_passphrase, itemType::string));
            _add(new configItem("host_key", &host_key, itemType::string));
            _add(new configItem("client_version", &client_version, itemType::string));
            _add(new configItem("transport_type", &transport_type, itemType::string));
            _add(new configItem("transport_sni", &transport_sni, itemType::string));
            _add(new configItem("transport_insecure", &transport_insecure, itemType::boolean));
            _add(new configItem("transport_alpn", &transport_alpn, itemType::string));
            _add(new configItem("transport_utls_fingerprint", &transport_utls_fingerprint, itemType::string));
            _add(new configItem("transport_proxy_server", &transport_proxy_server, itemType::string));
            _add(new configItem("transport_proxy_port", &transport_proxy_port, itemType::integer));
            _add(new configItem("transport_proxy_user", &transport_proxy_user, itemType::string));
            _add(new configItem("transport_proxy_password", &transport_proxy_password, itemType::string));
        };

        QString DisplayType() override { return "SSH"; };

        CoreObjOutboundBuildResult BuildCoreObjSingBox() override;

        bool TryParseLink(const QString &link);

        QString ToShareLink() override;
    };
} // namespace WaslaGui_fmt
