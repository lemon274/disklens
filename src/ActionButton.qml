import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A button with an icon, a caption, or both.
AbstractButton {
    id: control
    property string glyph
    property bool primary: false
    property bool danger: false
    property bool active: false
    property string hint
    readonly property color captionColor: primary ? theme.accentForeground : danger ? Ui.critical : Ui.ink

    implicitHeight: 34
    implicitWidth: Math.max(implicitHeight, content.implicitWidth + (text === "" ? 16 : 24))
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1 : 0.4
    Accessible.name: text !== "" ? text : hint

    ToolTip.visible: hint !== "" && hovered
    ToolTip.delay: 500
    ToolTip.text: hint

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Ui.radius
        color: control.primary ? (control.hovered ? Ui.mix(theme.accent, theme.foreground, 0.15) : theme.accent)
             : control.active ? Ui.picked
             : control.hovered ? Ui.hover : Ui.raised
        scale: control.down ? 0.97 : 1
        Behavior on color { ColorAnimation { duration: 100 } }
        Behavior on scale { NumberAnimation { duration: 80 } }
    }
    contentItem: Item {
        implicitWidth: content.implicitWidth
        RowLayout {
            id: content
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width)
            spacing: 8
            Glyph {
                visible: control.glyph !== ""
                name: control.glyph
                tint: control.captionColor
                size: 17
            }
            Label {
                visible: control.text !== ""
                Layout.fillWidth: true
                text: control.text
                color: control.captionColor
                font.pixelSize: 13
                font.weight: control.primary ? Font.DemiBold : Font.Medium
                elide: Text.ElideRight
            }
        }
    }
}
