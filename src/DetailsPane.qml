import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Exactly what the picked file or folder is, and what can be done with it.
Panel {
    id: pane
    readonly property var item: backend.selected
    property bool showsLocate: false
    signal trashAsked(int id)
    signal located(int id)

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 1
        anchors.bottomMargin: actions.height + 1
        contentHeight: column.implicitHeight + 36
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: 18
            y: 18
            width: flick.width - 36
            spacing: 0

            RowLayout {
                spacing: 12
                Rectangle {
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    radius: Ui.radius
                    color: Ui.mix(theme.background, Ui.category(pane.item.category || 0), 0.22)
                    Glyph {
                        anchors.centerIn: parent
                        size: 24
                        name: pane.item.icon || ""
                        tint: Ui.mix(Ui.category(pane.item.category || 0), theme.foreground, 0.25)
                    }
                }
                ColumnLayout {
                    spacing: 2
                    Label {
                        objectName: "detailsName"
                        Layout.fillWidth: true
                        text: pane.item.name || ""
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        wrapMode: Text.WrapAnywhere
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Label {
                        Layout.fillWidth: true
                        text: pane.item.about || ""
                        font.pixelSize: 12
                        color: Ui.muted
                        wrapMode: Text.Wrap
                    }
                }
            }

            Label {
                Layout.topMargin: 18
                text: Ui.bytes(pane.item.bytes || 0)
                font.pixelSize: 32
                font.weight: Font.Bold
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("%1 of the scan").arg(Ui.percent(pane.item.share || 0))
                font.pixelSize: 12
                color: Ui.muted
            }
            Meter { Layout.fillWidth: true; Layout.topMargin: 10; value: pane.item.share || 0; fill: Ui.category(pane.item.category || 0) }

            Label {
                Layout.topMargin: 22
                text: qsTr("What this is")
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 5
                text: pane.item.text || ""
                font.pixelSize: 13
                lineHeight: 1.25
                color: Ui.muted
                wrapMode: Text.Wrap
            }
            SafetyTag { Layout.topMargin: 10; visible: pane.item.judged === true; safety: pane.item.safety || 0 }
            CommandLine { Layout.fillWidth: true; Layout.topMargin: 10; command: pane.item.command || "" }

            GridLayout {
                Layout.fillWidth: true
                Layout.topMargin: 22
                columns: 2
                columnSpacing: 14
                rowSpacing: 8
                component Fact: Label { font.pixelSize: 12; color: Ui.muted; Layout.alignment: Qt.AlignTop }
                component Value: Label { font.pixelSize: 12; Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText }

                Fact { visible: pane.item.folder === true; text: qsTr("Files inside") }
                Value { visible: pane.item.folder === true; text: Ui.number(pane.item.files || 0) }
                Fact { text: qsTr("Last changed") }
                Value { text: Ui.ago(pane.item.modified || 0) }
                Fact { text: qsTr("Of its folder") }
                Value { text: Ui.percent(pane.item.ofFolder || 0) }
                Fact { text: qsTr("Space on disk") }
                Value { text: Ui.bytes(pane.item.disk || 0) }
                Fact { text: qsTr("File size") }
                Value { text: Ui.bytes(pane.item.length || 0) }
            }
            Label { Layout.topMargin: 14; text: qsTr("Location"); font.pixelSize: 12; color: Ui.muted }
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 4
                text: pane.item.path || ""
                font.pixelSize: 12
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
            }
        }
    }

    Rectangle {
        id: actions
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 1
        height: buttons.implicitHeight + 24
        color: Ui.surface
        radius: Ui.radius
        Rectangle { width: parent.width; height: 1; color: Ui.line }

        ColumnLayout {
            id: buttons
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 12
            spacing: 8
            ActionButton {
                objectName: "reveal"
                Layout.fillWidth: true
                implicitHeight: 40
                primary: true
                glyph: "folder-open"
                text: pane.item.folder ? qsTr("Open folder") : qsTr("Show in folder")
                onClicked: backend.reveal(pane.item.nodeId)
            }
            RowLayout {
                spacing: 8
                ActionButton { Layout.fillWidth: true; visible: pane.showsLocate; glyph: "tiles"; hint: qsTr("Show on the map"); onClicked: pane.located(pane.item.nodeId) }
                ActionButton { Layout.fillWidth: true; visible: pane.item.folder === false; glyph: "open"; hint: qsTr("Open the file"); onClicked: backend.openFile(pane.item.nodeId) }
                ActionButton { Layout.fillWidth: true; glyph: "terminal"; hint: qsTr("Open a terminal here"); onClicked: backend.openTerminal(pane.item.nodeId) }
                ActionButton { Layout.fillWidth: true; glyph: "copy"; hint: qsTr("Copy the path"); onClicked: backend.copyPath(pane.item.nodeId) }
                ActionButton {
                    objectName: "trash"
                    Layout.fillWidth: true
                    danger: true
                    glyph: "trash"
                    enabled: pane.item.trashProblem === ""
                    hint: qsTr("Move to the trash")
                    onClicked: pane.trashAsked(pane.item.nodeId)
                }
            }
        }
    }
}
