// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KConfig>
#include <kconfig_version.h>

inline bool syncConfig(KConfig &config)
{
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    return config.syncNow();
#else
    return config.sync();
#endif
}
