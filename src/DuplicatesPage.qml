import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    EmptyNote {
        id: intro
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -30
        visible: backend.duplicateState !== "done" || backend.duplicates.length === 0
        glyph: backend.duplicateState === "done" ? "check" : "copy"
        title: backend.duplicateState === "done" ? qsTr("No duplicates") : backend.duplicateState === "looking" ? qsTr("Comparing files…") : qsTr("Find files you have twice")
        text: backend.duplicateState === "done" ? qsTr("No two files over 1 MB are the same.")
            : qsTr("Compares files over 1 MB that have the same size. This is the only part of Disk Lens that reads what is inside files, so it starts only when you say so. Nothing is changed.")
    }
    ColumnLayout {
        anchors.top: intro.bottom
        anchors.topMargin: 20
        anchors.horizontalCenter: parent.horizontalCenter
        visible: backend.duplicateState !== "done"
        width: 280
        spacing: 14
        Meter { visible: backend.duplicateState === "looking"; Layout.fillWidth: true; value: backend.duplicateProgress }
        ActionButton {
            objectName: "findDuplicates"
            Layout.alignment: Qt.AlignHCenter
            implicitHeight: 40
            primary: backend.duplicateState !== "looking"
            glyph: backend.duplicateState === "looking" ? "close" : "search"
            text: backend.duplicateState === "looking" ? qsTr("Stop") : qsTr("Find duplicates")
            onClicked: backend.duplicateState === "looking" ? backend.stopDuplicates() : backend.findDuplicates()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: backend.duplicateState === "done" && backend.duplicates.length > 0
        spacing: 12
        Label {
            objectName: "duplicateSummary"
            Layout.fillWidth: true
            text: qsTr("%1 taken by extra copies").arg(Ui.bytes(backend.duplicateBytes))
            font.pixelSize: 20
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Pick the copies you don't need and move them to the trash. Copies made on the same Btrfs drive may already share their space.")
            color: Ui.muted
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 10
            model: backend.duplicates
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: Panel {
                id: group
                required property var modelData
                width: ListView.view.width
                implicitHeight: groupColumn.implicitHeight + 20
                ColumnLayout {
                    id: groupColumn
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 2
                    RowLayout {
                        Layout.margins: 4
                        spacing: 10
                        Glyph { name: Ui.categoryIcon(group.modelData.copies[0].category); size: 18; tint: Ui.category(group.modelData.copies[0].category) }
                        Label { Layout.fillWidth: true; text: qsTr("%Ln copies of %1 each", "", group.modelData.copies.length).arg(Ui.bytes(group.modelData.length)); font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Label { text: qsTr("%1 to gain").arg(Ui.bytes(group.modelData.wasted)); font.pixelSize: 12; color: Ui.muted }
                    }
                    Repeater {
                        model: group.modelData.copies
                        delegate: Item {
                            id: copy
                            required property var modelData
                            readonly property bool picked: backend.selectedId === modelData.nodeId
                            objectName: "copy"
                            Layout.fillWidth: true
                            implicitHeight: 32
                            Rectangle { anchors.fill: parent; radius: Ui.radius; color: copy.picked ? Ui.picked : copyMouse.containsMouse ? Ui.raised : "transparent" }
                            MouseArea { id: copyMouse; anchors.fill: parent; hoverEnabled: true; onClicked: backend.select(copy.modelData.nodeId) }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 4
                                spacing: 8
                                Label { Layout.fillWidth: true; text: copy.modelData.shortPath; font.pixelSize: 12; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                                Label { text: Ui.ago(copy.modelData.modified); font.pixelSize: 12; color: Ui.muted }
                                ActionButton { implicitHeight: 26; glyph: "folder-open"; hint: qsTr("Show in the file manager"); onClicked: backend.reveal(copy.modelData.nodeId) }
                            }
                        }
                    }
                }
            }
        }
    }
}
