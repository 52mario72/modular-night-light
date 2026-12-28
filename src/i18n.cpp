// SPDX-License-Identifier: GPL-2.0-or-later
#include "i18n.h"

#include <QCoreApplication>
#include <QTranslator>

void installTranslations(QCoreApplication &app, const QLocale &locale)
{
    QStringList exact;
    const auto collect = [&exact](const QStringList &tags) {
        for (const QString &tag : tags) {
            const QLocale locale(tag);
            const QString name = locale.name();
            if (!name.isEmpty() && name != QStringLiteral("C") && !exact.contains(name)) {
                exact.append(name);
            }
        }
    };

    collect(locale.uiLanguages());
    collect({locale.name()});

    QStringList candidates = exact;
    for (const QString &name : exact) {
        const QString language = name.section(QLatin1Char('_'), 0, 0);
        if (language != name && !candidates.contains(language)) {
            candidates.append(language);
        }
    }

    for (const QString &name : candidates) {
        auto *translator = new QTranslator(&app);
        if (translator->load(QStringLiteral(":/i18n/luzroja_%1.qm").arg(name))) {
            app.installTranslator(translator);
            return;
        }
        delete translator;
    }
}
