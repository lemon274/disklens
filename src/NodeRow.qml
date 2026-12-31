import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One file or folder in a list: what it is, how big, and a bar against the
// largest beside it.
Item {
    id: row
    required property int nodeId
    required property string name
    required property string folderPath
    required property real bytes
    required property real share
    required property real relative
    required property int files
    required property bool folder
    required property int category
    required property real modified
    required property string note

    property bool showsPath: false
    readonly property bool picked: backend.selectedId === nodeId
    readonly property bool hovered: mouse.containsMouse
    signal opened()

    implicitHeight: showsPath ? 56 : 50
    width: ListView.view ? ListView.view.width : 0

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: Ui.radius
        color: row.picked ? Ui.picked : row.hovered ? Ui.raised : "transparent"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 12
        spacing: 11

        Rectangle {
            Layout.preferredWidth: 30
            Layout.preferredHeight: 30
            radius: Ui.small
            color: Ui.mix(theme.background, Ui.category(row.category), 0.22)
            Glyph {
                anchors.centerIn: parent
                size: 17
                name: row.note === "drive" ? "disk" : row.note === "locked" ? "lock" : row.note === "snapshots" ? "clock"
                    : row.folder ? "folder" : Ui.categoryIcon(row.category)
                tint: Ui.mix(Ui.category(row.category), theme.foreground, 0.25)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            RowLayout {
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: row.name
                    elide: Text.ElideMiddle
                    font.pixelSize: 13
                    font.weight: row.folder ? Font.DemiBold : Font.Normal
                    textFormat: Text.PlainText
                }
                Label {
                    text: row.note === "drive" ? qsTr("Other drive") : row.note === "locked" && row.bytes < 100000 ? qsTr("Locked")
                        : row.note === "snapshots" ? qsTr("Not counted") : Ui.bytes(row.bytes)
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }
            }
            Label {
                visible: row.showsPath
                Layout.fillWidth: true
                text: row.folderPath
                elide: Text.ElideMiddle
                font.pixelSize: 11
                color: Ui.muted
                textFormat: Text.PlainText
            }
            RowLayout {
                visible: !row.showsPath
                spacing: 10
                Meter {
                    Layout.fillWidth: true
                    implicitHeight: 5
                    value: row.relative
                    fill: Ui.category(row.category)
                }
                Label {
                    Layout.preferredWidth: 58
                    horizontalAlignment: Text.AlignRight
                    text: Ui.percent(row.share)
                    font.pixelSize: 11
                    color: Ui.muted
                }
            }
        }
        Label {
            visible: row.showsPath && row.width > 520
            Layout.preferredWidth: 110
            horizontalAlignment: Text.AlignRight
            text: Ui.ago(row.modified)
            font.pixelSize: 12
            color: Ui.muted
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: backend.select(row.nodeId)
        onDoubleClicked: row.opened()
    }
}
