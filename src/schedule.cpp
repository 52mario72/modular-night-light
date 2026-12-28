// SPDX-License-Identifier: GPL-2.0-or-later
#include "schedule.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QTimeZone>
#include <algorithm>

namespace Schedule {
QDate nightOf(const QDateTime &now)
{
    return now.date().addDays(now.time().hour() < 12 ? -1 : 0);
}

Profile defaults()
{
    return {{{510, 5500}, {570, 4500}, {615, 3400}, {645, 2300}, {660, 1000}},
            720};
}

std::optional<int> parseTime(const QString &text, bool end)
{
    static const QRegularExpression pattern(QStringLiteral("^([0-9]{1,2}):([0-9]{2})$"));
    const auto match = pattern.match(text.trimmed());
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const QTime time(match.captured(1).toInt(), match.captured(2).toInt());
    if (!time.isValid()) {
        return std::nullopt;
    }
    const int offset = (time.hour() * 60 + time.minute() + 720) % 1440;
    return end && offset == 0 ? 1440 : offset;
}

QString formatTime(int minute)
{
    return QTime(12, 0).addSecs(minute * 60).toString(QStringLiteral("HH:mm"));
}

bool valid(const Profile &profile)
{
    if (profile.phases.isEmpty() || profile.end > 1440) {
        return false;
    }
    int previous = -1;
    for (const auto &phase : profile.phases) {
        if (phase.minute <= previous || phase.minute >= profile.end
            || phase.temperature < minTemperature || phase.temperature > maxTemperature) {
            return false;
        }
        previous = phase.minute;
    }
    return true;
}

QDateTime localTime(QDate night, int offset)
{
    const int minute = offset + 720;
    return QDateTime(night.addDays(minute / 1440), QTime(0, 0).addSecs((minute % 1440) * 60),
                     QTimeZone::LocalTime, QDateTime::TransitionResolution::PreferBefore);
}

std::optional<Plan> makePlan(const Profile &profile, QDate night, std::optional<QDateTime> sunrise)
{
    const int first = profile.phases.first().minute;
    const Window bounds{localTime(night, first), sunrise.value_or(localTime(night, profile.end))};
    if (!bounds.start.isValid() || !bounds.end.isValid() || bounds.end <= bounds.start
        || localTime(night, profile.phases.last().minute) >= bounds.end) {
        return std::nullopt;
    }
    Plan plan{night, bounds, {}};
    for (const auto &phase : profile.phases) {
        auto at = localTime(night, phase.minute);
        // Keep phases ordered when local clocks skip an hour in spring.
        at = std::clamp(at, plan.starts.isEmpty() ? bounds.start : plan.starts.last(), bounds.end);
        plan.starts.append(at);
    }
    return plan;
}

int currentPhase(const Plan &plan, const QDateTime &now)
{
    if (now < plan.window.start || now >= plan.window.end) {
        return -1;
    }
    return int(std::upper_bound(plan.starts.cbegin(), plan.starts.cend(), now) - plan.starts.cbegin()) - 1;
}

int temperature(const Profile &profile, int index, int day, int night)
{
    if (index < 0) {
        return day;
    }
    return index == profile.phases.size() - 1 ? night : profile.phases.at(index).temperature;
}

QString label(int index)
{
    if (index < 0) {
        return QCoreApplication::translate("Schedule", "Day");
    }
    return QCoreApplication::translate("Schedule", "Phase %1").arg(index + 1);
}

QString color(int temperature)
{
    struct Stop { int kelvin; int red; int green; int blue; };
    static constexpr Stop stops[] = {
        {1000, 255, 45, 0}, {2000, 255, 92, 24}, {3000, 255, 138, 56},
        {4000, 255, 180, 100}, {5000, 255, 214, 148}, {6500, 214, 229, 255},
    };
    temperature = std::clamp(temperature, minTemperature, maxTemperature);
    for (size_t i = 1; i < std::size(stops); ++i) {
        const auto &left = stops[i - 1];
        const auto &right = stops[i];
        if (temperature <= right.kelvin) {
            const auto channel = [&](int a, int b) {
                return a + (b - a) * (temperature - left.kelvin) / (right.kelvin - left.kelvin);
            };
            return QStringLiteral("#%1%2%3")
                .arg(channel(left.red, right.red), 2, 16, QLatin1Char('0'))
                .arg(channel(left.green, right.green), 2, 16, QLatin1Char('0'))
                .arg(channel(left.blue, right.blue), 2, 16, QLatin1Char('0'));
        }
    }
    return QStringLiteral("#d6e5ff");
}
}
