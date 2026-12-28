// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    required property int temperature
    required property string description
    property bool previewOnly: false
    signal edited(int kelvin)
    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing * 2

    function finish() {
        if (!slider.dirty)
            return
        slider.dirty = false
        backend.finishPreview()
        const result = slider.kelvin
        slider.value = Qt.binding(() => row.temperature)
        if (!row.previewOnly && result !== row.temperature)
            row.edited(result)
    }

    Slider {
        id: slider
        objectName: row.description
        Accessible.name: row.description
        Layout.fillWidth: true
        Layout.minimumWidth: 90
        from: 6500
        to: 1000
        stepSize: 50
        snapMode: Slider.SnapAlways
        Kirigami.StyleHints.tickMarkStepSize: -1
        value: row.temperature
        property bool dirty: false
        readonly property int kelvin: Math.round(value)
        onMoved: {
            dirty = true
            backend.previewTemperature(kelvin)
            if (!pressed)
                keyboardCommit.restart()
        }
        onPressedChanged: {
            keyboardCommit.stop()
            if (!pressed)
                row.finish()
        }
        Timer {
            id: keyboardCommit
            interval: 250
            onTriggered: row.finish()
        }
        ToolTip.visible: hovered && row.previewOnly
        ToolTip.text: "Solo vista previa. Desmarca «Usar temperaturas de KDE» para guardar cambios."
    }
    Label {
        id: readout
        Layout.minimumWidth: metrics.width
        horizontalAlignment: Text.AlignRight
        text: slider.kelvin + " K"
        TextMetrics { id: metrics; font: readout.font; text: "6500 K" }
    }
}
