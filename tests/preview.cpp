// SPDX-License-Identifier: GPL-2.0-or-later
#include "controller.h"
#include "configsync.h"

#include <QApplication>
#include <QDBusConnection>
#include <QFile>
#include <QProcess>
#include <KConfigGroup>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

class NightLight : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KWin.NightLight")
public:
    QList<uint> values;
    int stops = 0;
public slots:
    void preview(uint temperature) { values.append(temperature); }
    void stopPreview() { ++stops; }
};

static QQuickItem *findItem(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name)
        return item;
    for (auto *child : item->childItems()) {
        if (auto *found = findItem(child, name))
            return found;
    }
    return nullptr;
}

class PreviewTest : public QObject
{
    Q_OBJECT
private slots:
    void syncTemperatures()
    {
        const auto file = QStringLiteral("sync-test-kwinrc");
        KConfig kde(file, KConfig::SimpleConfig);
        KConfigGroup group(&kde, "NightColor");
        group.writeEntry("Active", true);
        group.writeEntry("NightTemperature", 1300);
        QVERIFY(syncConfig(kde));
        Controller controller(false, file, QDateTime(QDate(2026, 12, 24), QTime(21, 45)));
        controller.refresh();
        QCOMPARE(controller.state().value("temperature").toInt(), 4500);
        QCOMPARE(controller.state().value("kdeNightTemp").toInt(), 1300);
        auto setExternal = [&](const QString &key, int value) {
            return QProcess::execute("kwriteconfig6", {"--file", file, "--group", "NightColor",
                "--key", key, "--notify", "--", QString::number(value)});
        };
        QCOMPARE(setExternal("NightTemperature", 1000), 0);
        QTRY_COMPARE(controller.state().value("kdeNightTemp").toInt(), 1000);
        QCOMPARE(controller.state().value("temperature").toInt(), 4500);
        QVERIFY(controller.state().value("active").toBool());
        QCOMPARE(controller.profileData().value("phases").toList().last().toMap().value("temp").toInt(), 1000);
        QCOMPARE(setExternal("DayTemperature", 6100), 0);
        QTRY_COMPARE(controller.state().value("kdeDayTemp").toInt(), 6100);
        QCOMPARE(controller.state().value("kdeNightTemp").toInt(), 1000);
        controller.shutdown();
        kde.reparseConfiguration();
        QCOMPARE(group.readEntry("NightTemperature", 0), 1000);
        QCOMPARE(group.readEntry("DayTemperature", 0), 6100);

    }

    void panelSync()
    {
        const auto dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QFile panel(dir + "/kcmshell6");
        QVERIFY(panel.open(QIODevice::WriteOnly));
        panel.write("#!/bin/sh\nkwriteconfig6 --file panel-kwinrc --group NightColor --key NightTemperature --notify -- 4500\n");
        panel.close();
        QVERIFY(panel.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
        const auto path = qgetenv("PATH");
        qputenv("PATH", dir.toUtf8() + ":" + path);
        KConfig kde("panel-kwinrc", KConfig::SimpleConfig);
        KConfigGroup group(&kde, "NightColor");
        group.writeEntry("Active", true);
        group.writeEntry("NightTemperature", 1300);
        QVERIFY(syncConfig(kde));
        Controller controller(false, "panel-kwinrc", QDateTime(QDate(2026, 12, 24), QTime(21, 45)));
        controller.refresh();
        QCOMPARE(controller.state().value("temperature").toInt(), 4500);
        controller.openKdeNightLight();
        qputenv("PATH", path);
        QVERIFY(controller.state().value("editingKde").toBool());
        QVERIFY(!controller.state().value("ownsKde").toBool());
        QTRY_VERIFY(!controller.state().value("editingKde").toBool());
        QCOMPARE(controller.state().value("kdeNightTemp").toInt(), 4500);
        QVERIFY(controller.state().value("ownsKde").toBool());
        controller.shutdown();
        kde.reparseConfiguration();
        QCOMPARE(group.readEntry("NightTemperature", 0), 4500);
    }

    void dayInterval()
    {
        const QDateTime thursday(QDate(2026, 12, 24), QTime(22, 0));
        Controller controller(true, QStringLiteral("test-kwinrc"), thursday);
        controller.refresh();
        for (int i = 0; i < 4; ++i)
            QVERIFY(controller.removePhase(0));
        QVERIFY(controller.editPhaseTime(0, "23:30"));
        QVERIFY(controller.editEnd("07:15"));
        const auto preview = controller.previewFor();
        QCOMPARE(preview.value("period").toString(), QStringLiteral("23:30 → 07:15"));
        QCOMPARE(preview.value("nextStart").toString(), QStringLiteral("23:30"));
        QCOMPARE(controller.state().value("label").toString(), QStringLiteral("Day"));
        QCOMPARE(controller.state().value("nextLabel").toString(), QStringLiteral("Phase 1"));
        QVERIFY(!controller.editEnd("22:30"));
    }

    void sunset()
    {
        QFile times(qEnvironmentVariable("XDG_CONFIG_HOME") + "/knighttimerc");
        QVERIFY(times.open(QIODevice::WriteOnly));
        times.write("[General]\nSource=Times\n[Times]\nSunsetStart=18:15:00\nSunriseStart=07:20:00\n");
        times.close();
        Controller controller(true, "test-kwinrc", QDateTime(QDate(2026, 12, 24), QTime(19, 0)));
        controller.refresh();
        controller.setSunset(true);
        QCOMPARE(controller.previewFor().value("period").toString(), QStringLiteral("18:15 → 00:00"));
        QCOMPARE(controller.state().value("label").toString(), QStringLiteral("Phase 1"));
        controller.setSunset(false);
        QCOMPARE(controller.previewFor().value("period").toString(), QStringLiteral("20:30 → 00:00"));
        for (int i = 0; i < 4; ++i)
            QVERIFY(controller.removePhase(0));
        controller.setSunset(true);
        controller.setScheduleMode("kde");
        QCOMPARE(controller.previewFor().value("period").toString(), QStringLiteral("18:15 → 07:20"));
        controller.setSunset(false);
        QCOMPARE(controller.previewFor().value("period").toString(), QStringLiteral("23:00 → 07:20"));
    }

    void hourField()
    {
        Controller controller(true, "test-kwinrc");
        controller.refresh();
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend", &controller);
        engine.load(QUrl::fromLocalFile(QStringLiteral(SOURCE_QML)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        for (int i = 0; i < 5; ++i) {
            auto *selector = findItem(window->contentItem(), QStringLiteral("sunsetSelector%1").arg(i));
            QVERIFY(selector);
            QCOMPARE(selector->isVisible(), i == 0);
        }
        auto *button = findItem(window->contentItem(), "Select Start of Phase 1");
        QVERIFY(button);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(button->boundingRect().center()).toPoint());
        QTRY_VERIFY(findItem(window->contentItem(), "Hours for Start of Phase 1"));
        auto *list = findItem(window->contentItem(), "Hours for Start of Phase 1");
        QTRY_VERIFY(list->hasActiveFocus());
        QCOMPARE(list->property("count").toInt(), 24);
        QCOMPARE(list->property("currentIndex").toInt(), 20);
        QTest::keyClick(window, Qt::Key_Up);
        QTest::keyClick(window, Qt::Key_Return);
        const auto period = [&] { return controller.previewFor().value("period").toString(); };
        QTRY_COMPARE(period(), QStringLiteral("19:00 → 00:00"));
        auto *field = findItem(window->contentItem(), "Start of Phase 1");
        QVERIFY(field);
        field->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        for (auto key : {Qt::Key_1, Qt::Key_9, Qt::Key_1, Qt::Key_6, Qt::Key_Return})
            QTest::keyClick(window, key);
        QTRY_COMPARE(period(), QStringLiteral("19:16 → 00:00"));
    }

    void timeline()
    {
        Controller controller(true, QStringLiteral("test-kwinrc"));
        controller.refresh();
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend", &controller);
        engine.load(QUrl::fromLocalFile(QStringLiteral(SOURCE_QML)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *bar = findItem(window->contentItem(), QStringLiteral("phaseTimeline"));
        QVERIFY(bar);
        const auto point = [bar](int minute) {
            return bar->mapToScene({minute * bar->width() / 1440, bar->height()/2}).toPoint();
        };
        auto segment = [&controller](int i) {
            return controller.previewFor().value("segments").toList().at(i).toMap();
        };
        const auto drag = [window, &point](int from, int to) {
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point(from));
            QTest::mouseMove(window, point(to));
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point(to));
        };
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point(1290));
        QTest::mouseMove(window, point(1300));
        QCOMPARE(bar->property("dragging").toInt(), 1);
        QCOMPARE(segment(0).value("end").toString(), QStringLiteral("21:30"));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point(1300));
        QCOMPARE(segment(0).value("end").toString(), QStringLiteral("21:40"));
        QCOMPARE(segment(1).value("time").toString(), QStringLiteral("21:40"));
        QCOMPARE(segment(1).value("end").toString(), QStringLiteral("22:15"));
        drag(1300, 1360);
        QCOMPARE(segment(1).value("time").toString(), QStringLiteral("22:14"));
        drag(0, 60);
        QCOMPARE(segment(4).value("end").toString(), QStringLiteral("01:00"));
        drag(1380, 1440);
        QCOMPARE(segment(4).value("time").toString(), QStringLiteral("00:00"));
        QCOMPARE(segment(3).value("end").toString(), QStringLiteral("00:00"));
    }

    void slider()
    {
        NightLight mock;
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerService("org.kde.KWin"));
        QVERIFY(bus.registerObject("/org/kde/KWin/NightLight", &mock, QDBusConnection::ExportAllSlots));

        Controller controller(false, QStringLiteral("test-kwinrc"));
        controller.setActive(false);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend", &controller);
        engine.load(QUrl::fromLocalFile(QStringLiteral(SOURCE_QML)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *slider = findItem(window->contentItem(), QStringLiteral("Phase 1 temperature"));
        QVERIFY(slider);
        const auto point = [slider](double fraction) {
            return slider->mapToScene({slider->width() * fraction, slider->height()/2}).toPoint();
        };
        const auto initial = slider->property("value").toInt();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point(0.18));
        QTest::mouseMove(window, point(0.55));
        QTest::mouseMove(window, point(0.85));
        QTRY_VERIFY(mock.values.size() >= 2);
        QVERIFY(mock.values.last() < mock.values.first());
        QCOMPARE(mock.stops, 0);
        const auto stored = [&controller] {
            return controller.profileData().value("phases").toList().first().toMap().value("temp").toInt();
        };
        QCOMPARE(stored(), initial);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point(0.85));
        QTRY_COMPARE(stored(), int(mock.values.last()));
        QTRY_COMPARE(mock.stops, 1);

        auto *day = findItem(window->contentItem(), QStringLiteral("Day temperature"));
        QVERIFY(day);
        const auto previous = mock.values.size();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          day->mapToScene({day->width() / 2, day->height() / 2}).toPoint());
        QTRY_VERIFY(mock.values.size() > previous);
        QCOMPARE(day->property("value").toInt(), 6500);
        QCOMPARE(controller.state().value("useKdeTemps").toBool(), true);
        controller.shutdown();
        QTRY_COMPARE(mock.stops, 2);

        Controller simulation(true, QStringLiteral("test-kwinrc"));
        const auto calls = mock.values.size();
        simulation.previewTemperature(1000);
        simulation.shutdown();
        QCoreApplication::processEvents();
        QCOMPARE(mock.values.size(), calls);
        QCOMPARE(mock.stops, 2);
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir config(QDir::currentPath() + "/test-settings-XXXXXX");
    if (!config.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    QApplication app(argc, argv);
    QQuickStyle::setStyle("org.kde.desktop");
    PreviewTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "preview.moc"
