// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <optional>

namespace Schedule {
constexpr int minTemperature = 1000;
constexpr int maxTemperature = 6500;

struct Phase {
    int minute; // Minutes after local noon.
    int temperature;
};

struct Profile {
    QList<Phase> phases;
    int end;
};

struct Window {
    QDateTime start;
    QDateTime end;
};

struct Plan {
    QDate date;
    Window window;
    QList<QDateTime> starts;
};

QDate nightOf(const QDateTime &now);
Profile defaults();
std::optional<int> parseTime(const QString &text, bool end = false);
QString formatTime(int minute);
bool valid(const Profile &profile);
QDateTime localTime(QDate night, int offset);
std::optional<Plan> makePlan(const Profile &profile, QDate night, std::optional<QDateTime> sunrise);
int currentPhase(const Plan &plan, const QDateTime &now);
int temperature(const Profile &profile, int index, int day, int night);
QString label(int index);
QString color(int temperature);
}
