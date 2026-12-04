#pragma once

#include <QWidget>
#include "profile_editor.h"

QT_BEGIN_NAMESPACE
class QComboBox;
class QPlainTextEdit;
namespace Ui {
    class EditOpenVPN;
}
QT_END_NAMESPACE

class EditOpenVPN : public QWidget, public ProfileEditor {
    Q_OBJECT

public:
    explicit EditOpenVPN(QWidget *parent = nullptr);

    ~EditOpenVPN() override;

    void onStart(std::shared_ptr<WaslaGui::ProxyEntity> _ent) override;

    bool onEnd() override;

private:
    // Auth: the user/pass fields (and the empty-credentials note)
    // only apply while auth-user-pass is on.
    void updateAuthFields();

    // TLS wrap: the key widgets only apply while a wrap type is
    // selected, and the direction row only for tls-auth.
    void updateWrapFields();

    // One material (CA / cert / key / wrap key): the mode combo
    // switches between the pasted text and the file path. Both
    // widgets keep their values while hidden — inline text wins
    // over the path at emit time, so nothing is lost by switching.
    void updateMaterialMode(QComboBox *mode, QPlainTextEdit *text, QWidget *pathRow);

    Ui::EditOpenVPN *ui;
    std::shared_ptr<WaslaGui::ProxyEntity> ent;
};
