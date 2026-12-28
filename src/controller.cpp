// SPDX-License-Identifier: GPL-2.0-or-later
#include "controller.h"

#include <KConfigGroup>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>
#include <algorithm>
#include <sys/timerfd.h>
#include <unistd.h>

namespace {
const auto nightColor = QStringLiteral("NightColor");
const auto constant = QStringLiteral("Constant");
const auto recovery = QStringLiteral("Recovery");
const auto appId = QStringLiteral("io.github.luzroja.LuzRoja");
const auto es = QLocale(QLocale::Spanish, QLocale::Spain);

// Retain the original group name so existing weekday schedules work without rewriting user files.
const auto scheduleGroup = QStringLiteral("weekday");

int kelvin(int value)
{
    return std::clamp(value, Schedule::minTemperature, Schedule::maxTemperature);
}

QString clockText(const QDateTime &at)
{
    return at.toString(QStringLiteral("HH:mm"));
}

QString autostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
        + QStringLiteral("/autostart/") + appId + QStringLiteral(".desktop");
}
}

Controller::Controller(bool dryRun, QString kwinFile, QDateTime fixedNow)
    : m_dryRun(dryRun)
    , m_settings(KSharedConfig::openConfig(QStringLiteral("luzrojarc"), KConfig::SimpleConfig))
    , m_kwin(KSharedConfig::openConfig(kwinFile, KConfig::NoGlobals))
    , m_kwinWatcher(KConfigWatcher::create(m_kwin))
    , m_nightSettings(KSharedConfig::openConfig(QStringLiteral("knighttimerc"), KConfig::NoGlobals))
    , m_fixedNow(fixedNow)
{
    load();
    m_previewTimeout.setSingleShot(true);
    connect(&m_previewTimeout, &QTimer::timeout, this, &Controller::stopPreview);
    connect(m_kwinWatcher.get(), &KConfigWatcher::configChanged, this,
            [this](const KConfigGroup &group) {
        if (group.name() == nightColor) {
            const auto before = m_state.value(QStringLiteral("kdeNightTemp"));
            const auto dayBefore = m_state.value(QStringLiteral("kdeDayTemp"));
            refresh();
            if (before != m_state.value(QStringLiteral("kdeNightTemp"))
                || dayBefore != m_state.value(QStringLiteral("kdeDayTemp"))) {
                emit profilesChanged();
            }
        }
    });
    connect(&m_nightTime, &NightTime::changed, this, [this] {
        refresh();
        emit profilesChanged();
    });
    const auto watchZone = [this] {
        if (m_files.files().isEmpty() && QFile::exists(QStringLiteral("/etc/localtime"))) {
            m_files.addPath(QStringLiteral("/etc/localtime"));
        }
    };
    watchZone();
    connect(&m_files, &QFileSystemWatcher::fileChanged, this, [this, watchZone] {
        watchZone();
        refresh();
        emit profilesChanged();
    });
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.login1"),
        QStringLiteral("/org/freedesktop/login1"), QStringLiteral("org.freedesktop.login1.Manager"),
        QStringLiteral("PrepareForSleep"), this, SLOT(onWake(bool)));

    m_fallback.setSingleShot(true);
    connect(&m_fallback, &QTimer::timeout, this, &Controller::refresh);
    m_timerFd = timerfd_create(CLOCK_REALTIME, TFD_CLOEXEC | TFD_NONBLOCK);
    if (m_timerFd >= 0) {
        m_alarm = std::make_unique<QSocketNotifier>(m_timerFd, QSocketNotifier::Read);
        connect(m_alarm.get(), &QSocketNotifier::activated, this, [this] {
            uint64_t expirations;
            // ECANCELED means the system clock was moved; recalculate immediately.
            (void)::read(m_timerFd, &expirations, sizeof(expirations));
            refresh();
        });
    }
    updateNightSource();
}

Controller::~Controller()
{
    m_alarm.reset();
    if (m_timerFd >= 0) {
        ::close(m_timerFd);
    }
}

void Controller::load()
{
    const KConfigGroup settings(m_settings, QStringLiteral("General"));
    m_active = settings.readEntry("Active", true);
    m_followKde = settings.readEntry("FollowKde", false);
    m_useKdeTemps = settings.readEntry("UseKdeTemperatures", true);
    m_customDay = kelvin(settings.readEntry("DayTemperature", 6500));
    m_customNight = kelvin(settings.readEntry("NightTemperature", 1000));
    m_autostart = QFile::exists(autostartFile());
    const KConfigGroup group(m_settings, scheduleGroup);
    Schedule::Profile profile{{}, group.readEntry("End", 0)};
    const auto entries = group.readEntry("Phases", QList<int>{});
    for (qsizetype i = 0; i + 1 < entries.size(); i += 2) {
        profile.phases.append({entries[i], entries[i + 1]});
    }
    m_profile = entries.size() % 2 == 0 && Schedule::valid(profile)
        ? profile : Schedule::defaults();
    const auto position = group.readEntry("SunsetPosition", QString{});
    m_useSunset = position == "first"
        || (position == "last" && m_profile.phases.size() == 1);
}

void Controller::updateNightSource()
{
    if (!m_followKde && !m_useSunset) {
        m_nightWatcher.reset();
        m_nightTime.setEnabled(false);
        return;
    }
    if (!m_nightWatcher) {
        m_nightWatcher = KConfigWatcher::create(m_nightSettings);
        connect(m_nightWatcher.get(), &KConfigWatcher::configChanged, this, [this] {
            updateNightSource();
            refresh();
            emit profilesChanged();
        });
    }
    m_nightSettings->reparseConfiguration();
    const KConfigGroup general(m_nightSettings, QStringLiteral("General"));
    m_kdeClockTimes = general.readEntry("Source", QStringLiteral("Location")) == QStringLiteral("Times");
    const KConfigGroup times(m_nightSettings, QStringLiteral("Times"));
    m_sunset = times.readEntry("SunsetStart", QTime(18, 0));
    m_sunrise = times.readEntry("SunriseStart", QTime(6, 0));
    m_nightTime.setEnabled(!m_kdeClockTimes);
}

Controller::KdeState Controller::readKde() const
{
    const KConfigGroup group(m_kwin, nightColor);
    return {group.readEntry("Active", false), group.readEntry("NightTemperature", 4500),
            group.readEntry("DayTemperature", 6500), group.readEntry("Mode", QStringLiteral("DarkLight"))};
}

bool Controller::apply(int temperature, const KdeState &kde)
{
    KConfigGroup group(m_kwin, nightColor);
    KConfigGroup saved(m_settings, recovery);
    if (group.isEntryImmutable("Mode") || group.isEntryImmutable("NightTemperature")) {
        return setError(QStringLiteral("KDE tiene bloqueados los ajustes de Luz nocturna."));
    }
    if (!saved.exists()) {
        saved.writeEntry("Mode", kde.mode);
        saved.writeEntry("Night", kde.night);
        saved.writeEntry("HadMode", group.hasKey("Mode"));
        saved.writeEntry("HadNight", group.hasKey("NightTemperature"));
    }
    // Persist recovery before touching KWin. Previous covers interruption between the two syncs.
    saved.writeEntry("Previous", kde.night);
    saved.writeEntry("Applied", temperature);
    if (!m_settings->syncNow()) {
        m_settings->reparseConfiguration();
        return setError(QStringLiteral("No se pudo guardar la copia de recuperación de KDE."));
    }

    group.writeEntry("Mode", constant, KConfig::Notify);
    group.writeEntry("NightTemperature", temperature, KConfig::Notify);
    if (!m_kwin->syncNow()) {
        m_kwin->reparseConfiguration();
        return setError(QStringLiteral("No se pudo aplicar la temperatura en KWin."));
    }
    saved.deleteEntry("Previous");
    if (!m_settings->syncNow()) {
        return setError(QStringLiteral("No se pudo confirmar la temperatura aplicada."));
    }
    return true;
}

bool Controller::releaseKde()
{
    KConfigGroup saved(m_settings, recovery);
    if (m_dryRun || !saved.exists()) {
        return true;
    }
    m_kwin->reparseConfiguration();
    KConfigGroup group(m_kwin, nightColor);
    const auto current = readKde();
    const int original = saved.readEntry("Night", 4500);
    const int applied = saved.readEntry("Applied", original);
    const bool ownTemperature = current.night == applied || current.night == saved.readEntry("Previous", applied);

    // Restore only entries that still contain our values. Preserve recent KDE edits.
    if (current.mode == constant) {
        if (saved.readEntry("HadMode", true)) {
            group.writeEntry("Mode", saved.readEntry("Mode", QStringLiteral("DarkLight")), KConfig::Notify);
        } else {
            group.revertToDefault("Mode", KConfig::Notify);
        }
    }
    if (ownTemperature) {
        if (saved.readEntry("HadNight", true)) {
            group.writeEntry("NightTemperature", original, KConfig::Notify);
        } else {
            group.revertToDefault("NightTemperature", KConfig::Notify);
        }
    }
    if (!m_kwin->syncNow()) {
        m_kwin->reparseConfiguration();
        return setError(QStringLiteral("No se pudo devolver el control a KDE."));
    }
    saved.deleteGroup();
    if (!m_settings->syncNow()) {
        m_settings->reparseConfiguration();
        return setError(QStringLiteral("No se pudo cerrar el registro de recuperación de KDE."));
    }
    return true;
}

int Controller::dayTemperature() const
{
    return m_useKdeTemps ? kelvin(m_kde.day) : m_customDay;
}

int Controller::nightTemperature() const
{
    const KConfigGroup saved(m_settings, recovery);
    return m_useKdeTemps ? kelvin(saved.readEntry("Night", m_kde.night)) : m_customNight;
}

QDateTime Controller::now() const
{
    return m_fixedNow.isValid() ? m_fixedNow : QDateTime::currentDateTime();
}

std::optional<QDateTime> Controller::sunrise(QDate night) const
{
    if (!m_followKde) {
        return std::nullopt;
    }
    const auto morning = night.addDays(1);
    if (m_kdeClockTimes) {
        return QDateTime(morning, m_sunrise, QTimeZone::LocalTime, QDateTime::TransitionResolution::PreferBefore);
    }
    return m_nightTime.sunrise(morning);
}

Schedule::Profile Controller::effectiveProfile(QDate night, QString *warning) const
{
    auto profile = m_profile;
    if (!m_useSunset) {
        return profile;
    }
    const auto sunset = m_kdeClockTimes ? std::optional(QDateTime(night, m_sunset, QTimeZone::LocalTime))
                                        : m_nightTime.sunset(night);
    if (!sunset || !sunset->isValid()) {
        if (warning) {
            *warning = QStringLiteral("Sin previsión de puesta de sol. Se usa la hora propia.");
        }
        return profile;
    }
    const int minute = sunset->time().hour() * 60 + sunset->time().minute() - 720;
    const auto end = sunrise(night).value_or(Schedule::localTime(night, profile.end));
    if (minute < 0 || *sunset >= end || (profile.phases.size() > 1 && minute >= profile.phases[1].minute)) {
        if (warning) {
            *warning = QStringLiteral("La puesta de sol (%1) queda fuera del intervalo de la fase 1. "
                "Se mantiene su hora propia (%2).")
                .arg(clockText(*sunset), Schedule::formatTime(profile.phases.first().minute));
        }
        return profile;
    }
    profile.phases.first().minute = minute;
    return profile;
}

std::optional<Schedule::Plan> Controller::plan(QDate night) const
{
    const auto dawn = sunrise(night);
    if (m_followKde && !dawn) {
        return std::nullopt;
    }
    return Schedule::makePlan(effectiveProfile(night), night, dawn);
}

void Controller::arm(const QDateTime &next)
{
    if (m_fixedNow.isValid()) {
        return;
    }
    if (m_timerFd >= 0) {
        const auto epoch = next.toMSecsSinceEpoch();
        itimerspec times{};
        times.it_value = {epoch / 1000, (epoch % 1000) * 1000000};
        if (timerfd_settime(m_timerFd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &times, nullptr) == 0) {
            return;
        }
    }
    m_fallback.start(int(std::clamp<qint64>(now().msecsTo(next), 1, 86400000)));
}

void Controller::onWake(bool sleeping)
{
    if (!sleeping) {
        refresh();
    }
}

void Controller::refresh()
{
    if (m_stopped) {
        return;
    }
    m_kwin->reparseConfiguration();
    m_kde = readKde();
    KConfigGroup saved(m_settings, recovery);
    if (!m_dryRun && saved.exists()) {
        const int expected = saved.readEntry("Applied", m_kde.night);
        const bool changedOutside = m_kde.active && m_kde.mode != constant;
        // Only a value different from the one we wrote can be an external edit.
        // Persist it before reapplying an intermediate phase or restoring KDE.
        if (m_kde.night != expected && m_kde.night != saved.readEntry("Previous", expected)) {
            saved.writeEntry("Night", m_kde.night);
            saved.writeEntry("HadNight", KConfigGroup(m_kwin, nightColor).hasKey("NightTemperature"));
            if (!m_settings->syncNow()) {
                m_settings->reparseConfiguration();
                setError(QStringLiteral("No se pudo guardar la nueva temperatura de KDE."));
                return;
            }
        }
        if (!m_active || !m_kde.active || changedOutside) {
            if (changedOutside) {
                m_active = false;
                KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("Active", false);
            }
            if (releaseKde() && changedOutside) {
                m_error = QStringLiteral("KDE cambió sus ajustes de Luz nocturna. LuzRoja se ha pausado.");
            }
            m_kde = readKde();
        }
    }

    const auto at = now();
    const QDate night = Schedule::nightOf(at);
    const auto &profile = m_profile;
    const auto tonight = plan(night);
    const int index = tonight ? Schedule::currentPhase(*tonight, at) : -1;
    const int target = Schedule::temperature(profile, index, dayTemperature(), nightTemperature());
    QDateTime next;
    QString nextLabel;
    int nextTemp = dayTemperature();
    if (index >= 0) {
        auto after = std::upper_bound(tonight->starts.cbegin(), tonight->starts.cend(), at);
        if (after != tonight->starts.cend() && *after < tonight->window.end) {
            const int nextIndex = int(after - tonight->starts.cbegin());
            next = *after;
            nextLabel = Schedule::label(nextIndex);
            nextTemp = Schedule::temperature(profile, nextIndex, dayTemperature(), nightTemperature());
        } else {
            next = tonight->window.end;
            nextLabel = QStringLiteral("Día");
        }
    } else {
        for (int days = 0; days <= 7 && !next.isValid(); ++days) {
            const auto future = plan(night.addDays(days));
            if (future && future->window.start > at) {
                next = future->window.start;
                const int nextIndex = Schedule::currentPhase(*future, next);
                nextLabel = Schedule::label(nextIndex);
                nextTemp = Schedule::temperature(profile, nextIndex, dayTemperature(), nightTemperature());
            }
        }
    }

    QString control = QStringLiteral("KDE tiene el control");
    if (m_dryRun) {
        control = QStringLiteral("Simulación · KDE no se modifica");
    } else if (m_editingKde) {
        control = QStringLiteral("KDE controla la pantalla mientras editas Luz nocturna");
    } else if (m_active && !m_kde.active) {
        control = QStringLiteral("Luz nocturna está desactivada en KDE");
    } else if (m_active && m_followKde && !tonight) {
        releaseKde();
        control = QStringLiteral("Esperando el horario de KDE");
    } else if (m_active) {
        if ((saved.exists() && saved.readEntry("Applied", -1) == target && m_kde.mode == constant && m_kde.night == target) || apply(target, m_kde)) {
            control = QStringLiteral("LuzRoja controla la temperatura");
        } else {
            control = QStringLiteral("Error al aplicar el cambio");
        }
    }

    const auto dateText = !next.isValid() ? QStringLiteral("Sin próximo cambio")
        : (next.date() == at.date() ? QStringLiteral("Hoy") : es.toString(next.date(), QStringLiteral("dddd")))
            + QStringLiteral(" · ") + clockText(next);
    m_state = {
        {"active", m_active}, {"dryRun", m_dryRun}, {"scheduleMode", m_followKde ? "kde" : "own"},
        {"scheduleModeLabel", m_followKde ? "Amanecer de KDE" : "Horario propio"}, {"useKdeTemps", m_useKdeTemps},
        {"customDayTemp", m_customDay}, {"customNightTemp", m_customNight},
        {"kdeDayTemp", kelvin(m_kde.day)}, {"kdeNightTemp", kelvin(saved.readEntry("Night", m_kde.night))},
        {"dayColor", Schedule::color(dayTemperature())}, {"temperature", target}, {"tempColor", Schedule::color(target)},
        {"label", Schedule::label(index)}, {"nightDay", night.toString(Qt::ISODate)},
        {"nightDayName", es.toString(night, QStringLiteral("dddd"))}, {"inWindow", index >= 0},
        {"phaseIndex", index}, {"nextChangeLabel", dateText}, {"nextChangeIn", QString{}},
        {"nextLabel", nextLabel}, {"nextTemperature", nextTemp}, {"nextTempColor", Schedule::color(nextTemp)},
        {"control", m_active && control.startsWith(QStringLiteral("LuzRoja")) ? "controlled" : "idle"},
        {"controlLabel", control}, {"message", m_error}, {"messageKind", "warning"},
        {"autostart", m_autostart}, {"version", QCoreApplication::applicationVersion()},
        {"editingKde", m_editingKde}, {"ownsKde", saved.exists() && !m_dryRun},
        {"kdeLiveAvailable", true}, {"kdeLiveEnabled", m_kde.active},
        {"kdeLiveTarget", kelvin(readKde().night)}, {"kdeLiveColor", Schedule::color(readKde().night)},
        {"kdeLiveModeLabel", readKde().mode == constant ? "Constante" : "Según el ciclo día/noche"},
    };
    // Noon advances the profile/preview anchor even when the next phase is later.
    const auto noon = Schedule::localTime(night.addDays(1), 0);
    arm(next.isValid() ? std::min(next, noon) : noon);
    emit stateChanged();
}

QVariantMap Controller::state() const
{
    return m_state;
}

QVariantMap Controller::profileData() const
{
    const auto &profile = m_profile;
    QVariantList phases;
    const int count = int(profile.phases.size());
    for (int i = 0; i < count; ++i) {
        const bool last = i == count - 1;
        const int temp = Schedule::temperature(profile, i, dayTemperature(), nightTemperature());
        phases.append(QVariantMap{
            {"clockTime", Schedule::formatTime(profile.phases[i].minute)}, {"shortLabel", Schedule::label(i)},
            {"temp", temp}, {"color", Schedule::color(temp)},
            {"tempLocked", last && m_useKdeTemps}, {"removable", count > 1},
        });
    }
    return {{"phases", phases}, {"end", Schedule::formatTime(profile.end)},
            {"useSunset", m_useSunset}};
}

QVariantMap Controller::previewFor() const
{
    auto date = Schedule::nightOf(now());
    for (int i = 0; i < 8; ++i, date = date.addDays(1)) {
        const auto preview = plan(date);
        if (!preview) {
            if (const auto dawn = sunrise(date)) {
                return {{"ok", false}, {"end", clockText(*dawn)},
                    {"error", QStringLiteral("La última fase debe empezar antes del amanecer (%1). Ajusta su hora o elige una hora de día propia.").arg(clockText(*dawn))}};
            }
            continue;
        }
        QString warning;
        const auto profile = effectiveProfile(date, &warning);
        const auto &window = preview->window;
        QVariantList segments;
        const auto duration = window.start.msecsTo(window.end);
        for (int j = 0; j < preview->starts.size(); ++j) {
            const auto start = preview->starts[j];
            const auto end = j + 1 < preview->starts.size() ? preview->starts[j + 1] : window.end;
            const auto temp = Schedule::temperature(profile, j, dayTemperature(), nightTemperature());
            segments.append(QVariantMap{{"time", clockText(start)}, {"end", clockText(end)}, {"temp", temp}, {"color", Schedule::color(temp)},
                {"startMinute", start.time().msecsSinceStartOfDay() / 60000.0},
                {"endMinute", end.time().msecsSinceStartOfDay() / 60000.0},
                {"share", double(start.msecsTo(end)) / double(duration)}});
        }
        return {{"ok", true}, {"date", date.toString(Qt::ISODate)},
            {"sunsetWarning", warning},
            {"title", es.toString(date, QStringLiteral("dddd d 'de' MMMM"))},
            {"end", clockText(window.end)},
            {"nextStart", Schedule::formatTime(effectiveProfile(date.addDays(1)).phases.first().minute)},
            {"period", clockText(window.start) + QStringLiteral(" → ") + clockText(window.end)},
            {"crossesMidnight", window.start.date() != window.end.date()}, {"segments", segments},
            {"modeLabel", m_followKde ? "Amanecer de KDE" : "Horario propio"}};
    }
    return {{"ok", false}, {"error", QStringLiteral("Esperando la previsión de KDE.")}};
}

void Controller::changed()
{
    if (!m_dryRun && !m_settings->syncNow()) {
        m_error = QStringLiteral("No se pudieron guardar los ajustes de LuzRoja.");
    }
    refresh();
    emit profilesChanged();
}

bool Controller::setError(const QString &message)
{
    m_error = message;
    m_state.insert(QStringLiteral("message"), message);
    emit stateChanged();
    return false;
}

bool Controller::commitProfile(const Schedule::Profile &profile)
{
    if (!Schedule::valid(profile)) {
        return setError(QStringLiteral("Las fases deben tener horas distintas y quedar antes del final."));
    }
    m_profile = profile;
    if (!m_dryRun) {
        KConfigGroup group(m_settings, scheduleGroup);
        QList<int> entries;
        for (const auto &phase : profile.phases) {
            entries << phase.minute << phase.temperature;
        }
        group.writeEntry("Phases", entries);
        group.writeEntry("End", profile.end);
    }
    m_error.clear();
    changed();
    return true;
}

void Controller::previewTemperature(int value)
{
    if (m_dryRun || m_stopped) {
        return;
    }
    m_previewTimeout.stop();
    m_previewActive = true;
    auto request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
        QStringLiteral("/org/kde/KWin/NightLight"), QStringLiteral("org.kde.KWin.NightLight"),
        QStringLiteral("preview"));
    request << uint(kelvin(value));
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 1500), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        const QDBusPendingReply<> reply = *call;
        call->deleteLater();
        if (reply.isError() && m_previewActive) {
            stopPreview();
            setError(QStringLiteral("KWin no pudo mostrar la vista previa de la temperatura."));
        }
    });
}

void Controller::finishPreview()
{
    if (m_previewActive) {
        m_previewTimeout.start(1500);
    }
}

void Controller::stopPreview()
{
    m_previewTimeout.stop();
    if (!m_previewActive) {
        return;
    }
    m_previewActive = false;
    const auto request = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
        QStringLiteral("/org/kde/KWin/NightLight"), QStringLiteral("org.kde.KWin.NightLight"),
        QStringLiteral("stopPreview"));
    QDBusConnection::sessionBus().send(request);
}

void Controller::setActive(bool active)
{
    stopPreview();
    m_active = active;
    m_error.clear();
    if (!m_dryRun) {
        KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("Active", active);
    }
    changed();
}

void Controller::setSunset(bool enabled)
{
    m_useSunset = enabled;
    if (!m_dryRun) {
        KConfigGroup(m_settings, scheduleGroup).writeEntry("SunsetPosition", enabled ? QStringLiteral("first") : QString{});
    }
    updateNightSource();
    changed();
}

void Controller::setScheduleMode(const QString &mode)
{
    m_followKde = mode == QStringLiteral("kde");
    if (!m_dryRun) {
        KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("FollowKde", m_followKde);
    }
    updateNightSource();
    changed();
}

void Controller::setUseKdeTemps(bool use)
{
    m_useKdeTemps = use;
    if (!m_dryRun) {
        KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("UseKdeTemperatures", use);
    }
    changed();
}

void Controller::setCustomDayTemp(int value)
{
    m_customDay = kelvin(value);
    if (!m_dryRun) {
        KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("DayTemperature", m_customDay);
    }
    changed();
}

void Controller::setCustomNightTemp(int value)
{
    m_customNight = kelvin(value);
    if (!m_dryRun) {
        KConfigGroup(m_settings, QStringLiteral("General")).writeEntry("NightTemperature", m_customNight);
    }
    changed();
}

bool Controller::editPhaseTime(int index, const QString &text)
{
    auto profile = m_profile;
    const auto time = Schedule::parseTime(text);
    if (index < 0 || index >= profile.phases.size() || !time) {
        return setError(QStringLiteral("Introduce la hora en formato HH:MM."));
    }
    profile.phases[index].minute = *time;
    std::ranges::sort(profile.phases, {}, &Schedule::Phase::minute);
    if (m_followKde) {
        const auto end = Schedule::parseTime(previewFor().value("end").toString(), true);
        if (end && profile.phases.last().minute >= *end) {
            return setError(QStringLiteral("La fase debe empezar antes del amanecer (%1).").arg(Schedule::formatTime(*end)));
        }
        if (profile.phases.last().minute >= profile.end) {
            profile.end = end.value_or(std::min(1440, profile.phases.last().minute + 60));
        }
    }
    return commitProfile(profile);
}

bool Controller::editPhaseTemp(int index, int value)
{
    auto profile = m_profile;
    if (index < 0 || index >= profile.phases.size()) {
        return false;
    }
    if (index == profile.phases.size() - 1) {
        if (m_useKdeTemps) {
            return false;
        }
        setCustomNightTemp(value);
        return true;
    }
    profile.phases[index].temperature = kelvin(value);
    return commitProfile(profile);
}

bool Controller::editEnd(const QString &text)
{
    auto profile = m_profile;
    const auto end = Schedule::parseTime(text, true);
    if (!end) {
        return setError(QStringLiteral("Introduce el final en formato HH:MM."));
    }
    profile.end = *end;
    return commitProfile(profile);
}

int Controller::addPhase()
{
    auto profile = m_profile;
    const int limit = m_followKde
        ? Schedule::parseTime(previewFor().value("end").toString(), true).value_or(profile.end)
        : profile.end;
    int gap = 1;
    int index = -1;
    for (int i = 0; i < profile.phases.size(); ++i) {
        const int end = i + 1 < profile.phases.size() ? profile.phases[i + 1].minute : limit;
        if (end - profile.phases[i].minute > gap) {
            gap = end - profile.phases[i].minute;
            index = i;
        }
    }
    if (index < 0) {
        setError(QStringLiteral("No queda espacio para otra fase."));
        return -1;
    }
    const int count = int(profile.phases.size());
    const int left = Schedule::temperature(profile, index, dayTemperature(), nightTemperature());
    const int right = Schedule::temperature(profile, std::min(index + 1, count - 1),
                                             dayTemperature(), nightTemperature());
    if (index == count - 1) {
        profile.phases[index].temperature = left;
    }
    profile.phases.insert(index + 1, {profile.phases[index].minute + gap / 2, (left + right) / 2});
    if (profile.phases.last().minute >= profile.end) {
        profile.end = limit;
    }
    return commitProfile(profile) ? index + 1 : -1;
}

bool Controller::removePhase(int index)
{
    auto profile = m_profile;
    if (index < 0 || index >= profile.phases.size() || profile.phases.size() == 1) {
        return false;
    }
    profile.phases.removeAt(index);
    return commitProfile(profile);
}

void Controller::resetProfile()
{
    if (m_useSunset) {
        setSunset(false);
    }
    commitProfile(Schedule::defaults());
}

void Controller::setAutostart(bool enabled)
{
    if (!m_dryRun) {
        const auto path = autostartFile();
        if (enabled) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QString executable = QCoreApplication::applicationFilePath();
            executable.replace(QLatin1Char('%'), QStringLiteral("%%"));
            for (const QChar ch : QStringLiteral("\\\"`$")) {
                executable.replace(ch, QStringLiteral("\\") + ch);
            }
            executable.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
            const auto entry = QStringLiteral("[Desktop Entry]\nType=Application\nName=LuzRoja\n"
                "Exec=\"%1\" --tray\nIcon=redshift-status-on\nOnlyShowIn=KDE;\n").arg(executable).toUtf8();
            QSaveFile file(path);
            if (!file.open(QIODevice::WriteOnly) || file.write(entry) != entry.size() || !file.commit()) {
                setError(QStringLiteral("No se pudo activar el inicio automático."));
                emit stateChanged();
                return;
            }
        } else if (QFile::exists(path) && !QFile::remove(path)) {
            setError(QStringLiteral("No se pudo desactivar el inicio automático."));
            return;
        }
    }
    m_autostart = enabled;
    changed();
}

void Controller::clearMessage()
{
    m_error.clear();
    m_state.insert(QStringLiteral("message"), m_error);
    emit stateChanged();
}

void Controller::openKdeNightLight()
{
    if (m_editingKde) {
        return;
    }
    stopPreview();
    // KDE must edit the user's reference, not the current phase's temporary value.
    if (!releaseKde()) {
        return;
    }
    m_editingKde = true;
    refresh();
    emit profilesChanged();
    auto *panel = new QProcess;
    connect(panel, &QProcess::finished, panel, &QObject::deleteLater);
    const auto resume = [this] {
        m_editingKde = false;
        refresh();
        emit profilesChanged();
    };
    connect(panel, &QProcess::finished, this, resume);
    connect(panel, &QProcess::errorOccurred, this, [this, panel, resume](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            panel->deleteLater();
            resume();
            setError(QStringLiteral("No se pudo abrir Luz nocturna de KDE."));
        }
    });
    panel->start(QStringLiteral("kcmshell6"), {QStringLiteral("kcm_nightlight")});
}

void Controller::openKdeNightTime()
{
    QProcess::startDetached(QStringLiteral("kcmshell6"), {QStringLiteral("kcm_nighttime")});
}

void Controller::retryControl()
{
    m_error.clear();
    refresh();
}

void Controller::shutdown()
{
    stopPreview();
    m_stopped = true;
    m_nightTime.setEnabled(false);
    if (!releaseKde()) {
        qWarning() << m_error;
    }
}
