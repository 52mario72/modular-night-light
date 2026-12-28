// SPDX-License-Identifier: GPL-2.0-or-later
#include "i18n.h"
#include "schedule.h"

#include <QCoreApplication>
#include <QLocale>
#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString tag = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("en_US");
    const QLocale locale(tag);
    installTranslations(app, locale);

    const auto expect = [](const QString &actual, const QString &expected, const char *what) {
        if (actual != expected) {
            std::fprintf(stderr, "%s: got \"%s\", expected \"%s\"\n",
                what, qPrintable(actual), qPrintable(expected));
            return false;
        }
        return true;
    };
    const auto expectsSpanish = locale.language() == QLocale::Spanish;
    bool ok = true;
    ok &= expect(Schedule::label(0), expectsSpanish ? QStringLiteral("Fase 1") : QStringLiteral("Phase 1"), "schedule phase");
    ok &= expect(Schedule::label(-1), expectsSpanish ? QStringLiteral("Día") : QStringLiteral("Day"), "schedule day");
    ok &= expect(QCoreApplication::translate("Main", "Night Light phases"),
        expectsSpanish ? QStringLiteral("Luz nocturna por fases") : QStringLiteral("Night Light phases"), "main heading");
    ok &= expect(QCoreApplication::translate("PhaseTimeline", "KDE sunset"),
        expectsSpanish ? QStringLiteral("Puesta de sol de KDE") : QStringLiteral("KDE sunset"), "timeline label");
    ok &= expect(QCoreApplication::translate("Controller", "KDE has control"),
        expectsSpanish ? QStringLiteral("KDE tiene el control") : QStringLiteral("KDE has control"), "controller status");
    ok &= expect(QCoreApplication::translate("main", "Quit"),
        expectsSpanish ? QStringLiteral("Salir") : QStringLiteral("Quit"), "tray action");
    return ok ? 0 : 1;
}
