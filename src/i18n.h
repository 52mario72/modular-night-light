// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QLocale>

class QCoreApplication;

// Install the translation matching the user's locale, when one is available.
// English is the source language and the fallback.
void installTranslations(QCoreApplication &app, const QLocale &locale = QLocale::system());
