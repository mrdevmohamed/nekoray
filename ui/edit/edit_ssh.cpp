#include "edit_ssh.h"
#include "ui_edit_ssh.h"

#include "fmt/Preset.hpp"
#include "fmt/SSHBean.hpp"

#include <QFileDialog>

EditSSH::EditSSH(QWidget *parent) : QWidget(parent), ui(new Ui::EditSSH) {
    ui->setupUi(this);
    ui->utlsFingerprint->addItems(Preset::SingBox::UtlsFingerPrint);
    connect(ui->auth_method, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateAuthFields();
    });
    connect(ui->transport, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateTransportFields();
    });
    connect(ui->key_file_browse, &QPushButton::clicked, this, [=] {
        auto fn = QFileDialog::getOpenFileName(get_edit_dialog(), tr("Select private key file"), QDir::homePath(),
                                               "", nullptr, QFileDialog::Option::ReadOnly);
        if (!fn.isEmpty()) ui->private_key_path->setText(fn);
    });
}

EditSSH::~EditSSH() {
    delete ui;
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
    // Combo index: 0 Direct, 1 SSL (SNI). Later phases add more
    // entries here; the TLS group below is the 2b set only.
    auto isTls = ui->transport->currentIndex() == 1;

    ui->sni_l->setVisible(isTls);
    ui->sni->setVisible(isTls);
    ui->insecure->setVisible(isTls);
    ui->alpn_l->setVisible(isTls);
    ui->alpn->setVisible(isTls);
    ui->utls_l->setVisible(isTls);
    ui->utlsFingerprint->setVisible(isTls);
    ui->tls_note->setVisible(isTls);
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
    ui->transport->setCurrentIndex(bean->transport_type == "tls" ? 1 : 0);
    updateTransportFields();
}

bool EditSSH::onEnd() {
    auto bean = this->ent->SSHBean();
    auto idx = ui->auth_method->currentIndex();

    bean->user = ui->user->text();
    bean->host_key = ui->host_key->text().trimmed();
    bean->client_version = ui->client_version->text().trimmed();

    // Only keep the transport fields that belong to the selected
    // transport, so a TLS SNI the user switched away from is not
    // kept (or emitted) — same convention as the auth fields above.
    if (ui->transport->currentIndex() == 1) {
        bean->transport_type = "tls";
        bean->transport_sni = ui->sni->text().trimmed();
        bean->transport_insecure = ui->insecure->isChecked();
        bean->transport_alpn = ui->alpn->text().trimmed();
        bean->transport_utls_fingerprint = ui->utlsFingerprint->currentText();
    } else {
        bean->transport_type.clear();
        bean->transport_sni.clear();
        bean->transport_insecure = false;
        bean->transport_alpn.clear();
        bean->transport_utls_fingerprint.clear();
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
