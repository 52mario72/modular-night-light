# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.24)
project(LuzRoja VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui DBus Network Qml Quick QuickControls2 Widgets)
find_package(KF6Config 6.33 REQUIRED)
find_package(KF6StatusNotifierItem REQUIRED)

add_library(luzroja-schedule STATIC src/schedule.cpp)
target_include_directories(luzroja-schedule PUBLIC src)
target_link_libraries(luzroja-schedule PUBLIC Qt6::Core)

add_executable(luzroja-native src/main.cpp src/controller.cpp src/nighttime.cpp)
set_target_properties(luzroja-native PROPERTIES OUTPUT_NAME luzroja)
target_link_libraries(luzroja-native PRIVATE luzroja-schedule
    Qt6::Gui Qt6::DBus Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets
    KF6::ConfigCore KF6::StatusNotifierItem)
qt_add_resources(luzroja-native interface PREFIX "/" FILES
    qml/Main.qml qml/components/TempRow.qml
    qml/components/HourField.qml qml/components/PhaseTimeline.qml)

install(TARGETS luzroja-native RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/io.github.luzroja.LuzRoja.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/kcm_modularnightlight.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/systemsettings/externalmodules)
install(FILES packaging/io.github.luzroja.LuzRoja.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_executable(schedule-test tests/schedule.cpp)
    target_link_libraries(schedule-test PRIVATE luzroja-schedule)
    add_test(NAME schedule COMMAND schedule-test)

    find_package(Qt6 REQUIRED COMPONENTS Test)
    find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
    add_executable(preview-test tests/preview.cpp src/controller.cpp src/nighttime.cpp)
    target_compile_definitions(preview-test PRIVATE SOURCE_QML="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml")
    target_link_libraries(preview-test PRIVATE luzroja-schedule Qt6::Test Qt6::DBus
        Qt6::Quick Qt6::QuickControls2 Qt6::Widgets KF6::ConfigCore)
    add_test(NAME preview COMMAND ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/tests/session.conf -- $<TARGET_FILE:preview-test>)
    set_tests_properties(preview PROPERTIES TIMEOUT 20 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
