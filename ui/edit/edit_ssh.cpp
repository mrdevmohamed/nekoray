#include "edit_ssh.h"
#include "ui_edit_ssh.h"

#include "fmt/Preset.hpp"
#include "fmt/SSHBean.hpp"
#include "payload_editor.h"

#include <QButtonGroup>
#include <QFileDialog>
#include <QFontDatabase>
#include <QMetaObject>
#include <QToolButton>

EditSSH::EditSSH(QWidget *parent) : QWidget(parent), ui(new Ui::EditSSH) {
    ui->setupUi(this);
    ui->utlsFingerprint->addItems(Preset::SingBox::UtlsFingerPrint);
    connect(ui->auth_method, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateAuthFields();
        resizeDialogToContent();
    });
    // Transport pills (approved redesign): the pills switch the
    // transport combo, which stays hidden but remains the single
    // source of truth — so the index mapping (0 Direct, 1 SSL
    // (SNI), 2 HTTP proxy, 3 Custom payload, 4 WebSocket,
    // 5 WebSocket (TLS), 6 Payload + SSL) and all onStart/onEnd
    // logic are untouched.
    ui->transport->setVisible(false);
    pillGroup = new QButtonGroup(this);
    pillGroup->setExclusive(true);
    pillGroup->addButton(ui->pill_direct, 0);
    pillGroup->addButton(ui->pill_tls, 1);
    pillGroup->addButton(ui->pill_http, 2);
    pillGroup->addButton(ui->pill_payload, 3);
    pillGroup->addButton(ui->pill_ws, 4);
    pillGroup->addButton(ui->pill_wss, 5);
    pillGroup->addButton(ui->pill_tls_payload, 6);
    connect(pillGroup, &QButtonGroup::idClicked, this, [=](int id) {
        ui->transport->setCurrentIndex(id);
    });
    connect(ui->transport, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int idx) {
        updateTransportFields();
        syncTransportPills(idx);
        resizeDialogToContent();
    });
    // Collapsible sections.
    connect(ui->ssh_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->ssh_section->setVisible(checked);
        ui->ssh_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
        resizeDialogToContent();
    });
    connect(ui->transport_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->transport_section->setVisible(checked);
        ui->transport_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
        resizeDialogToContent();
    });
    // Payload live preview (monospace, like the editor itself).
    ui->payload_preview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    connect(ui->payload, &QPlainTextEdit::textChanged, this, [=] { updatePayloadPreview(); });
    connect(ui->ssh_host, &QLineEdit::textChanged, this, [=] { updatePayloadPreview(); });
    connect(ui->ssh_port, QOverload<int>::of(&QSpinBox::valueChanged), this, [=] { updatePayloadPreview(); });
    connect(ui->payload_preset, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int idx) {
        // Presets are verbatim from design §7 — do NOT "fix" them:
        // header case differs between templates on purpose and the
        // vpnhck HTTP template uses an absolute-form request line.
        // Applying a preset fills the text area; the combo then goes
        // back to "Apply a preset…" so an edited template is never
        // mislabelled as a preset.
        static const QStringList presets = {
            "GET / HTTP/1.1[crlf]Host: [host][crlf]Connection: Upgrade[crlf]User-Agent: [ua][crlf]Upgrade: websocket[crlf][crlf]",
            "GET wss://de1.vpnhck.site/ HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: Websocket[crlf]Connection: Keep-Alive[crlf][crlf]",
            "GET / HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: websocket[crlf][crlf]",
            "GET / HTTP/1.1[crlf]Host: uk.sshws.net[crlf]Upgrade: websocket[crlf][crlf]",
            "CONNECT [host_port] HTTP/1.1[crlf]Host: [host_port][crlf][crlf]",
            "GET http://[host_port]/ HTTP/1.1[crlf]Host: [host_port][crlf][crlf]",
            "POST http://[host_port]/ HTTP/1.1[crlf]Host: [host_port][crlf]Content-Length: 0[crlf][crlf]",
        };
        if (idx < 1 || idx > presets.size()) return;
        ui->payload->setPlainText(presets[idx - 1]);
        ui->payload_preset->setCurrentIndex(0);
    });
    connect(ui->key_file_browse, &QPushButton::clicked, this, [=] {
        auto fn = QFileDialog::getOpenFileName(get_edit_dialog(), tr("Select private key file"), QDir::homePath(),
                                               "", nullptr, QFileDialog::Option::ReadOnly);
        if (!fn.isEmpty()) ui->private_key_path->setText(fn);
    });
    syncTransportPills(0);
}

EditSSH::~EditSSH() {
    delete ui;
}

void EditSSH::syncTransportPills(int index) {
    if (pillGroup) {
        if (auto *button = pillGroup->button(index)) button->setChecked(true);
    }
}

void EditSSH::resizeDialogToContent() {
    if (!get_edit_dialog) return;
    auto *dlg = get_edit_dialog();
    if (!dlg) return;
    QMetaObject::invokeMethod(dlg, "resizeToContent", Qt::DirectConnection);
}

void EditSSH::updatePayloadPreview() {
    // The preview resolves the sshd address exactly like the core
    // (resolveSSHHost/resolveSSHPort in sshx/options.go): the
    // configured SSH server fields, falling back to the front
    // endpoint (the profile Address/Port at the top of the dialog).
    QString frontHost;
    if (get_edit_text_serverAddress) frontHost = get_edit_text_serverAddress();
    if (frontHost.isEmpty() && ent) frontHost = ent->SSHBean()->serverAddress;
    auto sshHost = ui->ssh_host->text().trimmed();
    if (sshHost.isEmpty()) sshHost = frontHost;
    const auto expanded =
        PayloadPlaceholders::expand(ui->payload->toPlainText(), sshHost, ui->ssh_port->value());
    ui->payload_preview->setPlainText(expanded);
    if (expanded.endsWith(QStringLiteral("\r\n\r\n"))) {
        ui->payload_status->setText(tr("Ends with a blank line — the server will reply."));
    } else {
        ui->payload_status->setText(
            tr("Does not end with a blank line — the server may not reply. End the template with [crlf][crlf]."));
    }
}

void EditSSH::updateAuthFields() {
    // Combo index: 0 password, 1 key file, 2 key paste, 3 key + passphrase.
    auto idx = ui->auth_method->currentIndex();
    auto showPassword = idx == 0;
    auto showKeyFile = idx == 1 || idx == 3;
    auto showKeyPaste = idx == 2 || idx == 3;
    auto showPassphrase = idx == 3;

    ui->password_l->setVisible(showPassword);
    ui->password->setVisible(showPassword);
    ui->key_file_l->setVisible(showKeyFile);
    ui->private_key_path->setVisible(showKeyFile);
    ui->key_file_browse->setVisible(showKeyFile);
    ui->key_paste_l->setVisible(showKeyPaste);
    ui->private_key->setVisible(showKeyPaste);
    ui->passphrase_l->setVisible(showPassphrase);
    ui->private_key_passphrase->setVisible(showPassphrase);
}

void EditSSH::updateTransportFields() {
    // Combo index: 0 Direct, 1 SSL (SNI), 2 HTTP proxy, 3 Custom
    // payload, 4 WebSocket, 5 WebSocket (TLS), 6 Payload + SSL.
    // The TLS group is the 2b set (also used by WSS, on top of the
    // WS upgrade, and by Payload + SSL, under the payload), the
    // proxy group is the 2a set, the payload group is the 2c set,
    // the WS group is the 2d set.
    auto isTls = ui->transport->currentIndex() == 1;
    auto isHttp = ui->transport->currentIndex() == 2;
    auto isPayload = ui->transport->currentIndex() == 3;
    auto isWs = ui->transport->currentIndex() == 4 || ui->transport->currentIndex() == 5;
    auto isWss = ui->transport->currentIndex() == 5;
    // Phase 2e: Payload + SSL shows BOTH the TLS group and the
    // payload group — the chain is TLS first, payload inside it.
    auto isTlsPayload = ui->transport->currentIndex() == 6;

    ui->direct_note->setVisible(ui->transport->currentIndex() == 0);

    ui->tls_group->setVisible(isTls || isWss || isTlsPayload);
    ui->tls_note->setVisible(isTls);

    ui->http_group->setVisible(isHttp);
    if (ent && isHttp) {
        // HTTP mode: the proxy fields are the editable proxy
        // endpoint, restored from the bean so flipping the
        // transport pills mid-edit never loses them.
        auto bean = ent->SSHBean();
        ui->proxy_server->setText(bean->transport_proxy_server);
        ui->proxy_port->setValue(bean->transport_proxy_port > 0 ? bean->transport_proxy_port : 80);
    }
    // The proxy server/port widgets are ONLY the HTTP proxy fields
    // now. Their old second job — a disabled mirror of the profile
    // Address/Port in payload and WS modes — is gone by design
    // (approved redesign): the front IS the profile Address/Port,
    // shown once at the top of the dialog.

    // The real sshd host/port belong to payload, WS and
    // tls+payload modes: in all three, the front endpoint and the
    // sshd can be different hosts (empty host = front host, port
    // defaults to 22).
    ui->ssh_server_group->setVisible(isPayload || isWs || isTlsPayload);

    ui->payload_group->setVisible(isPayload || isTlsPayload);
    ui->payload_note->setVisible(isPayload);
    ui->tls_payload_note->setVisible(isTlsPayload);

    ui->ws_group->setVisible(isWs);

    updatePayloadPreview();
}

void EditSSH::onStart(std::shared_ptr<WaslaGui::ProxyEntity> _ent) {
    this->ent = _ent;
    auto bean = this->ent->SSHBean();

    ui->user->setText(bean->user);
    ui->password->setText(bean->password);
    ui->private_key_path->setText(bean->private_key_path);
    ui->private_key->setPlainText(bean->private_key);
    ui->private_key_passphrase->setText(bean->private_key_passphrase);
    ui->host_key->setText(bean->host_key);
    ui->client_version->setText(bean->client_version);

    // Pick the combo entry that matches the stored fields.
    int idx = 0;
    if (bean->auth_method == WaslaGui_fmt::SSHBean::auth_KeyAndPassphrase) {
        idx = 3;
    } else if (!bean->private_key_path.isEmpty()) {
        idx = 1;
    } else if (!bean->private_key.isEmpty()) {
        idx = 2;
    }
    ui->auth_method->setCurrentIndex(idx);
    updateAuthFields();

    ui->sni->setText(bean->transport_sni);
    ui->insecure->setChecked(bean->transport_insecure);
    ui->alpn->setText(bean->transport_alpn);
    ui->utlsFingerprint->setCurrentText(bean->transport_utls_fingerprint);
    ui->proxy_server->setText(bean->transport_proxy_server);
    ui->proxy_port->setValue(bean->transport_proxy_port > 0 ? bean->transport_proxy_port : 80);
    ui->proxy_user->setText(bean->transport_proxy_user);
    ui->proxy_password->setText(bean->transport_proxy_password);
    ui->payload->setPlainText(bean->transport_payload);
    ui->ssh_host->setText(bean->transport_ssh_host);
    ui->ssh_port->setValue(bean->transport_ssh_port > 0 ? bean->transport_ssh_port : 22);
    ui->check_response->setChecked(bean->transport_check_response);
    ui->ws_path->setText(bean->transport_ws_path.isEmpty() ? "/" : bean->transport_ws_path);
    ui->ws_host->setText(bean->transport_ws_host);
    ui->ws_headers->setPlainText(bean->transport_ws_headers);
    ui->transport->setCurrentIndex(bean->transport_type == "tls" ? 1 : bean->transport_type == "http" ? 2
                                  : bean->transport_type == "payload" ? 3 : bean->transport_type == "ws" ? 4
                                  : bean->transport_type == "wss" ? 5 : bean->transport_type == "tls+payload" ? 6
                                                                      : 0);
    updateTransportFields();
    syncTransportPills(ui->transport->currentIndex());
}

bool EditSSH::onEnd() {
    auto bean = this->ent->SSHBean();
    auto idx = ui->auth_method->currentIndex();

    bean->user = ui->user->text();
    bean->host_key = ui->host_key->text().trimmed();
    bean->client_version = ui->client_version->text().trimmed();

    // Only keep the transport fields that belong to the selected
    // transport, so a TLS SNI / proxy address the user switched away
    // from is not kept (or emitted) — same convention as the auth
    // fields above.
    if (ui->transport->currentIndex() == 1) {
        bean->transport_type = "tls";
        bean->transport_sni = ui->sni->text().trimmed();
        bean->transport_insecure = ui->insecure->isChecked();
        bean->transport_alpn = ui->alpn->text().trimmed();
        bean->transport_utls_fingerprint = ui->utlsFingerprint->currentText();
        bean->transport_proxy_server.clear();
        bean->transport_proxy_port = 80;
        bean->transport_proxy_user.clear();
        bean->transport_proxy_password.clear();
        bean->transport_payload.clear();
        bean->transport_ssh_host.clear();
        bean->transport_ssh_port = 22;
        bean->transport_check_response = true;
        bean->transport_ws_path = "/";
        bean->transport_ws_host.clear();
        bean->transport_ws_headers.clear();
    } else if (ui->transport->currentIndex() == 2) {
        bean->transport_type = "http";
        bean->transport_proxy_server = ui->proxy_server->text().trimmed();
        bean->transport_proxy_port = ui->proxy_port->value();
        bean->transport_proxy_user = ui->proxy_user->text().trimmed();
        bean->transport_proxy_password = ui->proxy_password->text();
        bean->transport_sni.clear();
        bean->transport_insecure = false;
        bean->transport_alpn.clear();
        bean->transport_utls_fingerprint.clear();
        bean->transport_payload.clear();
        bean->transport_ssh_host.clear();
        bean->transport_ssh_port = 22;
        bean->transport_check_response = true;
        bean->transport_ws_path = "/";
        bean->transport_ws_host.clear();
        bean->transport_ws_headers.clear();
    } else if (ui->transport->currentIndex() == 3) {
        // Phase 2c: the front proxy is the profile Address/Port
        // (serverAddress/serverPort, saved by the dialog). The
        // proxy server/port fields belong to HTTP mode only and
        // are cleared here, same as the other foreign fields.
        bean->transport_type = "payload";
        bean->transport_payload = ui->payload->toPlainText();
        bean->transport_ssh_host = ui->ssh_host->text().trimmed();
        bean->transport_ssh_port = ui->ssh_port->value();
        bean->transport_check_response = ui->check_response->isChecked();
        bean->transport_sni.clear();
        bean->transport_insecure = false;
        bean->transport_alpn.clear();
        bean->transport_utls_fingerprint.clear();
        bean->transport_proxy_server.clear();
        bean->transport_proxy_port = 80;
        bean->transport_proxy_user.clear();
        bean->transport_proxy_password.clear();
        bean->transport_ws_path = "/";
        bean->transport_ws_host.clear();
        bean->transport_ws_headers.clear();
    } else if (ui->transport->currentIndex() == 6) {
        // Phase 2e: Payload + SSL keeps BOTH the TLS fields and
        // the payload fields (the union of the tls and payload
        // branches above); the front is the profile Address/Port
        // (serverAddress/serverPort, saved by the dialog). The
        // proxy server/port fields belong to HTTP mode only and
        // are cleared here, same as the other foreign fields.
        bean->transport_type = "tls+payload";
        bean->transport_sni = ui->sni->text().trimmed();
        bean->transport_insecure = ui->insecure->isChecked();
        bean->transport_alpn = ui->alpn->text().trimmed();
        bean->transport_utls_fingerprint = ui->utlsFingerprint->currentText();
        bean->transport_payload = ui->payload->toPlainText();
        bean->transport_ssh_host = ui->ssh_host->text().trimmed();
        bean->transport_ssh_port = ui->ssh_port->value();
        bean->transport_check_response = ui->check_response->isChecked();
        bean->transport_proxy_server.clear();
        bean->transport_proxy_port = 80;
        bean->transport_proxy_user.clear();
        bean->transport_proxy_password.clear();
        bean->transport_ws_path = "/";
        bean->transport_ws_host.clear();
        bean->transport_ws_headers.clear();
    } else if (ui->transport->currentIndex() == 4 || ui->transport->currentIndex() == 5) {
        // Phase 2d: the front WS endpoint is the profile
        // Address/Port (serverAddress/serverPort, saved by the
        // dialog). The proxy server/port fields belong to HTTP
        // mode only and are cleared here. Plain ws clears the TLS
        // fields; wss keeps them (the TLS wrap applies on top of
        // the WS upgrade).
        auto isWss = ui->transport->currentIndex() == 5;
        bean->transport_type = isWss ? "wss" : "ws";
        bean->transport_ws_path = ui->ws_path->text().trimmed();
        if (bean->transport_ws_path.isEmpty()) bean->transport_ws_path = "/";
        bean->transport_ws_host = ui->ws_host->text().trimmed();
        bean->transport_ws_headers = ui->ws_headers->toPlainText().trimmed();
        bean->transport_ssh_host = ui->ssh_host->text().trimmed();
        bean->transport_ssh_port = ui->ssh_port->value();
        bean->transport_check_response = true;
        if (isWss) {
            bean->transport_sni = ui->sni->text().trimmed();
            bean->transport_insecure = ui->insecure->isChecked();
            bean->transport_alpn = ui->alpn->text().trimmed();
            bean->transport_utls_fingerprint = ui->utlsFingerprint->currentText();
        } else {
            bean->transport_sni.clear();
            bean->transport_insecure = false;
            bean->transport_alpn.clear();
            bean->transport_utls_fingerprint.clear();
        }
        bean->transport_proxy_server.clear();
        bean->transport_proxy_port = 80;
        bean->transport_proxy_user.clear();
        bean->transport_proxy_password.clear();
        bean->transport_payload.clear();
    } else {
        bean->transport_type.clear();
        bean->transport_sni.clear();
        bean->transport_insecure = false;
        bean->transport_alpn.clear();
        bean->transport_utls_fingerprint.clear();
        bean->transport_proxy_server.clear();
        bean->transport_proxy_port = 80;
        bean->transport_proxy_user.clear();
        bean->transport_proxy_password.clear();
        bean->transport_payload.clear();
        bean->transport_ssh_host.clear();
        bean->transport_ssh_port = 22;
        bean->transport_check_response = true;
        bean->transport_ws_path = "/";
        bean->transport_ws_host.clear();
        bean->transport_ws_headers.clear();
    }

    // Only keep the fields that belong to the selected auth method, so a
    // key/password the user switched away from is not kept (or emitted).
    if (idx == 0) {
        bean->auth_method = WaslaGui_fmt::SSHBean::auth_Password;
        bean->password = ui->password->text();
        bean->private_key.clear();
        bean->private_key_path.clear();
        bean->private_key_passphrase.clear();
    } else if (idx == 1) {
        bean->auth_method = WaslaGui_fmt::SSHBean::auth_PrivateKey;
        bean->password.clear();
        bean->private_key.clear();
        bean->private_key_path = ui->private_key_path->text().trimmed();
        bean->private_key_passphrase.clear();
    } else if (idx == 2) {
        bean->auth_method = WaslaGui_fmt::SSHBean::auth_PrivateKey;
        bean->password.clear();
        bean->private_key = ui->private_key->toPlainText().trimmed();
        bean->private_key_path.clear();
        bean->private_key_passphrase.clear();
    } else {
        bean->auth_method = WaslaGui_fmt::SSHBean::auth_KeyAndPassphrase;
        bean->password.clear();
        bean->private_key = ui->private_key->toPlainText().trimmed();
        bean->private_key_path = ui->private_key_path->text().trimmed();
        bean->private_key_passphrase = ui->private_key_passphrase->text();
    }
    return true;
}
