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
        };

        QString DisplayType() override { return "SSH"; };

        CoreObjOutboundBuildResult BuildCoreObjSingBox() override;

        bool TryParseLink(const QString &link);

        QString ToShareLink() override;
    };
} // namespace WaslaGui_fmt
