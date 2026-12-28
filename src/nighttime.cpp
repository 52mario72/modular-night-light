// SPDX-License-Identifier: GPL-2.0-or-later
#include "nighttime.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingReply>
#include <QDBusVariant>

namespace {
const auto service = QStringLiteral("org.kde.NightTime");
const auto path = QStringLiteral("/org/kde/NightTime/Manager");
const auto interface = QStringLiteral("org.kde.NightTime.Manager");
}

NightTime::NightTime(QObject *parent)
    : QObject(parent)
    , m_service(service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange)
{
    connect(&m_service, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) {
        m_cookie = 0;
        m_mornings.clear();
        m_evenings.clear();
        if (!owner.isEmpty()) {
            subscribe();
        }
        emit changed();
    });
}

void NightTime::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    auto bus = QDBusConnection::sessionBus();
    if (enabled) {
        bus.connect(service, path, interface, QStringLiteral("Refreshed"),
                    this, SLOT(readSchedule(QVariantMap)));
        subscribe();
    } else {
        bus.disconnect(service, path, interface, QStringLiteral("Refreshed"),
                       this, SLOT(readSchedule(QVariantMap)));
        unsubscribe(m_cookie);
        m_cookie = 0;
        m_mornings.clear();
        m_evenings.clear();
    }
}

void NightTime::subscribe()
{
    if (!m_enabled || m_pending || m_cookie) {
        return;
    }
    auto message = QDBusMessage::createMethodCall(service, path, interface, QStringLiteral("Subscribe"));
    message << QVariantMap{};
    m_pending = true;
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        const QDBusPendingReply<QVariantMap> reply = *call;
        call->deleteLater();
        m_pending = false;
        if (reply.isError()) {
            return;
        }
        const auto data = reply.value();
        const uint cookie = data.value(QStringLiteral("Cookie")).toUInt();
        if (!m_enabled) {
            unsubscribe(cookie);
            return;
        }
        m_cookie = cookie;
        readSchedule(data);
    });
}

void NightTime::unsubscribe(uint cookie)
{
    if (cookie) {
        auto message = QDBusMessage::createMethodCall(service, path, interface, QStringLiteral("Unsubscribe"));
        message << cookie;
        QDBusConnection::sessionBus().asyncCall(message);
    }
}

void NightTime::readSchedule(const QVariantMap &data)
{
    const auto value = data.value(QStringLiteral("Schedule"));
    if (!m_enabled || value.metaType() != QMetaType::fromType<QDBusArgument>()) {
        return;
    }
    const auto schedule = value.value<QDBusArgument>();
    if (schedule.currentSignature() != QStringLiteral("(sv)")) {
        return;
    }
    QString type;
    QDBusVariant payload;
    schedule.beginStructure();
    schedule >> type >> payload;
    schedule.endStructure();
    const auto cycles = payload.variant().value<QDBusArgument>();
    if (type != QStringLiteral("dynamic") || cycles.currentSignature() != QStringLiteral("a(xxxxx)")) {
        return;
    }

    m_mornings.clear();
    m_evenings.clear();
    cycles.beginArray();
    while (!cycles.atEnd()) {
        qint64 noon, morningStart, morningEnd, eveningStart, eveningEnd;
        cycles.beginStructure();
        cycles >> noon >> morningStart >> morningEnd >> eveningStart >> eveningEnd;
        cycles.endStructure();
        const auto date = QDateTime::fromMSecsSinceEpoch(noon).date();
        m_mornings.insert(date, morningEnd);
        m_evenings.insert(date, eveningStart);
    }
    cycles.endArray();
    emit changed();
}

std::optional<QDateTime> NightTime::sunset(QDate date) const
{
    if (!m_evenings.contains(date)) {
        return std::nullopt;
    }
    return QDateTime::fromMSecsSinceEpoch(m_evenings.value(date));
}

std::optional<QDateTime> NightTime::sunrise(QDate date) const
{
    if (!m_mornings.contains(date)) {
        return std::nullopt;
    }
    return QDateTime::fromMSecsSinceEpoch(m_mornings.value(date));
}
