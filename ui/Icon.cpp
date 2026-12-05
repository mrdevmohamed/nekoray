#include "Icon.hpp"

#include "main/WaslaGui.hpp"

QPixmap Icon::GetTrayIcon(Icon::TrayIconStatus status) {
    // One cat icon per state; the state is the whole icon now, no
    // coloured badge is drawn over the app icon anymore.
    QString name;
    switch (status) {
    case TrayIconStatus::CONNECTING:
        name = "tray/wasla-connecting.png";
        break;
    case TrayIconStatus::RUNNING:
        name = "tray/wasla-connected.png";
        break;
    case TrayIconStatus::NONE:
    default:
        name = "tray/wasla-disconnected.png";
        break;
    }

    QPixmap pixmap(":/wasla/" + name);
    if (!pixmap.isNull()) return pixmap;

    // Fallback: the main app icon (e.g. a stale resource build).
    return GetAppIcon();
}

QPixmap Icon::GetAppIcon() {
    // software embedded icon
    auto pixmap = QPixmap(":/wasla/" + software_name.toLower() + ".png");
    if (!pixmap.isNull()) return pixmap;

    // software pack icon
    pixmap = QPixmap("../" + software_name.toLower() + ".png");
    if (!pixmap.isNull()) return pixmap;

    // user icon
    pixmap = QPixmap("./" + software_name.toLower() + ".png");
    return pixmap;
}

QPixmap Icon::GetMaterialIcon(const QString &name) {
    QPixmap pixmap(":/icon/material/" + name + ".svg");
    return pixmap;
}
