// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "components"

ApplicationWindow {
    id: root
    title: "LuzRoja"
    color: Kirigami.Theme.backgroundColor
    width: 820
    height: 790
    minimumWidth: 680
    minimumHeight: 450
    readonly property var s: backend.state
    property var preview: ({ok: false, segments: []})
    property bool useSunset: false
    property string endTime: ""
    readonly property bool kdeHours: s.scheduleMode === "kde"
    readonly property int labelWidth: 154
    readonly property int margin: Kirigami.Units.largeSpacing * 2

    ListModel { id: phases }
    function reload() {
        const data = backend.profileData()
        for (let i = 0; i < data.phases.length; ++i) {
            if (i < phases.count)
                phases.set(i, data.phases[i])
            else
                phases.append(data.phases[i])
        }
        if (phases.count > data.phases.length)
            phases.remove(data.phases.length, phases.count - data.phases.length)
        useSunset = data.useSunset
        endTime = data.end
        preview = backend.previewFor()
    }
    Component.onCompleted: reload()
    onActiveChanged: if (!active) backend.stopPreview()
    Connections {
        target: backend
        function onProfilesChanged() { root.reload() }
        function onStateChanged() {
            if (root.preview.ok && root.preview.date < root.s.nightDay)
                root.reload()
        }
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: root.margin
            anchors.rightMargin: root.margin
            Kirigami.Heading {
                level: 2
                text: qsTr("Night Light phases")
                Layout.fillWidth: true
            }
            Switch {
                text: root.s.active ? qsTr("Schedule active") : qsTr("Paused")
                checked: root.s.active
                onClicked: backend.setActive(checked)
            }
        }
        implicitHeight: 52
    }

    component Caption: Label {
        Layout.preferredWidth: root.labelWidth
        Layout.maximumWidth: root.labelWidth
        horizontalAlignment: Text.AlignRight
        wrapMode: Text.WordWrap
    }
    component Scale: RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Cold (unfiltered)"); opacity: 0.75 }
        Item { Layout.fillWidth: true }
        Label { text: qsTr("Warm"); opacity: 0.75 }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: Math.min(scroll.availableWidth - root.margin * 2, 720)
            x: (scroll.availableWidth - width) / 2
            spacing: Kirigami.Units.largeSpacing
            Item { Layout.preferredHeight: 4 }
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: root.s.message !== ""
                text: root.s.message
                type: Kirigami.MessageType.Warning
                showCloseButton: true
                onVisibleChanged: if (!visible && root.s.message) backend.clearMessage()
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: root.s.dryRun ? qsTr("Simulation: changes are not saved or applied to the screen.")
                    : root.s.control === "controlled" ? root.s.label + " · " + root.s.temperature + " K    —    " + root.s.nextChangeLabel + " · " + root.s.nextTemperature + " K"
                    : qsTr("%1. Move a slider to preview the temperature.").arg(root.s.controlLabel)
                wrapMode: Text.WordWrap
            }
            // The same night wraps at midnight, like Plasma's 24-hour chart.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.preview.ok
                spacing: 4
                PhaseTimeline {
                    id: chart
                    Layout.fillWidth: true
                    segments: root.preview.segments || []
                    dayColor: root.s.dayColor
                    automaticEnd: root.kdeHours
                    sunsetIndex: root.useSunset ? 0 : -1
                    onEdited: (boundary, time) => {
                        if (boundary === count)
                            backend.editEnd(time)
                        else
                            backend.editPhaseTime(boundary, time)
                    }
                }
                Item {
                    Layout.fillWidth: true
                    implicitHeight: 20
                    Repeater {
                        model: 25
                        Label {
                            required property int index
                            text: index % 24
                            x: index * chart.width / 24 - width / 2
                            font: Kirigami.Theme.smallFont
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: (root.preview.title || "") + "   ·   " + (chart.count ? chart.clock(0) + " → " + chart.clock(chart.count) : "")
                }
            }
            Label {
                visible: !root.preview.ok
                Layout.fillWidth: true
                text: root.preview.error || qsTr("Calculating schedule…")
                horizontalAlignment: Text.AlignHCenter
            }

            Kirigami.Separator { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Day temperature:") }
                TempRow {
                    description: qsTr("Day temperature")
                    temperature: root.s.useKdeTemps ? root.s.kdeDayTemp : root.s.customDayTemp
                    previewOnly: root.s.useKdeTemps
                    onEdited: value => backend.setCustomDayTemp(value)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Night temperature:") }
                TempRow {
                    description: qsTr("Night temperature")
                    temperature: root.s.useKdeTemps ? root.s.kdeNightTemp : root.s.customNightTemp
                    previewOnly: root.s.useKdeTemps
                    onEdited: value => backend.setCustomNightTemp(value)
                }
            }
            Scale { Layout.leftMargin: root.labelWidth + 6; Layout.rightMargin: 60 }
            CheckBox {
                Layout.leftMargin: root.labelWidth
                text: qsTr("Use KDE temperatures")
                checked: root.s.useKdeTemps
                onClicked: backend.setUseKdeTemps(checked)
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: root.labelWidth + 6
                wrapMode: Text.WordWrap
                opacity: 0.8
                text: root.s.useKdeTemps
                      ? qsTr("Day and night: preview only. Uncheck to save custom values.")
                      : qsTr("The night temperature is used in the final phase.")
            }
            Kirigami.Separator { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                Kirigami.Heading { level: 3; text: qsTr("Phases"); Layout.fillWidth: true }
                Button {
                    text: qsTr("Add phase")
                    icon.name: "list-add"
                    onClicked: backend.addPhase()
                }
            }
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.preview.sunsetWarning || ""
                type: Kirigami.MessageType.Warning
            }
            Repeater {
                model: phases
                RowLayout {
                    id: phase
                    required property int index
                    required property string clockTime
                    required property int temp
                    required property string shortLabel
                    required property bool tempLocked
                    readonly property bool automatic: index === 0 && root.useSunset
                    required property bool removable
                    required property string color
                    readonly property string name: shortLabel
                    Layout.fillWidth: true
                    Rectangle { implicitWidth: 12; implicitHeight: 12; radius: 6; color: phase.color; border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25) }
                    Label { text: phase.name; Layout.preferredWidth: 65 }
                    HourField {
                        visible: !phase.automatic
                        Accessible.name: qsTr("Start of %1").arg(phase.name)
                        clockValue: chart.dragging === phase.index ? chart.clock(phase.index) : phase.clockTime
                        onSubmitted: time => backend.editPhaseTime(phase.index, time)
                    }
                    Label {
                        visible: phase.automatic
                        Layout.preferredWidth: 96
                        horizontalAlignment: Text.AlignHCenter
                        text: root.preview.segments?.[phase.index]?.time || phase.clockTime
                    }
                    Label {
                        Layout.preferredWidth: 62
                        text: "→ " + (chart.count > phase.index ? chart.clock(phase.index + 1) : "—")
                    }
                    TempRow {
                        description: qsTr("%1 temperature").arg(phase.name)
                        temperature: phase.temp
                        previewOnly: phase.tempLocked
                        onEdited: value => backend.editPhaseTemp(phase.index, value)
                    }
                    ComboBox {
                        visible: phase.index === 0
                        objectName: "sunsetSelector" + phase.index
                        Layout.preferredWidth: 165
                        Accessible.name: qsTr("Schedule for %1").arg(phase.name)
                        model: [qsTr("Custom time"), qsTr("KDE sunset")]
                        currentIndex: phase.automatic ? 1 : 0
                        onActivated: backend.setSunset(currentIndex === 1)
                    }
                    Button {
                        icon.name: "list-remove"
                        flat: true
                        enabled: phase.removable
                        Accessible.name: qsTr("Remove %1").arg(phase.name)
                        ToolTip.visible: hovered
                        ToolTip.text: Accessible.name
                        onClicked: backend.removePhase(phase.index)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Rectangle { implicitWidth: 12; implicitHeight: 12; radius: 6; color: root.s.dayColor }
                Label { text: qsTr("Day"); Layout.preferredWidth: 65 }
                HourField {
                    visible: !root.kdeHours
                    Accessible.name: qsTr("Start of day")
                    clockValue: chart.dragging === chart.count ? chart.clock(chart.count) : root.endTime
                    onSubmitted: time => backend.editEnd(time)
                }
                Label {
                    visible: root.kdeHours
                    Layout.preferredWidth: 96
                    horizontalAlignment: Text.AlignHCenter
                    text: root.preview.end || "—"
                }
                Label {
                    text: qsTr("→ %1  (phase 1)").arg(chart.dragging === 0 ? chart.clock(0) : (root.preview.nextStart || "—"))
                }
                Item { Layout.fillWidth: true }
                ComboBox {
                    Layout.preferredWidth: 165
                    Accessible.name: qsTr("Start of day")
                    model: [qsTr("Custom time"), qsTr("KDE sunrise")]
                    currentIndex: root.kdeHours ? 1 : 0
                    onActivated: backend.setScheduleMode(currentIndex ? "kde" : "own")
                }
                Button {
                    visible: root.kdeHours
                    icon.name: "configure"
                    Accessible.name: qsTr("Configure KDE sunrise")
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    onClicked: backend.openKdeNightTime()
                }
            }
            Kirigami.Separator { Layout.fillWidth: true }
            CheckBox {
                text: qsTr("Start in the tray when Plasma starts")
                checked: root.s.autostart
                onClicked: backend.setAutostart(checked)
            }
            Item { Layout.preferredHeight: 4 }
        }
    }
    footer: ToolBar {
        implicitHeight: 50
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: root.margin
            anchors.rightMargin: root.margin
            Button {
                text: qsTr("Reset phases")
                icon.name: "edit-undo"
                onClicked: reset.open()
            }
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("KDE Night Light")
                enabled: !root.s.editingKde
                icon.name: "configure"
                onClicked: backend.openKdeNightLight()
            }
            Button { text: qsTr("Close"); icon.name: "window-close"; onClicked: root.close() }
        }
    }
    Dialog {
        id: reset
        anchors.centerIn: Overlay.overlay
        parent: Overlay.overlay
        modal: true
        title: qsTr("Reset phases?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: backend.resetProfile()
    }
}
