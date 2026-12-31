import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Where to look. Nothing is scanned until something here is picked.
Flickable {
    id: page
    contentHeight: column.implicitHeight + 96
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    ColumnLayout {
        id: column
        width: Math.min(880, page.width - 64)
        x: (page.width - width) / 2
        y: Math.max(40, (page.height - implicitHeight) / 2 - 20)
        spacing: 0

        Label {
            text: qsTr("Where did the space go?")
            font.pixelSize: 34
            font.weight: Font.Bold
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            text: qsTr("Pick a drive or a folder to see what fills it. Only names, sizes and dates are read, and nothing leaves this computer.")
            color: Ui.muted
            font.pixelSize: 14
            lineHeight: 1.25
            wrapMode: Text.Wrap
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.topMargin: 32
            columns: column.width > 700 && backend.drives.length > 1 ? 2 : 1
            columnSpacing: 14
            rowSpacing: 14

            Repeater {
                model: backend.drives
                delegate: Panel {
                    id: card
                    required property var modelData
                    readonly property int percent: Math.round(modelData.fraction * 100)
                    objectName: "drive"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 158
                    color: cardMouse.containsMouse ? Ui.raised : Ui.surface
                    border.color: cardMouse.containsMouse ? theme.accent : Ui.line

                    MouseArea {
                        id: cardMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: backend.scan(card.modelData.path)
                    }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 0
                        RowLayout {
                            spacing: 12
                            Glyph { name: "disk"; size: 24; tint: theme.accent }
                            ColumnLayout {
                                spacing: 1
                                Label { Layout.fillWidth: true; text: card.modelData.name; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                Label {
                                    Layout.fillWidth: true
                                    text: card.modelData.path + "  ·  " + card.modelData.device + "  ·  " + card.modelData.fileSystem
                                    color: Ui.muted
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                }
                            }
                            Glyph { name: "right"; size: 18; tint: Ui.muted; mirror: win.rightToLeft }
                        }
                        Item { Layout.fillHeight: true }
                        RowLayout {
                            Label {
                                text: qsTr("%1 free").arg(Ui.bytes(card.modelData.free))
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                            }
                            Item { Layout.fillWidth: true }
                            Row {
                                visible: card.percent >= 80
                                spacing: 5
                                Glyph { name: "alert"; size: 15; tint: card.percent >= 90 ? Ui.critical : theme.light ? "#a86b00" : Ui.warning }
                                Label { text: card.percent >= 90 ? qsTr("Almost full") : qsTr("Filling up"); font.pixelSize: 12 }
                            }
                        }
                        Meter {
                            Layout.fillWidth: true
                            Layout.topMargin: 8
                            implicitHeight: 8
                            value: card.modelData.fraction
                            fill: card.percent >= 90 ? Ui.critical : card.percent >= 80 ? Ui.warning : theme.accent
                        }
                        Label {
                            Layout.topMargin: 7
                            text: qsTr("%1 of %2 used").arg(Ui.bytes(card.modelData.used)).arg(Ui.bytes(card.modelData.total))
                            color: Ui.muted
                            font.pixelSize: 12
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.topMargin: 20
            spacing: 10
            ActionButton {
                objectName: "scanHome"
                primary: true
                implicitHeight: 40
                glyph: "home"
                text: qsTr("Scan home folder")
                onClicked: backend.scan(backend.homePath)
            }
            ActionButton {
                implicitHeight: 40
                glyph: "folder-open"
                text: qsTr("Choose a folder…")
                onClicked: backend.pickFolder()
            }
            ActionButton {
                visible: backend.rootPath !== ""
                implicitHeight: 40
                glyph: "clock"
                text: qsTr("Back to the last scan")
                onClicked: win.showScan()
            }
        }
    }
}
