// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "schedule.h"
#include <QDBusServiceWatcher>
#include <QMap>

class NightTime : public QObject
{
    Q_OBJECT
public:
    explicit NightTime(QObject *parent = nullptr);
    void setEnabled(bool enabled);
    std::optional<QDateTime> sunset(QDate date) const;
    std::optional<QDateTime> sunrise(QDate date) const;

signals:
    void changed();

private slots:
    void readSchedule(const QVariantMap &data);

private:
    void subscribe();
    void unsubscribe(uint cookie);
    QDBusServiceWatcher m_service;
    uint m_cookie = 0;
    bool m_pending = false;
    bool m_enabled = false;
    QMap<QDate, qint64> m_mornings;
    QMap<QDate, qint64> m_evenings;
};
