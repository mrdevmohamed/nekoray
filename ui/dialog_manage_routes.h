#pragma once

#include <QDialog>
#include <QMenu>

#include "3rdparty/qv2ray/v2/ui/QvAutoCompleteTextEdit.hpp"
#include "main/WaslaGui.hpp"

QT_BEGIN_NAMESPACE
class QComboBox;
class QPushButton;
class QTableWidget;
QT_END_NAMESPACE

namespace WaslaGui {
    class ProxyEntity; // db/ProxyEntity.hpp, included by dialog_manage_routes.cpp
}

QT_BEGIN_NAMESPACE
namespace Ui {
    class DialogManageRoutes;
}
QT_END_NAMESPACE

class DialogManageRoutes : public QDialog {
    Q_OBJECT

public:
    explicit DialogManageRoutes(QWidget *parent = nullptr);

    ~DialogManageRoutes() override;

private:
    Ui::DialogManageRoutes *ui;

    struct {
        QString custom_route;
        QString custom_route_global;
    } CACHE;

    QMenu *builtInSchemesMenu;
    Qv2ray::ui::widgets::AutoCompleteTextEdit *directDomainTxt;
    Qv2ray::ui::widgets::AutoCompleteTextEdit *proxyDomainTxt;
    Qv2ray::ui::widgets::AutoCompleteTextEdit *blockDomainTxt;
    //
    Qv2ray::ui::widgets::AutoCompleteTextEdit *directIPTxt;
    Qv2ray::ui::widgets::AutoCompleteTextEdit *blockIPTxt;
    Qv2ray::ui::widgets::AutoCompleteTextEdit *proxyIPTxt;
    //
    // Host -> Profile routing table (Phase B): one row per pattern,
    // profile picker in the second column. Built programmatically in
    // the constructor into the hostProfileLayout placeholder in the .ui.
    QTableWidget *hostProfileTable;
    QPushButton *hostProfileAddBtn;
    QPushButton *hostProfileRemoveBtn;

    // Non-chain profiles of the current group, sorted by id: the only
    // eligible route targets in v1 (chains are skipped by ConfigBuilder).
    [[nodiscard]] QList<std::shared_ptr<WaslaGui::ProxyEntity>> eligibleHostRouteProfiles() const;

    QComboBox *createHostProfileCombo(int selectedProfileId);
    void addHostProfileRow(const QString &pattern, int profileId);
    void refreshHostProfileTable(const QString &json);
    [[nodiscard]] QString serializeHostProfileTable() const;
    void updateHostProfileAddEnabled();
    //
    WaslaGui::Routing routing_cn_lan = WaslaGui::Routing(1);
    WaslaGui::Routing routing_global = WaslaGui::Routing(0);
    //
    QString title_base;
    QString active_routing;

public slots:

    void accept() override;

    QList<QAction *> getBuiltInSchemes();

    QAction *schemeToAction(const QString &name, const WaslaGui::Routing &scheme);

    void UpdateDisplayRouting(WaslaGui::Routing *conf, bool qv);

    void SaveDisplayRouting(WaslaGui::Routing *conf);

    void on_load_save_clicked();
};
