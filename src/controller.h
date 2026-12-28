// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "nighttime.h"

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QFileSystemWatcher>
#include <QSocketNotifier>
#include <QTimer>
#include <QVariantMap>
#include <memory>

class Controller : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)

public:
    Controller(bool dryRun, QString kwinFile, QDateTime fixedNow = {});
    ~Controller() override;
    QVariantMap state() const;
    bool releaseKde();

    Q_INVOKABLE QVariantMap profileData() const;
    Q_INVOKABLE QVariantMap previewFor() const;
    Q_INVOKABLE void previewTemperature(int value);
    Q_INVOKABLE void finishPreview();
    Q_INVOKABLE void stopPreview();
    Q_INVOKABLE void setActive(bool active);
    Q_INVOKABLE void setSunset(bool enabled);
    Q_INVOKABLE void setScheduleMode(const QString &mode);
    Q_INVOKABLE void setUseKdeTemps(bool use);
    Q_INVOKABLE void setCustomDayTemp(int value);
    Q_INVOKABLE void setCustomNightTemp(int value);
    Q_INVOKABLE bool editPhaseTime(int index, const QString &text);
    Q_INVOKABLE bool editPhaseTemp(int index, int value);
    Q_INVOKABLE bool editEnd(const QString &text);
    Q_INVOKABLE int addPhase();
    Q_INVOKABLE bool removePhase(int index);
    Q_INVOKABLE void resetProfile();
    Q_INVOKABLE void setAutostart(bool enabled);
    Q_INVOKABLE void clearMessage();
    Q_INVOKABLE void openKdeNightLight();
    Q_INVOKABLE void openKdeNightTime();
    Q_INVOKABLE void retryControl();

public slots:
    void refresh();
    void shutdown();

signals:
    void stateChanged();
    void profilesChanged();

private slots:
    void onWake(bool sleeping);

private:
    struct KdeState {
        bool active;
        int night;
        int day;
        QString mode;
    };
    void load();
    void updateNightSource();
    void changed();
    bool commitProfile(const Schedule::Profile &profile);
    bool setError(const QString &message);
    KdeState readKde() const;
    bool apply(int temperature, const KdeState &kde);
    void arm(const QDateTime &next);
    QDateTime now() const;
    Schedule::Profile effectiveProfile(QDate night, QString *warning = nullptr) const;
    std::optional<QDateTime> sunrise(QDate night) const;
    std::optional<Schedule::Plan> plan(QDate night) const;
    int dayTemperature() const;
    int nightTemperature() const;

    bool m_dryRun;
    bool m_active = true;
    bool m_followKde = false;
    bool m_useKdeTemps = true;
    bool m_autostart = false;
    bool m_stopped = false;
    bool m_editingKde = false;
    int m_customDay = 6500;
    int m_customNight = 1000;
    KdeState m_kde = {false, 4500, 6500, {}};
    Schedule::Profile m_profile;
    KSharedConfig::Ptr m_settings;
    KSharedConfig::Ptr m_kwin;
    KConfigWatcher::Ptr m_kwinWatcher;
    KSharedConfig::Ptr m_nightSettings;
    KConfigWatcher::Ptr m_nightWatcher;
    bool m_kdeClockTimes = false;
    QTime m_sunrise;
    QTime m_sunset;
    bool m_useSunset = false;
    NightTime m_nightTime;
    QFileSystemWatcher m_files;
    QTimer m_previewTimeout;
    bool m_previewActive = false;
    QTimer m_fallback;
    int m_timerFd = -1;
    std::unique_ptr<QSocketNotifier> m_alarm;
    QDateTime m_fixedNow;
    QVariantMap m_state;
    QString m_error;
};
