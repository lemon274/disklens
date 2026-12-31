import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The answer in words: which places, which kinds of thing, and what can go.
Flickable {
    id: page
    objectName: "whyPage"
    signal located(int id)
    signal filtered(int category, int age)
    readonly property var summary: backend.summary
    readonly property bool wide: column.width > 860

    contentHeight: column.implicitHeight + 40
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    component Heading: Label { font.pixelSize: 16; font.weight: Font.DemiBold; Layout.fillWidth: true; wrapMode: Text.Wrap }
    component Quiet: Label { font.pixelSize: 12; color: Ui.muted; Layout.fillWidth: true; wrapMode: Text.Wrap; lineHeight: 1.2 }

    ColumnLayout {
        id: column
        width: Math.min(1180, page.width - 24)
        x: (page.width - width) / 2
        spacing: 14

        Panel {
            Layout.fillWidth: true
            implicitHeight: headlines.implicitHeight + 44
            ColumnLayout {
                id: headlines
                anchors.fill: parent
                anchors.margins: 22
                spacing: 0
                Label {
                    objectName: "headline"
                    Layout.fillWidth: true
                    font.pixelSize: 24
                    font.weight: Font.Bold
                    wrapMode: Text.Wrap
                    text: backend.hotSpots.length
                        ? qsTr("%Ln places hold %1 of the %2 found here", "", backend.hotSpots.length).arg(Ui.percent(page.summary.explained || 0)).arg(Ui.bytes(page.summary.bytes || 0))
                        : qsTr("Nothing here takes up space")
                }
                Quiet {
                    Layout.topMargin: 6
                    font.pixelSize: 13
                    visible: page.summary.wholeDrive === true
                    text: qsTr("%1 is using %2 of %3, with %4 free.").arg(page.summary.driveName || "").arg(Ui.bytes(page.summary.driveUsed || 0)).arg(Ui.bytes(page.summary.driveTotal || 0)).arg(Ui.bytes(page.summary.driveFree || 0))
                }
                Quiet {
                    Layout.topMargin: 6
                    font.pixelSize: 13
                    visible: (page.summary.clearable || 0) > 0
                    text: qsTr("%1 of it is caches, build leftovers and the like, which is safe to clear.").arg(Ui.bytes(page.summary.clearable || 0))
                }

                // One whole, split by kind, always in the same order.
                Row {
                    id: strip
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    Layout.topMargin: 20
                    spacing: 2
                    readonly property var parts: backend.categories.filter(c => c.share >= 0.004)
                    readonly property real room: width - spacing * Math.max(0, parts.length - 1)
                    readonly property real whole: parts.reduce((sum, c) => sum + c.share, 0) || 1
                    Repeater {
                        model: strip.parts
                        delegate: Rectangle {
                            id: part
                            required property var modelData
                            width: Math.max(1, strip.room * modelData.share / strip.whole)
                            height: 28
                            radius: Ui.small
                            color: partMouse.containsMouse ? Ui.mix(Ui.category(modelData.category), theme.foreground, 0.2) : Ui.category(modelData.category)
                            Label {
                                anchors.left: parent.left
                                anchors.leftMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                visible: implicitWidth + 16 < part.width
                                text: Ui.percent(part.modelData.share)
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: Ui.inkOn(part.color)
                            }
                            MouseArea {
                                id: partMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.filtered(part.modelData.category, -1)
                                ToolTip.visible: containsMouse
                                ToolTip.text: qsTr("%1: %2, %3").arg(part.modelData.title).arg(Ui.bytes(part.modelData.bytes)).arg(Ui.percent(part.modelData.share))
                            }
                        }
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    spacing: 8
                    Repeater {
                        model: backend.categories.filter(c => c.bytes > 0)
                        delegate: Chip {
                            required property var modelData
                            dot: Ui.category(modelData.category)
                            text: modelData.title + "  " + Ui.bytes(modelData.bytes)
                            onClicked: page.filtered(modelData.category, -1)
                        }
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: page.wide ? 2 : 1
            columnSpacing: 14
            rowSpacing: 14

            Panel {
                Layout.fillWidth: true
                Layout.preferredWidth: 3
                Layout.alignment: Qt.AlignTop
                implicitHeight: spots.implicitHeight + 32
                ColumnLayout {
                    id: spots
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 2
                    Heading { text: qsTr("The places that explain it") }
                    Quiet { text: qsTr("Followed down to where the space really sits. Click one to see inside."); Layout.bottomMargin: 8 }
                    Repeater {
                        model: backend.hotSpots
                        delegate: Item {
                            id: spot
                            required property var modelData
                            objectName: "hotSpot"
                            Layout.fillWidth: true
                            implicitHeight: 58
                            Rectangle { anchors.fill: parent; radius: Ui.radius; color: spotMouse.containsMouse ? Ui.raised : "transparent" }
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 4
                                RowLayout {
                                    spacing: 8
                                    Label { Layout.maximumWidth: spot.width * 0.5; text: spot.modelData.name; font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                                    Label { Layout.fillWidth: true; text: spot.modelData.about; font.pixelSize: 12; color: Ui.muted; elide: Text.ElideRight }
                                    Label { text: Ui.bytes(spot.modelData.bytes); font.pixelSize: 13; font.weight: Font.Medium }
                                }
                                Label { Layout.fillWidth: true; text: spot.modelData.shortPath; font.pixelSize: 11; color: Ui.muted; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                                Meter { Layout.fillWidth: true; implicitHeight: 5; value: spot.modelData.share; fill: Ui.category(spot.modelData.category) }
                            }
                            MouseArea { id: spotMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: page.located(spot.modelData.nodeId) }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 2
                Layout.alignment: Qt.AlignTop
                spacing: 14

                Panel {
                    Layout.fillWidth: true
                    implicitHeight: ages.implicitHeight + 32
                    ColumnLayout {
                        id: ages
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 2
                        Heading { text: qsTr("When files last changed"); Layout.bottomMargin: 6 }
                        Repeater {
                            model: backend.ages
                            delegate: Item {
                                id: age
                                required property var modelData
                                required property int index
                                Layout.fillWidth: true
                                implicitHeight: 42
                                Rectangle { anchors.fill: parent; radius: Ui.radius; color: ageMouse.containsMouse ? Ui.raised : "transparent" }
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    spacing: 5
                                    RowLayout {
                                        Label { Layout.fillWidth: true; text: age.modelData.title; font.pixelSize: 13; elide: Text.ElideRight }
                                        Label { text: Ui.bytes(age.modelData.bytes); font.pixelSize: 13; color: Ui.muted }
                                    }
                                    Meter { Layout.fillWidth: true; implicitHeight: 5; value: age.modelData.share }
                                }
                                MouseArea { id: ageMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: page.filtered(-1, age.index) }
                            }
                        }
                    }
                }

                Panel {
                    visible: (page.summary.locked || 0) > 0 || (page.summary.snapshots || 0) > 0 || (page.summary.unseen || 0) > 1e8
                    Layout.fillWidth: true
                    implicitHeight: unseen.implicitHeight + 32
                    ColumnLayout {
                        id: unseen
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8
                        Heading { text: qsTr("What the scan couldn't see") }
                        Quiet {
                            visible: (page.summary.unseen || 0) > 1e8
                            text: qsTr("The drive reports %1 more in use than was found.").arg(Ui.bytes(page.summary.unseen || 0))
                        }
                        Quiet { visible: (page.summary.locked || 0) > 0; text: qsTr("%Ln folders are locked for your user.", "", page.summary.locked || 0) }
                        Quiet { visible: (page.summary.snapshots || 0) > 0; text: qsTr("System snapshots are kept here. They hold on to files you have deleted, so freed space may only return once they expire.") }
                    }
                }
            }
        }

        Label {
            visible: backend.findings.length > 0
            Layout.topMargin: 10
            text: qsTr("What could go")
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }
        GridLayout {
            Layout.fillWidth: true
            columns: page.wide ? 2 : 1
            columnSpacing: 14
            rowSpacing: 14
            Repeater {
                model: backend.findings
                delegate: Panel {
                    id: finding
                    required property var modelData
                    property bool expanded: false
                    objectName: "finding"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    implicitHeight: findingColumn.implicitHeight + 32
                    ColumnLayout {
                        id: findingColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 16
                        spacing: 8
                        RowLayout {
                            spacing: 10
                            Glyph { name: finding.modelData.icon; size: 20; tint: theme.accent }
                            Label { Layout.fillWidth: true; text: finding.modelData.title; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
                            Label { visible: finding.modelData.bytes > 0; text: Ui.bytes(finding.modelData.bytes); font.pixelSize: 17; font.weight: Font.Bold }
                        }
                        Quiet { text: finding.modelData.text; font.pixelSize: 13 }
                        SafetyTag { safety: finding.modelData.safety }
                        CommandLine { Layout.fillWidth: true; command: finding.modelData.command }
                        Repeater {
                            model: finding.expanded ? finding.modelData.places : finding.modelData.places.slice(0, 3)
                            delegate: Item {
                                id: place
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 26
                                Rectangle { anchors.fill: parent; radius: Ui.small; color: placeMouse.containsMouse ? Ui.hover : "transparent" }
                                MouseArea { id: placeMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: page.located(place.modelData.nodeId) }
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    spacing: 8
                                    Label { Layout.fillWidth: true; text: place.modelData.shortPath; font.pixelSize: 12; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                                    Label { text: Ui.bytes(place.modelData.bytes); font.pixelSize: 12; color: Ui.muted }
                                    ActionButton { implicitHeight: 24; glyph: "folder-open"; hint: qsTr("Show in the file manager"); onClicked: backend.reveal(place.modelData.nodeId) }
                                }
                            }
                        }
                        ActionButton {
                            visible: finding.modelData.places.length > 3
                            implicitHeight: 28
                            text: finding.expanded ? qsTr("Show fewer") : qsTr("Show %Ln more", "", finding.modelData.places.length - 3)
                            onClicked: finding.expanded = !finding.expanded
                        }
                    }
                }
            }
        }
    }
}
