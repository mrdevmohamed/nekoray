#pragma once

#include <QPixmap>

namespace Icon {

    // Tray icon states (the cat icon set, one cat in all three):
    //   NONE       - stopped: sad cat, cables far apart
    //   CONNECTING - starting: cat holding the two plugs apart
    //   RUNNING    - running: excited cat, plugs joined
    enum TrayIconStatus {
        NONE,
        CONNECTING,
        RUNNING,
    };

    QPixmap GetTrayIcon(TrayIconStatus status);

    // The main app icon (the connected cat), used for the window icon.
    QPixmap GetAppIcon();

    QPixmap GetMaterialIcon(const QString &name);

} // namespace Icon
