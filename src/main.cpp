// SPDX-License-Identifier: GPL-2.0-or-later
#include "controller.h"
#include "i18n.h"

#include <KStatusNotifierItem>
#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMenu>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <csignal>
#include <sys/signalfd.h>
#include <unistd.h>

namespace {
const auto appId = QStringLiteral("io.github.luzroja.LuzRoja");
const auto iconName = QStringLiteral("redshift-status-on");
}

int main(int argc, char **argv)
{
    sigset_t signalsToWatch;
    sigemptyset(&signalsToWatch);
    sigaddset(&signalsToWatch, SIGINT);
    sigaddset(&signalsToWatch, SIGTERM);
    const bool signalsBlocked = pthread_sigmask(SIG_BLOCK, &signalsToWatch, nullptr) == 0;
    for (int i = 1; i < argc; ++i) {
        const QByteArray argument(argv[i]);
        if (argument == "--screenshot" || argument.startsWith("--screenshot=")) {
            qputenv("QT_QPA_PLATFORM", "offscreen");
            qputenv("QT_QUICK_BACKEND", "software");
        }
    }

    QApplication app(argc, argv);
    installTranslations(app);
    app.setApplicationName(QStringLiteral("LuzRoja"));
    app.setApplicationVersion(QStringLiteral(LUZROJA_VERSION));
    app.setDesktopFileName(appId);
    app.setWindowIcon(QIcon::fromTheme(iconName));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main", "Multi-phase Night Light scheduler for KDE Plasma"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption trayOption(QStringLiteral("tray"), QCoreApplication::translate("main", "Start in the system tray."));
    const QCommandLineOption dryOption(QStringLiteral("dry-run"), QCoreApplication::translate("main", "Simulate without writing settings."));
    const QCommandLineOption screenshotOption(QStringLiteral("screenshot"),
        QCoreApplication::translate("main", "Save a screenshot of the simulation."), QStringLiteral("PNG"));
    const QCommandLineOption restoreOption(QStringLiteral("restore-kde"),
        QCoreApplication::translate("main", "Restore KDE from the recovery record."));
    parser.addOptions({trayOption, dryOption, screenshotOption, restoreOption});
    parser.process(app);
    const bool screenshot = parser.isSet(screenshotOption);
    const bool dryRun = screenshot || parser.isSet(dryOption);
    const bool restore = parser.isSet(restoreOption);
    if (restore && dryRun) {
        qCritical().noquote() << QCoreApplication::translate("main", "Cannot combine --restore-kde with simulation mode.");
        return 2;
    }

    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty()) {
        qCritical().noquote() << QCoreApplication::translate("main", "Session runtime directory not found.");
        return 1;
    }
    const auto endpoint = runtime + QStringLiteral("/luzroja") + (dryRun ? QStringLiteral("-prueba") : QString{});
    QLockFile lock(endpoint + QStringLiteral(".lock"));
    lock.setStaleLockTime(0);
    if (!screenshot && !lock.tryLock(1500)) {
        if (restore) {
            qCritical().noquote() << QCoreApplication::translate("main", "Close LuzRoja before restoring KDE.");
            return 1;
        }
        QLocalSocket client;
        client.connectToServer(endpoint);
        return client.waitForConnected(1500) ? 0 : 1;
    }

    QLocalServer server;
    if (!screenshot && !restore) {
        QLocalServer::removeServer(endpoint);
        server.setSocketOptions(QLocalServer::UserAccessOption);
        if (!server.listen(endpoint)) {
            qCritical() << server.errorString();
            return 1;
        }
    }

    const auto kwinFile = qEnvironmentVariable("LUZROJA_KWINRC", QStringLiteral("kwinrc"));
    QDateTime fixedNow;
    if (screenshot) {
        fixedNow = QDateTime(QDate(2026, 12, 26), QTime(23, 15));
    }
    Controller controller(dryRun, kwinFile, fixedNow);
    if (restore) {
        return controller.releaseKde() ? 0 : 1;
    }
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &Controller::shutdown);

    const int signalFd = signalsBlocked ? signalfd(-1, &signalsToWatch, SFD_CLOEXEC | SFD_NONBLOCK) : -1;
    std::unique_ptr<QSocketNotifier> termination;
    if (signalFd >= 0) {
        termination = std::make_unique<QSocketNotifier>(signalFd, QSocketNotifier::Read);
        QObject::connect(termination.get(), &QSocketNotifier::activated, &app, [&app, signalFd] {
            signalfd_siginfo info{};
            if (::read(signalFd, &info, sizeof(info)) == sizeof(info)) {
                app.quit();
            }
        });
    } else if (signalsBlocked) {
        pthread_sigmask(SIG_UNBLOCK, &signalsToWatch, nullptr);
    }

    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    auto *bus = QDBusConnection::sessionBus().interface();
    const bool hasTray = !screenshot && bus
        && bus->isServiceRegistered(QStringLiteral("org.kde.StatusNotifierWatcher")).value();
    bool styleSet = false;
    const auto show = [&] {
        if (!engine) {
            if (!styleSet) {
                QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
                styleSet = true;
            }
            engine = std::make_unique<QQmlApplicationEngine>();
            engine->rootContext()->setContextProperty(QStringLiteral("backend"), &controller);
            engine->load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
            window = engine->rootObjects().isEmpty() ? nullptr
                     : qobject_cast<QQuickWindow *>(engine->rootObjects().first());
            if (!window) {
                QTimer::singleShot(0, &app, [&app] { app.exit(1); });
                return;
            }
            QObject::connect(window, &QWindow::visibleChanged, &app, [&](bool visible) {
                if (!visible && !screenshot) {
                    controller.stopPreview();
                    if (!hasTray) {
                        app.quit();
                    } else {
                        QTimer::singleShot(0, &app, [&] {
                            if (window && !window->isVisible()) {
                                window = nullptr;
                                engine.reset();
                            }
                        });
                    }
                }
            });
        }
        window->showNormal();
        window->requestActivate();
    };
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (server.hasPendingConnections()) {
            server.nextPendingConnection()->deleteLater();
        }
        show();
    });

    std::unique_ptr<KStatusNotifierItem> tray;
    if (hasTray) {
        tray = std::make_unique<KStatusNotifierItem>(appId);
        tray->setTitle(QStringLiteral("LuzRoja"));
        tray->setIconByName(iconName);
        tray->setStatus(KStatusNotifierItem::Active);
        tray->setStandardActionsEnabled(false);
        auto *menu = new QMenu;
        menu->addAction(QCoreApplication::translate("main", "Open LuzRoja"), &app, show);
        auto *toggle = menu->addAction(QCoreApplication::translate("main", "Apply schedule"));
        toggle->setCheckable(true);
        QObject::connect(toggle, &QAction::triggered, &controller, &Controller::setActive);
        menu->addAction(QCoreApplication::translate("main", "Quit"), &app, &QCoreApplication::quit);
        tray->setContextMenu(menu);
        QObject::connect(tray.get(), &KStatusNotifierItem::activateRequested, &app, show);
        QObject::connect(&controller, &Controller::stateChanged, tray.get(), [&controller, &tray, toggle] {
            const auto state = controller.state();
            toggle->setChecked(state.value(QStringLiteral("active")).toBool());
            const auto description = state.value(QStringLiteral("controlLabel")).toString()
                + QStringLiteral(" · ") + state.value(QStringLiteral("temperature")).toString() + QStringLiteral(" K");
            tray->setToolTip(iconName, QStringLiteral("LuzRoja"), description);
        });
    }
    controller.refresh();
    if (!parser.isSet(trayOption) || !hasTray) {
        show();
    }
    if (screenshot) {
        QTimer::singleShot(350, &app, [&] {
            app.exit(window && window->grabWindow().save(parser.value(screenshotOption)) ? 0 : 1);
        });
    }

    const int result = app.exec();
    termination.reset();
    if (signalFd >= 0) {
        ::close(signalFd);
    }
    return result;
}
