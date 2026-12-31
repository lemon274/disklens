import QtQuick
import QtQuick.Controls

// One choice in a row of filters.
AbstractButton {
    id: chip
    property color dot: "transparent"
    implicitHeight: 28
    implicitWidth: row.implicitWidth + 20
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        radius: Ui.radius
        color: chip.checked ? Ui.picked : chip.hovered ? Ui.hover : Ui.surface
        border.width: 1
        border.color: chip.checked ? theme.accent : Ui.line
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 7
            Rectangle {
                visible: chip.dot.a > 0
                anchors.verticalCenter: parent.verticalCenter
                width: 8; height: 8; radius: 4
                color: chip.dot
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: chip.text
                color: chip.checked ? Ui.ink : Ui.muted
                font.pixelSize: 12
            }
        }
    }
}
