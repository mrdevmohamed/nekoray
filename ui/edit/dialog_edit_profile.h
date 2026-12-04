#ifndef DIALOG_EDIT_PROFILE_H
#define DIALOG_EDIT_PROFILE_H

#include <QDialog>
#include "db/Database.hpp"
#include "profile_editor.h"

#include "ui/widget/FloatCheckBox.h"

namespace Ui {
    class DialogEditProfile;
}

class DialogEditProfile : public QDialog {
    Q_OBJECT

public:
    explicit DialogEditProfile(const QString &_type, int profileOrGroupId, QWidget *parent = nullptr);

    ~DialogEditProfile() override;

public slots:

    void accept() override;

    // Size the dialog to its content, capped to the screen so
    // OK/Cancel stay reachable (the left column scrolls past that
    // point). Called after any visibility change that alters the
    // content height — including from the inner editors, which
    // invoke it without depending on this class.
    void resizeToContent();

private slots:

    void on_custom_outbound_edit_clicked();

    void on_custom_config_edit_clicked();

    void on_certificate_edit_clicked();

    void on_apply_to_group_clicked();

private:
    Ui::DialogEditProfile *ui;

    std::map<QWidget *, FloatCheckBox *> apply_to_group_ui;

    QWidget *innerWidget{};
    ProfileEditor *innerEditor{};

    QString type;
    int groupId;
    bool newEnt = false;
    std::shared_ptr<WaslaGui::ProxyEntity> ent;

    QString network_title_base;

    struct {
        QString custom_outbound;
        QString custom_config;
        QString certificate;
    } CACHE;

    void typeSelected(const QString &newType);

    bool onEnd();

    void editor_cache_updated_impl();

    void do_apply_to_group(const std::shared_ptr<WaslaGui::Group> &group, QWidget *key);

    // The actual sizing pass (activate layouts, size to content,
    // cap to screen). resizeToContent() runs it immediately and
    // once more on the next event loop, when nested sizeHints have
    // settled.
    void applyContentSize();

    // True while a deferred sizing pass is already queued.
    bool m_resizeScheduled = false;
};

#endif // DIALOG_EDIT_PROFILE_H
