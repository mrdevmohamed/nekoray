#pragma once

#include <QButtonGroup>
#include <QWidget>
#include "profile_editor.h"

QT_BEGIN_NAMESPACE
namespace Ui {
    class EditSSH;
}
QT_END_NAMESPACE

class EditSSH : public QWidget, public ProfileEditor {
    Q_OBJECT

public:
    explicit EditSSH(QWidget *parent = nullptr);

    ~EditSSH() override;

    void onStart(std::shared_ptr<WaslaGui::ProxyEntity> _ent) override;

    bool onEnd() override;

private:
    void updateAuthFields();

    void updateTransportFields();

    // The transport pills mirror the hidden transport combo: the
    // combo stays the single source of truth, so the index mapping
    // (0 Direct, 1 SSL (SNI), 2 HTTP proxy, 3 Custom payload,
    // 4 WebSocket, 5 WebSocket (TLS), 6 Payload + SSL) and all
    // onStart/onEnd logic are untouched by the redesign.
    void syncTransportPills(int index);

    // Live payload preview: expands the template with the current
    // profile values (same substitutions as the core's
    // expandPayload) and warns when it does not end with a blank
    // line ([crlf][crlf]) — the server will not reply without it.
    void updatePayloadPreview();

    // Shrink (or grow) the edit dialog to the content after a
    // visibility change. The dialog owns the sizing (its scroll
    // area's sizeHint does not reflect the full content height),
    // so this just asks it to resize — invoked by name to avoid a
    // hard dependency on the dialog class. Without this the dialog
    // kept its open-time height, so collapsing a section or
    // switching to a shorter transport left a blank area above
    // Common.
    void resizeDialogToContent();

    Ui::EditSSH *ui;
    QButtonGroup *pillGroup = nullptr;
    std::shared_ptr<WaslaGui::ProxyEntity> ent;
};
