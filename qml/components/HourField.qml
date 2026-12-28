// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: field
    required property string clockValue
    signal submitted(string clock)
    spacing: 0
    Layout.preferredWidth: 96
    Layout.maximumWidth: 96

    function submit(time) {
        if (time !== clockValue)
            submitted(time)
        editor.text = Qt.binding(() => field.clockValue)
    }

    TextField {
        id: editor
        objectName: field.Accessible.name
        Accessible.name: field.Accessible.name
        Layout.fillWidth: true
        Layout.minimumWidth: 62
        horizontalAlignment: Text.AlignHCenter
        inputMask: "99:99"
        text: field.clockValue
        onEditingFinished: field.submit(text)
        Keys.onDownPressed: hours.open()
        Keys.onUpPressed: hours.open()
    }
    Button {
        objectName: qsTr("Select %1").arg(field.Accessible.name)
        Accessible.name: objectName
        icon.name: "arrow-down"
        Layout.preferredWidth: 30
        onClicked: hours.open()
    }
    Popup {
        id: hours
        width: Math.max(field.width, 106)
        height: 224
        padding: 3
        margins: 6
        y: field.mapToItem(Overlay.overlay, 0, field.height).y + height + 6 < Overlay.overlay.height
           ? field.height : -height
        focus: true
        onOpened: {
            list.currentIndex = parseInt(field.clockValue.slice(0, 2), 10)
            list.positionViewAtIndex(list.currentIndex, ListView.Center)
            list.forceActiveFocus()
        }
        function choose(index) {
            close()
            field.submit(String(index).padStart(2, "0") + ":00")
        }
        contentItem: ListView {
            id: list
            objectName: qsTr("Hours for %1").arg(field.Accessible.name)
            clip: true
            model: 24
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationWraps: true
            ScrollBar.vertical: ScrollBar {}
            Keys.onReturnPressed: hours.choose(currentIndex)
            Keys.onEnterPressed: hours.choose(currentIndex)
            delegate: ItemDelegate {
                required property int index
                width: list.width - 12
                height: 30
                text: String(index).padStart(2, "0") + ":00"
                highlighted: ListView.isCurrentItem
                onClicked: hours.choose(index)
            }
        }
    }
}
