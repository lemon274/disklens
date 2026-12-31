import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every file in the scan, largest first, narrowed by name, kind and age.
Item {
    id: page
    readonly property alias listView: list
    signal located(int id)

    Connections {
        target: backend
        function onSelectionChanged() {
            list.currentIndex = backend.results.rowOf(backend.selectedId)
            if (list.currentIndex >= 0)
                list.positionViewAtIndex(list.currentIndex, ListView.Contain)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        Flow {
            Layout.fillWidth: true
            spacing: 7
            Chip { text: qsTr("Every kind"); checked: backend.category < 0; onClicked: backend.category = -1 }
            Repeater {
                model: backend.categories.filter(c => c.files > 0)
                delegate: Chip {
                    required property var modelData
                    text: modelData.title
                    dot: Ui.category(modelData.category)
                    checked: backend.category === modelData.category
                    onClicked: backend.category = checked ? -1 : modelData.category
                }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 7
            Chip { text: qsTr("Changed any time"); checked: backend.age < 0; onClicked: backend.age = -1 }
            Repeater {
                model: backend.ages
                delegate: Chip {
                    required property var modelData
                    required property int index
                    text: modelData.title
                    checked: backend.age === index
                    onClicked: backend.age = checked ? -1 : index
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                objectName: "resultSummary"
                Layout.fillWidth: true
                text: qsTr("%Ln found", "", backend.resultCount) + ", " + Ui.bytes(backend.resultBytes)
                      + (list.count < backend.resultCount ? "  ·  " + qsTr("showing the largest %1").arg(Ui.number(list.count)) : "")
                color: Ui.muted
                font.pixelSize: 12
                elide: Text.ElideRight
            }
            ActionButton {
                visible: backend.query !== "" || backend.category >= 0 || backend.age >= 0
                implicitHeight: 26
                glyph: "close"
                text: qsTr("Clear filters")
                onClicked: { win.clearSearch(); backend.clearFilters() }
            }
        }
        Panel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: list
                objectName: "results"
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                model: backend.results
                currentIndex: -1
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                delegate: NodeRow {
                    showsPath: true
                    onOpened: page.located(nodeId)
                }
            }
            EmptyNote {
                anchors.centerIn: parent
                visible: list.count === 0
                glyph: "search"
                title: qsTr("Nothing matches")
                text: qsTr("Try fewer filters, or another word.")
            }
        }
    }
}
