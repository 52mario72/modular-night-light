// SPDX-License-Identifier: GPL-2.0-or-later
#include "schedule.h"
#include <QCoreApplication>
#include <cstdlib>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto check = [](bool condition, const char *description) {
        if (!condition) {
            qFatal("Schedule regression: %s", description);
        }
    };
    const QDate friday(2026, 12, 25);
    check(Schedule::nightOf(Schedule::localTime(friday, 750)) == friday, "after midnight");
    check(Schedule::parseTime(QStringLiteral("00:30")) == 750, "midnight offset");
    check(Schedule::parseTime(QStringLiteral("12:00"), true) == 1440, "noon end");
    check(!Schedule::parseTime(QStringLiteral("23:60")), "invalid clock time");
    const auto daily = Schedule::defaults();
    for (int day = 0; day < 7; ++day) {
        const auto date = friday.addDays(day);
        const auto plan = Schedule::makePlan(daily, date, std::nullopt);
        check(plan && Schedule::currentPhase(*plan, Schedule::localTime(date, 690)) == 4, "same last phase every day");
        check(Schedule::currentPhase(*plan, Schedule::localTime(date, 720)) == -1, "same end every day");
    }
    const auto dawn = Schedule::localTime(friday, 1229);
    const Schedule::Profile single{{{690, 4000}}, 720};
    const auto kde = Schedule::makePlan(single, friday, dawn);
    check(kde && kde->starts.first() == Schedule::localTime(friday, 690), "23:30 stays 23:30");
    check(Schedule::label(0) == "Phase 1" && Schedule::label(4) == "Phase 5", "number all phases");
    check(Schedule::currentPhase(*kde, Schedule::localTime(friday, 370)) == -1, "day at sunset");
    check(Schedule::currentPhase(*kde, dawn.addSecs(-1)) == 0, "last phase until dawn");
    check(Schedule::currentPhase(*kde, dawn) == -1, "day starts at sunrise");
    const auto multiple = Schedule::makePlan(daily, friday, dawn);
    check(multiple && multiple->starts == Schedule::makePlan(daily, friday, std::nullopt)->starts, "sunrise never shifts phase starts");
    check(!Schedule::makePlan(single, friday, Schedule::localTime(friday, 680)), "invalid dawn");
    return EXIT_SUCCESS;
}
