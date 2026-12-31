import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A command to run by hand, one click from the clipboard. Never run from here.
Rectangle {
    id: line
    property string command
    visible: command !== ""
    implicitHeight: 34
    implicitWidth: text.implicitWidth + 60
    radius: Ui.small
    color: theme.background
    border.color: Ui.line
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 3
        spacing: 6
        Label { id: text; Layout.fillWidth: true; text: line.command; font.family: "monospace"; font.pixelSize: 12; elide: Text.ElideRight; textFormat: Text.PlainText }
        ActionButton { implicitHeight: 28; glyph: "copy"; hint: qsTr("Copy the command"); onClicked: backend.copyText(line.command) }
    }
}
