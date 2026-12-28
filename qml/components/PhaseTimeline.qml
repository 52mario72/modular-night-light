// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

Item {
    id: bar
    objectName: "phaseTimeline"
    required property var segments
    required property color dayColor
    required property bool automaticEnd
    required property int sunsetIndex
    function fixed(i) { return i >= 0 && (i === sunsetIndex || (i === count && automaticEnd)) }
    signal edited(int boundary, string time)
    implicitHeight: 40
    readonly property int count: segments.length
    property int dragging: -1
    property int draft: 0

    // Order boundaries from noon to the following noon, including a midnight crossing.
    readonly property var offsets: {
        const points = segments.map(s => (Math.floor(s.startMinute) + 720) % 1440)
        if (points.length)
            points.push((Math.floor(segments[count - 1].endMinute) + 720) % 1440 || 1440)
        return points
    }
    function offset(i) {
        return i === dragging ? draft : offsets[i]
    }
    function minute(i) {
        return (offset(i) + 720) % 1440
    }
    function clock(i) {
        const m = minute(i)
        return String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0")
    }
    function boundaryX(i) {
        return minute(i) * width / 1440
    }
    function nearest(x) {
        let best = -1
        let distance = 9
        for (let i = 0; i < offsets.length; ++i) {
            const delta = Math.abs(x - boundaryX(i))
            const d = Math.min(delta, width - delta)
            if (d < distance) {
                best = i
                distance = d
            }
        }
        return best
    }
    function name(i) {
        return i === count ? qsTr("Day") : qsTr("Phase %1").arg(i + 1)
    }
    onOffsetsChanged: dragging = -1

    Repeater {
        model: bar.count ? bar.count + 1 : 0
        delegate: Item {
            id: span
            required property int index
            anchors.fill: parent
            readonly property int first: bar.minute(index)
            readonly property int lengthMinutes: index === bar.count
                ? 1440 + bar.offset(0) - bar.offset(index)
                : bar.offset(index + 1) - bar.offset(index)
            readonly property bool day: index === bar.count
            readonly property color tint: day ? bar.dayColor : bar.segments[index].color
            Repeater {
                model: 2
                delegate: Rectangle {
                    required property int index
                    readonly property int start: index ? 0 : span.first
                    readonly property int duration: index
                        ? Math.max(0, span.first + span.lengthMinutes - 1440)
                        : Math.min(span.lengthMinutes, 1440 - span.first)
                    x: Math.round(start * bar.width / 1440)
                    width: Math.round((start + duration) * bar.width / 1440) - x
                    height: bar.height
                    visible: duration > 0
                    color: span.tint
                    clip: true
                    Label {
                        anchors.centerIn: parent
                        color: "#201810"
                        font.bold: true
                        font.pixelSize: parent.width < 14 ? 10 : 12
                        text: parent.width >= 56 ? (span.day ? "☀  " + qsTr("Day") : bar.name(span.index))
                                                 : (span.day ? "☀" : String(span.index + 1))
                        visible: parent.width >= implicitWidth + 1
                    }
                }
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.3)
    }
    Repeater {
        model: bar.offsets.length
        delegate: Rectangle {
            required property int index
            readonly property bool locked: bar.fixed(index)
            readonly property bool highlighted: index === pointer.selected
            x: Math.round(bar.boundaryX(index)) - 1
            width: 2
            height: bar.height
            color: highlighted ? "#171717" : "#70000000"
            Rectangle {
                visible: !parent.locked
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.highlighted ? 0 : 1
                width: parent.highlighted ? 9 : 6
                height: parent.highlighted ? 13 : 10
                radius: 3
                border.color: "#8a000000"
                color: "white"
            }
        }
    }
    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        property real originX
        readonly property int selected: bar.dragging >= 0 ? bar.dragging
            : containsMouse ? bar.nearest(mouseX) : -1
        readonly property int hoveredSpan: {
            if (!containsMouse || bar.count === 0)
                return -1
            const m = (mouseX * 1440 / width + 720) % 1440
            return bar.segments.findIndex((s, i) => m >= bar.offset(i) && m < bar.offset(i + 1))
        }
        readonly property bool locked: bar.fixed(selected)
        cursorShape: selected >= 0 && !locked ? Qt.SizeHorCursor : Qt.ArrowCursor
        onPressed: mouse => {
            const i = bar.nearest(mouse.x)
            if (i < 0 || bar.fixed(i)) {
                mouse.accepted = false
                return
            }
            originX = mouse.x
            bar.draft = bar.offsets[i]
            bar.dragging = i
        }
        onPositionChanged: mouse => {
            const i = bar.dragging
            if (i < 0)
                return
            const lower = i ? bar.offsets[i - 1] + 1 : 0
            const upper = i === bar.count ? 1440 : bar.offsets[i + 1] - 1
            const delta = Math.round((mouse.x - originX) * 1440 / bar.width)
            bar.draft = Math.max(lower, Math.min(upper, bar.offsets[i] + delta))
        }
        onReleased: {
            const i = bar.dragging
            if (i >= 0 && bar.draft !== bar.offsets[i])
                bar.edited(i, bar.clock(i))
            bar.dragging = -1
        }
        onCanceled: bar.dragging = -1
    }
    ToolTip {
        visible: pointer.selected >= 0 || pointer.hoveredSpan >= 0
        delay: bar.dragging >= 0 ? 0 : 200
        x: Math.max(0, Math.min(bar.width - width, pointer.mouseX - width / 2))
        y: -height - 6
        text: pointer.selected >= 0
            ? bar.name(pointer.selected) + " · " + bar.clock(pointer.selected)
                + (pointer.locked ? " · " + (pointer.selected === bar.count ? qsTr("KDE sunrise") : qsTr("KDE sunset")) : "")
            : pointer.hoveredSpan >= 0
                ? bar.name(pointer.hoveredSpan) + " · " + bar.clock(pointer.hoveredSpan)
                    + " → " + bar.clock(pointer.hoveredSpan + 1)
                : ""
    }
}
