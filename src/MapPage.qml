import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import DiskLens

// The folder on screen, as a list and as a picture.
Item {
    id: page
    property bool rings: false
    readonly property alias listView: list

    // The list follows the selection, whoever made it.
    function sync() {
        list.currentIndex = backend.contents.rowOf(backend.selectedId)
        if (list.currentIndex >= 0)
            list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }
    Connections {
        target: backend
        function onSelectionChanged() { page.sync() }
        function onCurrentChanged() { appear.restart(); page.sync() }
    }
    NumberAnimation { id: appear; target: map; property: "opacity"; from: 0.25; to: 1; duration: 180; easing.type: Easing.OutCubic }

    RowLayout {
        anchors.fill: parent
        spacing: 14

        Panel {
            Layout.preferredWidth: Math.max(270, Math.min(380, page.width * 0.36))
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 4

                RowLayout {
                    Layout.margins: 4
                    spacing: 4
                    ActionButton {
                        glyph: "up"
                        hint: qsTr("Up one folder")
                        implicitHeight: 28
                        enabled: backend.crumbs.length > 1
                        onClicked: backend.up()
                    }
                    Item { Layout.fillWidth: true }
                    Repeater {
                        model: [
                            { key: "size", title: qsTr("Size") },
                            { key: "name", title: qsTr("Name") },
                            { key: "files", title: qsTr("Files") },
                            { key: "modified", title: qsTr("Newest") }
                        ]
                        delegate: AbstractButton {
                            id: sort
                            required property var modelData
                            readonly property bool chosen: backend.sortBy === modelData.key
                            implicitWidth: caption.implicitWidth + 14
                            implicitHeight: 26
                            focusPolicy: Qt.NoFocus
                            hoverEnabled: true
                            onClicked: backend.sortBy = modelData.key
                            background: Rectangle { radius: Ui.radius; color: sort.chosen ? Ui.picked : sort.hovered ? Ui.hover : "transparent" }
                            contentItem: Label {
                                id: caption
                                text: sort.modelData.title
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                font.pixelSize: 12
                                color: sort.chosen ? Ui.ink : Ui.muted
                            }
                        }
                    }
                }
                ListView {
                    id: list
                    objectName: "contents"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.contents
                    currentIndex: -1
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    delegate: NodeRow {
                        onOpened: folder ? backend.enter(nodeId) : backend.reveal(nodeId)
                        onHoveredChanged: map.hoveredId = hovered ? nodeId : -1
                    }
                    Label {
                        anchors.centerIn: parent
                        visible: list.count === 0
                        text: qsTr("Nothing in here")
                        color: Ui.muted
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    SpaceMap {
                        id: map
                        objectName: "map"
                        anchors.fill: parent
                        source: backend
                        rings: page.rings
                        light: theme.light
                        background: theme.background
                        ink: theme.foreground
                        radius: theme.radius
                    }
                    ColumnLayout {
                        // The rings' middle says what they go around.
                        visible: page.rings
                        anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height) * 0.2
                        spacing: 0
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: Ui.bytes(win.currentBytes)
                            font.pixelSize: 20
                            fontSizeMode: Text.HorizontalFit
                            minimumPixelSize: 9
                            font.weight: Font.Bold
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: backend.crumbs.length ? backend.crumbs[backend.crumbs.length - 1].name : ""
                            elide: Text.ElideMiddle
                            font.pixelSize: 11
                            color: Ui.muted
                            textFormat: Text.PlainText
                        }
                    }
                    Label {
                        anchors.centerIn: parent
                        visible: win.currentBytes === 0
                        text: qsTr("Nothing here takes up space")
                        color: Ui.muted
                    }
                    MouseArea {
                        id: pointer
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.BackButton
                        onPositionChanged: mouse => map.hoveredId = map.nodeAt(mouse.x, mouse.y)
                        onExited: map.hoveredId = -1
                        onClicked: mouse => {
                            if (mouse.button === Qt.BackButton)
                                backend.up()
                            else if (page.rings && map.hoveredId < 0)
                                backend.up() // The middle, and around the outside.
                            else
                                backend.select(map.nodeAt(mouse.x, mouse.y))
                        }
                        onDoubleClicked: mouse => {
                            const id = map.nodeAt(mouse.x, mouse.y)
                            if (id < 0)
                                return
                            if (backend.brief(id).folder)
                                backend.enter(id)
                            else
                                backend.locate(id)
                        }
                    }
                    Rectangle {
                        id: tip
                        readonly property var info: map.hoveredId >= 0 ? backend.brief(map.hoveredId) : ({})
                        visible: pointer.containsMouse && map.hoveredId >= 0
                        x: Math.min(pointer.mouseX + 16, parent.width - width)
                        y: pointer.mouseY + 20 + height > parent.height ? pointer.mouseY - height - 10 : pointer.mouseY + 20
                        width: Math.min(340, tipText.implicitWidth + 24)
                        height: tipText.implicitHeight + 18
                        radius: Ui.radius
                        color: Ui.raised
                        border.color: Ui.line
                        ColumnLayout {
                            id: tipText
                            anchors.fill: parent
                            anchors.margins: 9
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 2
                            Label { Layout.fillWidth: true; text: tip.info.name || ""; font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                            Label {
                                Layout.fillWidth: true
                                text: tip.info.bytes === undefined ? "" : qsTr("%1, %2 of the scan").arg(Ui.bytes(tip.info.bytes)).arg(Ui.percent(tip.info.share))
                                font.pixelSize: 12
                                color: Ui.muted
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Flow {
                        Layout.fillWidth: true
                        // A small window keeps the room for the map; pointing still tells.
                        opacity: page.height > 540 ? 1 : 0
                        Layout.maximumHeight: page.height > 540 ? implicitHeight : 0
                        spacing: 12
                        Repeater {
                            model: backend.categories.filter(c => c.bytes > 0)
                            delegate: Row {
                                id: key
                                required property var modelData
                                spacing: 6
                                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 9; height: 9; radius: Math.min(3, Ui.small); color: Ui.category(key.modelData.category) }
                                Label { text: key.modelData.title; font.pixelSize: 11; color: Ui.muted }
                            }
                        }
                    }
                    ActionButton { Layout.alignment: Qt.AlignTop; implicitHeight: 28; glyph: "tiles"; active: !page.rings; hint: qsTr("Show as tiles"); onClicked: page.rings = false }
                    ActionButton { Layout.alignment: Qt.AlignTop; implicitHeight: 28; glyph: "rings"; active: page.rings; hint: qsTr("Show as rings"); onClicked: page.rings = true }
                }
            }
        }
    }
}
