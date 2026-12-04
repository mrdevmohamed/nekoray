#include "edit_openvpn.h"
#include "ui_edit_openvpn.h"

#include "fmt/OpenVPNBean.hpp"

#include <QFileDialog>
#include <QToolButton>

namespace {
    // Pick the material mode from the stored fields: pasted text
    // wins when both are set (same rule as the mapper), file path
    // otherwise, paste by default for a new profile.
    int materialMode(const QString &text, const QString &path) {
        if (!text.trimmed().isEmpty()) return 0;
        if (!path.trimmed().isEmpty()) return 1;
        return 0;
    }
} // namespace

EditOpenVPN::EditOpenVPN(QWidget *parent) : QWidget(parent), ui(new Ui::EditOpenVPN) {
    ui->setupUi(this);

    // Collapsible sections (same idiom as EditSSH).
    connect(ui->server_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->server_section->setVisible(checked);
        ui->server_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
    });
    connect(ui->auth_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->auth_section->setVisible(checked);
        ui->auth_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
    });
    connect(ui->tls_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->tls_section->setVisible(checked);
        ui->tls_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
    });
    connect(ui->options_section_toggle, &QToolButton::toggled, this, [=](bool checked) {
        ui->options_section->setVisible(checked);
        ui->options_section_toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
    });

    connect(ui->auth_user_pass, &QCheckBox::toggled, this, [=](bool) { updateAuthFields(); });
    connect(ui->username, &QLineEdit::textChanged, this, [=](const QString &) { updateAuthFields(); });
    connect(ui->password, &QLineEdit::textChanged, this, [=](const QString &) { updateAuthFields(); });

    connect(ui->tls_wrap_type, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateWrapFields();
    });

    connect(ui->ca_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateMaterialMode(ui->ca_mode, ui->ca_text, ui->ca_path_row);
    });
    connect(ui->cert_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateMaterialMode(ui->cert_mode, ui->cert_text, ui->cert_path_row);
    });
    connect(ui->key_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateMaterialMode(ui->key_mode, ui->key_text, ui->key_path_row);
    });
    connect(ui->tls_wrap_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int) {
        updateMaterialMode(ui->tls_wrap_mode, ui->tls_wrap_key, ui->tls_wrap_key_path_row);
    });

    connect(ui->redirect_gateway, &QCheckBox::toggled, this, [=](bool checked) {
        ui->redirect_gateway_flags->setVisible(checked);
    });

    auto browseFor = [=](QLineEdit *target, const QString &title) {
        auto fn = QFileDialog::getOpenFileName(get_edit_dialog(), title, QDir::homePath(), "", nullptr,
                                               QFileDialog::Option::ReadOnly);
        if (!fn.isEmpty()) target->setText(fn);
    };
    connect(ui->ca_path_browse, &QPushButton::clicked, this,
            [=] { browseFor(ui->ca_path, tr("Select CA certificate file")); });
    connect(ui->cert_path_browse, &QPushButton::clicked, this,
            [=] { browseFor(ui->cert_path, tr("Select client certificate file")); });
    connect(ui->key_path_browse, &QPushButton::clicked, this,
            [=] { browseFor(ui->key_path, tr("Select client key file")); });
    connect(ui->tls_wrap_key_path_browse, &QPushButton::clicked, this,
            [=] { browseFor(ui->tls_wrap_key_path, tr("Select tls-auth / tls-crypt key file")); });

    updateAuthFields();
    updateWrapFields();
}

EditOpenVPN::~EditOpenVPN() {
    delete ui;
}

void EditOpenVPN::updateAuthFields() {
    auto required = ui->auth_user_pass->isChecked();
    ui->auth_fields->setVisible(required);
    // Emphasize the missing credentials: the .ovpn file never
    // carries them, so an imported profile starts empty here — and
    // nothing in the app prompts for them at connect time, so an
    // empty pair means the server will reject the login.
    ui->auth_empty_note->setVisible(required &&
                                    (ui->username->text().trimmed().isEmpty() ||
                                     ui->password->text().isEmpty()));
}

void EditOpenVPN::updateWrapFields() {
    // Combo index: 0 none, 1 tls-auth, 2 tls-crypt, 3 tls-crypt-v2.
    auto idx = ui->tls_wrap_type->currentIndex();
    ui->tls_wrap_group->setVisible(idx > 0);
    // Direction is tls-auth only (sing-box rejects it for
    // tls-crypt); the row stays hidden for the other types.
    ui->tls_wrap_direction_row->setVisible(idx == 1);
}

void EditOpenVPN::updateMaterialMode(QComboBox *mode, QPlainTextEdit *text, QWidget *pathRow) {
    // Mode index: 0 pasted text, 1 file path.
    auto isFile = mode->currentIndex() == 1;
    text->setVisible(!isFile);
    pathRow->setVisible(isFile);
}

void EditOpenVPN::onStart(std::shared_ptr<WaslaGui::ProxyEntity> _ent) {
    this->ent = _ent;
    auto bean = this->ent->OpenVPNBean();

    ui->network->setCurrentText(bean->network.isEmpty() ? "udp" : bean->network);
    ui->extra_remotes->setPlainText(bean->extra_remotes);
    ui->remote_random->setChecked(bean->remote_random);

    ui->auth_user_pass->setChecked(bean->auth_user_pass);
    ui->username->setText(bean->username);
    ui->password->setText(bean->password);
    updateAuthFields();

    ui->ca_text->setPlainText(bean->ca_text);
    ui->ca_path->setText(bean->ca_path);
    ui->ca_mode->setCurrentIndex(materialMode(bean->ca_text, bean->ca_path));
    updateMaterialMode(ui->ca_mode, ui->ca_text, ui->ca_path_row);
    ui->cert_text->setPlainText(bean->cert_text);
    ui->cert_path->setText(bean->cert_path);
    ui->cert_mode->setCurrentIndex(materialMode(bean->cert_text, bean->cert_path));
    updateMaterialMode(ui->cert_mode, ui->cert_text, ui->cert_path_row);
    ui->key_text->setPlainText(bean->key_text);
    ui->key_path->setText(bean->key_path);
    ui->key_mode->setCurrentIndex(materialMode(bean->key_text, bean->key_path));
    updateMaterialMode(ui->key_mode, ui->key_text, ui->key_path_row);

    ui->tls_wrap_type->setCurrentIndex(bean->tls_wrap_type == "tls_auth" ? 1 : bean->tls_wrap_type == "tls_crypt" ? 2
                                      : bean->tls_wrap_type == "tls_crypt_v2" ? 3
                                                                             : 0);
    ui->tls_wrap_key->setPlainText(bean->tls_wrap_key);
    ui->tls_wrap_key_path->setText(bean->tls_wrap_key_path);
    ui->tls_wrap_mode->setCurrentIndex(materialMode(bean->tls_wrap_key, bean->tls_wrap_key_path));
    updateMaterialMode(ui->tls_wrap_mode, ui->tls_wrap_key, ui->tls_wrap_key_path_row);
    ui->tls_wrap_direction->setCurrentIndex(bean->tls_wrap_direction == "server" ? 1
                                            : bean->tls_wrap_direction == "client" ? 2
                                                                                   : 0);
    updateWrapFields();

    ui->tls_server_name->setText(bean->tls_server_name);
    ui->tls_remote_cert->setCurrentIndex(bean->tls_remote_cert == "server" ? 1
                                         : bean->tls_remote_cert == "client" ? 2
                                         : bean->tls_remote_cert == "none" ? 3
                                                                          : 0);
    ui->tls_remote_cert_eku->setText(bean->tls_remote_cert_eku);

    ui->data_ciphers->setText(bean->data_ciphers);
    ui->data_ciphers_fallback->setText(bean->data_ciphers_fallback);
    ui->auth->setText(bean->auth);
    ui->compression->setCurrentText(bean->compression);
    ui->compression_lzo->setCurrentText(bean->compression_lzo);
    ui->topology->setCurrentText(bean->topology);
    ui->mtu->setValue(bean->mtu);
    ui->mss_fix->setValue(bean->mss_fix);
    ui->fragment->setValue(bean->fragment);
    ui->explicit_exit_notify->setValue(bean->explicit_exit_notify);
    ui->route_metric->setValue(bean->route_metric);
    ui->redirect_gateway->setChecked(bean->redirect_gateway);
    ui->redirect_gateway_flags->setText(bean->redirect_gateway_flags);
    ui->redirect_gateway_flags->setVisible(bean->redirect_gateway);
    ui->redirect_private->setChecked(bean->redirect_private);
    ui->route_no_pull->setChecked(bean->route_no_pull);
    ui->block_ipv6->setChecked(bean->block_ipv6);
}

bool EditOpenVPN::onEnd() {
    auto bean = this->ent->OpenVPNBean();

    bean->network = ui->network->currentText();
    bean->extra_remotes = ui->extra_remotes->toPlainText().trimmed();
    bean->remote_random = ui->remote_random->isChecked();

    // Only keep the credentials while auth-user-pass is on, so a
    // pair the user switched away from is not kept (or emitted) —
    // same convention as the SSH auth fields.
    bean->auth_user_pass = ui->auth_user_pass->isChecked();
    if (bean->auth_user_pass) {
        bean->username = ui->username->text().trimmed();
        bean->password = ui->password->text();
    } else {
        bean->username.clear();
        bean->password.clear();
    }

    // Both halves of each material are saved: the hidden one keeps
    // its value while the mode combo shows the other, and inline
    // text wins over the path at emit time.
    bean->ca_text = ui->ca_text->toPlainText().trimmed();
    bean->ca_path = ui->ca_path->text().trimmed();
    bean->cert_text = ui->cert_text->toPlainText().trimmed();
    bean->cert_path = ui->cert_path->text().trimmed();
    bean->key_text = ui->key_text->toPlainText().trimmed();
    bean->key_path = ui->key_path->text().trimmed();

    auto wrapIdx = ui->tls_wrap_type->currentIndex();
    if (wrapIdx == 0) {
        // No wrap selected: clear the wrap fields, same convention
        // as the auth fields above.
        bean->tls_wrap_type.clear();
        bean->tls_wrap_key.clear();
        bean->tls_wrap_key_path.clear();
        bean->tls_wrap_direction.clear();
    } else {
        bean->tls_wrap_type = wrapIdx == 1 ? "tls_auth" : wrapIdx == 2 ? "tls_crypt" : "tls_crypt_v2";
        bean->tls_wrap_key = ui->tls_wrap_key->toPlainText().trimmed();
        bean->tls_wrap_key_path = ui->tls_wrap_key_path->text().trimmed();
        // Direction only applies to tls-auth.
        bean->tls_wrap_direction = wrapIdx == 1 ? (ui->tls_wrap_direction->currentIndex() == 1
                                                       ? "server"
                                                       : ui->tls_wrap_direction->currentIndex() == 2 ? "client"
                                                                                                     : "")
                                                : "";
    }

    bean->tls_server_name = ui->tls_server_name->text().trimmed();
    bean->tls_remote_cert = ui->tls_remote_cert->currentIndex() == 1 ? "server"
                            : ui->tls_remote_cert->currentIndex() == 2 ? "client"
                            : ui->tls_remote_cert->currentIndex() == 3 ? "none"
                                                                       : "";
    bean->tls_remote_cert_eku = ui->tls_remote_cert_eku->text().trimmed();

    bean->data_ciphers = ui->data_ciphers->text().trimmed();
    bean->data_ciphers_fallback = ui->data_ciphers_fallback->text().trimmed();
    bean->auth = ui->auth->text().trimmed();
    bean->compression = ui->compression->currentText().trimmed();
    bean->compression_lzo = ui->compression_lzo->currentText().trimmed();
    bean->topology = ui->topology->currentText();
    bean->mtu = ui->mtu->value();
    bean->mss_fix = ui->mss_fix->value();
    bean->fragment = ui->fragment->value();
    bean->explicit_exit_notify = ui->explicit_exit_notify->value();
    bean->route_metric = ui->route_metric->value();
    bean->redirect_gateway = ui->redirect_gateway->isChecked();
    bean->redirect_gateway_flags = bean->redirect_gateway ? ui->redirect_gateway_flags->text().trimmed() : "";
    bean->redirect_private = ui->redirect_private->isChecked();
    bean->route_no_pull = ui->route_no_pull->isChecked();
    bean->block_ipv6 = ui->block_ipv6->isChecked();
    return true;
}
