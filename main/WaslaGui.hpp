#pragma once

#include "Const.hpp"
#include "WaslaGui_Utils.hpp"
#include "WaslaGui_ConfigItem.hpp"
#include "WaslaGui_DataStore.hpp"

// Switch core support

namespace WaslaGui {
    inline int coreType = CoreType::SING_BOX;

    QString FindCoreAsset(const QString &name);

    QString FindWaslaCoreRealPath();

    bool IsAdmin();
} // namespace WaslaGui

#define ROUTES_PREFIX_NAME QStringLiteral("routes_box")
#define ROUTES_PREFIX QString(ROUTES_PREFIX_NAME + "/")
