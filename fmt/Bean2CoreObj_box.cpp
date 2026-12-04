#include "db/ProxyEntity.hpp"
#include "fmt/includes.h"

namespace WaslaGui_fmt {
    void V2rayStreamSettings::BuildStreamSettingsSingBox(QJsonObject *outbound) {
        // https://sing-box.sagernet.org/configuration/shared/v2ray-transport

        if (network != "tcp") {
            QJsonObject transport{{"type", network}};
            if (network == "ws") {
                if (!host.isEmpty()) transport["headers"] = QJsonObject{{"Host", host}};
                // ws path & ed
                auto pathWithoutEd = SubStrBefore(path, "?ed=");
                if (!pathWithoutEd.isEmpty()) transport["path"] = pathWithoutEd;
                if (pathWithoutEd != path) {
                    auto ed = SubStrAfter(path, "?ed=").toInt();
                    if (ed > 0) {
                        transport["max_early_data"] = ed;
                        transport["early_data_header_name"] = "Sec-WebSocket-Protocol";
                    }
                }
                if (ws_early_data_length > 0) {
                    transport["max_early_data"] = ws_early_data_length;
                    transport["early_data_header_name"] = ws_early_data_name;
                }
            } else if (network == "http") {
                if (!path.isEmpty()) transport["path"] = path;
                if (!host.isEmpty()) transport["host"] = QList2QJsonArray(host.split(","));
            } else if (network == "grpc") {
                if (!path.isEmpty()) transport["service_name"] = path;
            } else if (network == "httpupgrade") {
                if (!path.isEmpty()) transport["path"] = path;
                if (!host.isEmpty()) transport["host"] = host;
            }
            outbound->insert("transport", transport);
        } else if (header_type == "http") {
            // TCP + headerType
            QJsonObject transport{
                {"type", "http"},
                {"method", "GET"},
                {"path", path},
                {"headers", QJsonObject{{"Host", QList2QJsonArray(host.split(","))}}},
            };
            outbound->insert("transport", transport);
        }

        // 对应字段 tls
        if (security == "tls") {
            QJsonObject tls{{"enabled", true}};
            if (allow_insecure || WaslaGui::dataStore->skip_cert) tls["insecure"] = true;
            if (!sni.trimmed().isEmpty()) tls["server_name"] = sni;
            if (!certificate.trimmed().isEmpty()) {
                tls["certificate"] = certificate.trimmed();
            }
            if (!alpn.trimmed().isEmpty()) {
                tls["alpn"] = QList2QJsonArray(alpn.split(","));
            }
            QString fp = utlsFingerprint;
            if (!reality_pbk.trimmed().isEmpty()) {
                tls["reality"] = QJsonObject{
                    {"enabled", true},
                    {"public_key", reality_pbk},
                    {"short_id", reality_sid.split(",")[0]},
                };
                if (fp.isEmpty()) fp = "random";
            }
            if (!fp.isEmpty()) {
                tls["utls"] = QJsonObject{
                    {"enabled", true},
                    {"fingerprint", fp},
                };
            }
            outbound->insert("tls", tls);
        }

        if (outbound->value("type").toString() == "vmess" || outbound->value("type").toString() == "vless") {
            outbound->insert("packet_encoding", packet_encoding);
        }
    }

    CoreObjOutboundBuildResult SocksHttpBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        QJsonObject outbound;
        outbound["type"] = socks_http_type == type_HTTP ? "http" : "socks";
        if (socks_http_type == type_Socks4) outbound["version"] = "4";
        outbound["server"] = serverAddress;
        outbound["server_port"] = serverPort;

        if (!username.isEmpty() && !password.isEmpty()) {
            outbound["username"] = username;
            outbound["password"] = password;
        }

        stream->BuildStreamSettingsSingBox(&outbound);
        result.outbound = outbound;
        return result;
    }

    CoreObjOutboundBuildResult ShadowSocksBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        QJsonObject outbound{{"type", "shadowsocks"}};
        outbound["server"] = serverAddress;
        outbound["server_port"] = serverPort;
        outbound["method"] = method;
        outbound["password"] = password;

        if (uot != 0) {
            QJsonObject udp_over_tcp{
                {"enabled", true},
                {"version", uot},
            };
            outbound["udp_over_tcp"] = udp_over_tcp;
        } else {
            outbound["udp_over_tcp"] = false;
        }

        if (!plugin.trimmed().isEmpty()) {
            outbound["plugin"] = SubStrBefore(plugin, ";");
            outbound["plugin_opts"] = SubStrAfter(plugin, ";");
        }

        stream->BuildStreamSettingsSingBox(&outbound);
        result.outbound = outbound;
        return result;
    }

    CoreObjOutboundBuildResult VMessBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        QJsonObject outbound{
            {"type", "vmess"},
            {"server", serverAddress},
            {"server_port", serverPort},
            {"uuid", uuid.trimmed()},
            {"alter_id", aid},
            {"security", security},
        };

        stream->BuildStreamSettingsSingBox(&outbound);
        result.outbound = outbound;
        return result;
    }

    CoreObjOutboundBuildResult TrojanVLESSBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        QJsonObject outbound{
            {"type", proxy_type == proxy_VLESS ? "vless" : "trojan"},
            {"server", serverAddress},
            {"server_port", serverPort},
        };

        QJsonObject settings;
        if (proxy_type == proxy_VLESS) {
            if (flow.right(7) == "-udp443") {
                // 检查末尾是否包含"-udp443"，如果是，则删去
                flow.chop(7);
            } else if (flow == "none") {
                // 不使用 flow
                flow = "";
            }
            outbound["uuid"] = password.trimmed();
            outbound["flow"] = flow;
        } else {
            outbound["password"] = password;
        }

        stream->BuildStreamSettingsSingBox(&outbound);
        result.outbound = outbound;
        return result;
    }

    CoreObjOutboundBuildResult QUICBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        QJsonObject coreTlsObj{
            {"enabled", true},
            {"disable_sni", disableSni},
            {"insecure", allowInsecure},
            {"certificate", caText.trimmed()},
            {"server_name", sni},
        };
        if (!alpn.trimmed().isEmpty()) coreTlsObj["alpn"] = QList2QJsonArray(alpn.split(","));
        if (proxy_type == proxy_Hysteria2) coreTlsObj["alpn"] = "h3";

        QJsonObject outbound{
            {"server", serverAddress},
            {"server_port", serverPort},
            {"tls", coreTlsObj},
        };

        if (proxy_type == proxy_Hysteria2) {
            outbound["type"] = "hysteria2";
            outbound["password"] = password;
            outbound["up_mbps"] = uploadMbps;
            outbound["down_mbps"] = downloadMbps;

            if (!hopPort.trimmed().isEmpty()) {
                // hop_ports was a MatsuriDayo fork field; upstream 1.14
                // uses server_ports (list of "start:end" ranges) and a
                // string hop_interval ("10s", not a number).
                QJsonArray serverPorts;
                for (const auto &part: hopPort.split(",")) {
                    auto p = part.trimmed();
                    if (p.isEmpty()) continue;
                    serverPorts += p.replace("-", ":");
                }
                outbound["server_ports"] = serverPorts;
                outbound["hop_interval"] = QString::number(hopInterval) + "s";
            }
            if (!obfsPassword.isEmpty()) {
                outbound["obfs"] = QJsonObject{
                    {"type", "salamander"},
                    {"password", obfsPassword},
                };
            }
        } else if (proxy_type == proxy_TUIC) {
            outbound["type"] = "tuic";
            outbound["uuid"] = uuid;
            outbound["password"] = password;
            outbound["congestion_control"] = congestionControl;
            if (uos) {
                outbound["udp_over_stream"] = true;
            } else {
                outbound["udp_relay_mode"] = udpRelayMode;
            }
            outbound["zero_rtt_handshake"] = zeroRttHandshake;
            if (!heartbeat.trimmed().isEmpty()) outbound["heartbeat"] = heartbeat;
        }

        result.outbound = outbound;
        return result;
    }

    CoreObjOutboundBuildResult CustomBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        if (core == "internal") {
            result.outbound = QString2QJsonObject(config_simple);
        }

        return result;
    }

    CoreObjOutboundBuildResult SSHBean::BuildCoreObjSingBox() {
        CoreObjOutboundBuildResult result;

        // Stock sing-box ssh outbound (option/ssh.go): raw TCP dial only,
        // no transport/TLS support. Only non-empty fields are emitted.
        QJsonObject outbound{
            {"type", "ssh"},
            {"server", serverAddress},
            {"server_port", serverPort},
            {"user", user},
        };

        if (!password.isEmpty()) outbound["password"] = password;
        if (!private_key.isEmpty()) outbound["private_key"] = QJsonArray{private_key};
        if (!private_key_path.isEmpty()) outbound["private_key_path"] = private_key_path;
        if (!private_key_passphrase.isEmpty()) outbound["private_key_passphrase"] = private_key_passphrase;
        if (!host_key.isEmpty()) outbound["host_key"] = QJsonArray{host_key};
        if (!client_version.isEmpty()) outbound["client_version"] = client_version;

        // Phase 2b: the custom `ssh` outbound (sshx) accepts a
        // `transport` object. Direct ("" or "direct") emits nothing,
        // so the outbound stays exactly the stock sing-box shape.
        if (transport_type == "tls") {
            QJsonObject transport{{"type", "tls"}};
            if (!transport_sni.trimmed().isEmpty()) transport["sni"] = transport_sni.trimmed();
            if (transport_insecure) transport["insecure"] = true;
            if (!transport_alpn.trimmed().isEmpty()) {
                QJsonArray alpnArr;
                for (const auto &a : transport_alpn.split(",")) {
                    if (!a.trimmed().isEmpty()) alpnArr.append(a.trimmed());
                }
                if (!alpnArr.isEmpty()) transport["alpn"] = alpnArr;
            }
            if (!transport_utls_fingerprint.isEmpty()) {
                transport["utls_fingerprint"] = transport_utls_fingerprint;
            }
            outbound["transport"] = transport;
        }

        // Phase 2c: custom payload. The outbound's own
        // server/server_port stay the FRONT proxy (the profile
        // Address/Port — the TCP dial target); the real sshd lives in
        // the transport object (ssh_host/ssh_port) for payload
        // substitution and the SSH host-verification name. An empty
        // ssh_host means the front host, port 22 — the core resolves
        // those defaults. check_response is emitted only when off:
        // the core defaults it to on.
        if (transport_type == "payload") {
            if (transport_payload.trimmed().isEmpty()) {
                result.error = QObject::tr("Custom payload is empty");
                return result;
            }
            QJsonObject transport{{"type", "payload"}, {"payload", transport_payload}};
            if (!transport_ssh_host.trimmed().isEmpty()) transport["ssh_host"] = transport_ssh_host.trimmed();
            if (transport_ssh_port > 0 && transport_ssh_port != 22) transport["ssh_port"] = transport_ssh_port;
            if (!transport_check_response) transport["check_response"] = false;
            outbound["transport"] = transport;
        }

        // Phase 2e: Payload + SSL. Composition of 2b + 2c, no new
        // dialer code and no new bean fields: the transport object
        // is the union of the tls and payload emissions — TLS wrap
        // first (sni/insecure/alpn/utls), then the payload write
        // inside the TLS stream (payload + ssh_host/ssh_port +
        // check_response). The outbound's own server/server_port
        // stay the FRONT (the TLS terminator — the profile
        // Address/Port); the real sshd lives in the transport
        // object, same as payload. An empty payload is an error,
        // same as payload mode.
        if (transport_type == "tls+payload") {
            if (transport_payload.trimmed().isEmpty()) {
                result.error = QObject::tr("Custom payload is empty");
                return result;
            }
            QJsonObject transport{{"type", "tls+payload"}, {"payload", transport_payload}};
            if (!transport_sni.trimmed().isEmpty()) transport["sni"] = transport_sni.trimmed();
            if (transport_insecure) transport["insecure"] = true;
            if (!transport_alpn.trimmed().isEmpty()) {
                QJsonArray alpnArr;
                for (const auto &a : transport_alpn.split(",")) {
                    if (!a.trimmed().isEmpty()) alpnArr.append(a.trimmed());
                }
                if (!alpnArr.isEmpty()) transport["alpn"] = alpnArr;
            }
            if (!transport_utls_fingerprint.isEmpty()) {
                transport["utls_fingerprint"] = transport_utls_fingerprint;
            }
            if (!transport_ssh_host.trimmed().isEmpty()) transport["ssh_host"] = transport_ssh_host.trimmed();
            if (transport_ssh_port > 0 && transport_ssh_port != 22) transport["ssh_port"] = transport_ssh_port;
            if (!transport_check_response) transport["check_response"] = false;
            outbound["transport"] = transport;
        }

        // Phase 2d: WebSocket. The outbound's own
        // server/server_port stay the FRONT WS endpoint (the profile
        // Address/Port — the TCP dial target); the real sshd lives
        // in the transport object (ssh_host/ssh_port) when it
        // differs from the front, same as payload. An empty ws_path
        // means "/" and an empty ws_host means the front host — the
        // core resolves those defaults. Extra headers are one
        // "Name: value" line each; for wss the 2b TLS fields apply
        // on top of the WS upgrade.
        if (transport_type == "ws" || transport_type == "wss") {
            QJsonObject transport{{"type", transport_type}};
            if (!transport_ws_path.trimmed().isEmpty()) transport["ws_path"] = transport_ws_path.trimmed();
            if (!transport_ws_host.trimmed().isEmpty()) transport["ws_host"] = transport_ws_host.trimmed();
            QJsonObject wsHeaders;
            for (const auto &line : transport_ws_headers.split("\n")) {
                auto sep = line.indexOf(':');
                if (sep <= 0) continue;
                auto name = line.left(sep).trimmed();
                auto value = line.mid(sep + 1).trimmed();
                if (!name.isEmpty() && !value.isEmpty()) wsHeaders[name] = value;
            }
            if (!wsHeaders.isEmpty()) transport["ws_headers"] = wsHeaders;
            if (!transport_ssh_host.trimmed().isEmpty()) transport["ssh_host"] = transport_ssh_host.trimmed();
            if (transport_ssh_port > 0 && transport_ssh_port != 22) transport["ssh_port"] = transport_ssh_port;
            if (transport_type == "wss") {
                if (!transport_sni.trimmed().isEmpty()) transport["sni"] = transport_sni.trimmed();
                if (transport_insecure) transport["insecure"] = true;
                if (!transport_alpn.trimmed().isEmpty()) {
                    QJsonArray alpnArr;
                    for (const auto &a : transport_alpn.split(",")) {
                        if (!a.trimmed().isEmpty()) alpnArr.append(a.trimmed());
                    }
                    if (!alpnArr.isEmpty()) transport["alpn"] = alpnArr;
                }
                if (!transport_utls_fingerprint.isEmpty()) {
                    transport["utls_fingerprint"] = transport_utls_fingerprint;
                }
            }
            outbound["transport"] = transport;
        }

        // Phase 2a: HTTP proxy (CONNECT) via detour. No `transport`
        // object and no core change: the stock sing-box `http`
        // outbound (option/simple.go: DialerOptions + ServerOptions +
        // username/password) is emitted as an extra outbound;
        // ConfigBuilder tags it and sets `detour` on this ssh
        // outbound, so the SSH dial CONNECTs through the proxy.
        // The ssh outbound's own server/server_port stay the sshd
        // address — the proxy only forwards to it.
        if (transport_type == "http") {
            auto proxyServer = transport_proxy_server.trimmed();
            if (proxyServer.isEmpty()) {
                result.error = QObject::tr("HTTP proxy server is empty");
                return result;
            }
            if (transport_proxy_port < 1 || transport_proxy_port > 65535) {
                result.error = QObject::tr("HTTP proxy port is invalid");
                return result;
            }
            QJsonObject proxy{
                {"type", "http"},
                {"server", proxyServer},
                {"server_port", transport_proxy_port},
            };
            if (!transport_proxy_user.isEmpty()) proxy["username"] = transport_proxy_user;
            if (!transport_proxy_password.isEmpty()) proxy["password"] = transport_proxy_password;
            result.extra_outbounds.append(proxy);
        }

        result.outbound = outbound;
        return result;
    }
} // namespace WaslaGui_fmt
