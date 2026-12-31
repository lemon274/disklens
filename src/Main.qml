import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1280
    height: 820
    minimumWidth: 860
    minimumHeight: 560
    visible: true
    title: backend.rootPath !== "" && backend.state === "ready" ? backend.rootPath + " - Disk Lens" : "Disk Lens"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    enum Tab { Why, Map, Files, Duplicates }

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool ready: backend.state === "ready"
    property int tab: Main.Why
    readonly property real currentBytes: backend.summary.bytes >= 0 ? backend.brief(backend.currentId).bytes || 0 : 0
    // Single keys act on the scan, unless they are being typed or a question is open.
    readonly property bool typing: search.activeFocus || help.visible || confirm.visible
    readonly property bool acting: ready && !typing
    readonly property bool picking: acting && backend.selectedId >= 0 && tab !== Main.Why

    function show(tab) {
        win.tab = tab
        if (tab === Main.Map && backend.selectedId >= 0)
            backend.locate(backend.selectedId)
        else if (tab === Main.Duplicates || (tab === Main.Files && backend.results.rowOf(backend.selectedId) < 0))
            backend.select(-1) // Picked on another view, and not to be seen on this one.
    }
    function locate(id) { backend.locate(id); win.tab = Main.Map }
    function showScan() { backend.reopen() }
    function clearSearch() { search.text = ""; search.focus = false }
    function move(step) {
        const model = tab === Main.Files ? backend.results : backend.contents
        const row = model.rowOf(backend.selectedId)
        const next = Math.max(0, Math.min(model.count - 1, row < 0 ? 0 : row + step))
        backend.select(model.idAt(next))
    }
    function enterPicked() {
        if (tab === Main.Map && backend.selected.folder)
            backend.enter(backend.selectedId)
        else if (tab !== Main.Map)
            locate(backend.selectedId)
    }
    function askTrash(id) {
        const problem = backend.trashProblem(id)
        if (problem !== "") {
            backend.trash(id) // Says why not.
            return
        }
        confirm.item = backend.brief(id)
        confirm.open()
    }

    Connections {
        target: backend
        function onStateChanged() {
            if (backend.state === "scanning") {
                win.clearSearch()
                win.tab = Main.Why
            }
        }
        function onFilterChanged() { if (backend.query === "" && search.text !== "") search.text = "" }
    }

    Shortcut { sequence: "?"; enabled: !search.activeFocus && !confirm.visible; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "1"; enabled: win.acting; onActivated: win.show(Main.Why) }
    Shortcut { sequence: "2"; enabled: win.acting; onActivated: win.show(Main.Map) }
    Shortcut { sequence: "3"; enabled: win.acting; onActivated: win.show(Main.Files) }
    Shortcut { sequence: "4"; enabled: win.acting; onActivated: win.show(Main.Duplicates) }
    Shortcut { sequence: "Up"; enabled: win.acting && (win.tab === Main.Map || win.tab === Main.Files); onActivated: win.move(-1) }
    Shortcut { sequence: "Down"; enabled: win.acting && (win.tab === Main.Map || win.tab === Main.Files); onActivated: win.move(1) }
    Shortcut { sequence: "Return"; enabled: win.picking; onActivated: win.enterPicked() }
    Shortcut { sequence: "Right"; enabled: win.picking; onActivated: win.enterPicked() }
    Shortcut { sequence: "Left"; enabled: win.acting && win.tab === Main.Map; onActivated: backend.up() }
    Shortcut { sequence: "Backspace"; enabled: win.acting && win.tab === Main.Map; onActivated: backend.up() }
    Shortcut { sequence: "Space"; enabled: win.acting && win.tab !== Main.Why; onActivated: backend.reveal(backend.selected.nodeId) }
    Shortcut { sequence: "V"; enabled: win.acting && win.tab === Main.Map; onActivated: mapPage.rings = !mapPage.rings }
    Shortcut { sequence: "T"; enabled: win.picking; onActivated: backend.openTerminal(backend.selectedId) }
    Shortcut { sequence: "C"; enabled: win.picking; onActivated: backend.copyPath(backend.selectedId) }
    Shortcut { sequence: "Delete"; enabled: win.picking; onActivated: win.askTrash(backend.selectedId) }
    Shortcut { sequences: [StandardKey.Undo]; enabled: win.acting; onActivated: backend.undoTrash() }
    Shortcut { sequence: "S"; enabled: win.acting; onActivated: backend.measuresLength = !backend.measuresLength }
    Shortcut { sequence: "R"; enabled: win.acting; onActivated: backend.rescan() }
    Shortcut { sequence: "H"; enabled: win.acting; onActivated: backend.close() }
    Shortcut { sequence: "O"; enabled: !win.typing && backend.state !== "scanning"; onActivated: backend.pickFolder() }
    Shortcut { sequence: "/"; enabled: win.acting; onActivated: search.forceActiveFocus() }
    Shortcut { sequences: [StandardKey.Find]; enabled: win.ready; onActivated: search.forceActiveFocus() }
    Shortcut {
        sequence: "Escape"
        enabled: !help.visible && !confirm.visible
        onActivated: {
            if (backend.state === "scanning") backend.stop()
            else if (search.activeFocus || search.text !== "") { win.clearSearch(); backend.query = "" }
            else if (backend.selectedId >= 0) backend.select(-1)
            else backend.dismissMessage()
        }
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        StartPage { anchors.fill: parent; visible: backend.state === "start" }
        ScanPage { anchors.fill: parent; visible: backend.state === "scanning" }

        ColumnLayout {
            anchors.fill: parent
            visible: win.ready
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 104
                color: Ui.surface

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 0

                    RowLayout {
                        Layout.preferredHeight: 60
                        Layout.maximumHeight: 60
                        spacing: 8

                        ActionButton { objectName: "home"; glyph: "disk"; hint: qsTr("Drives and folders"); onClicked: backend.close() }
                        // The way down to the folder on screen. The start gives
                        // way first when it is long.
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            Row {
                                id: trail
                                readonly property var shown: backend.crumbs.length > 5
                                    ? [backend.crumbs[0], { nodeId: backend.crumbs[backend.crumbs.length - 4].nodeId, name: "…" }].concat(backend.crumbs.slice(-3)) : backend.crumbs
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                Repeater {
                                    model: trail.shown
                                    delegate: Row {
                                        id: step
                                        required property var modelData
                                        required property int index
                                        readonly property bool last: index === trail.shown.length - 1
                                        Glyph { anchors.verticalCenter: parent.verticalCenter; visible: step.index > 0; name: "right"; size: 14; tint: Ui.muted; mirror: win.rightToLeft }
                                        AbstractButton {
                                            id: stepButton
                                            implicitHeight: 30
                                            implicitWidth: Math.min(220, stepName.implicitWidth)
                                            focusPolicy: Qt.NoFocus
                                            hoverEnabled: true
                                            onClicked: { backend.enter(step.modelData.nodeId); win.tab = Main.Map }
                                            background: Rectangle { radius: Ui.radius; color: stepButton.hovered ? Ui.hover : "transparent" }
                                            contentItem: Label {
                                                id: stepName
                                                leftPadding: 8
                                                rightPadding: 8
                                                verticalAlignment: Text.AlignVCenter
                                                text: step.index === 0 && step.modelData.name === "/" ? "/" : step.modelData.name
                                                font.pixelSize: 14
                                                font.weight: step.last ? Font.DemiBold : Font.Normal
                                                color: step.last ? Ui.ink : Ui.muted
                                                elide: Text.ElideMiddle
                                                textFormat: Text.PlainText
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: Math.min(280, win.width * 0.24)
                            Layout.preferredHeight: 34
                            radius: Ui.radius
                            color: theme.background
                            border.color: search.activeFocus ? theme.accent : Ui.line
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 4
                                spacing: 6
                                Glyph { name: "search"; size: 16; tint: Ui.muted }
                                TextInput {
                                    id: search
                                    objectName: "search"
                                    Layout.fillWidth: true
                                    clip: true
                                    color: Ui.ink
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    font.pixelSize: 13
                                    onTextEdited: {
                                        backend.query = text
                                        if (text !== "") {
                                            backend.select(-1)
                                            win.tab = Main.Files
                                        }
                                    }
                                    Keys.onReturnPressed: { focus = false; win.move(0) }
                                    Keys.onDownPressed: { focus = false; win.move(0) }
                                    Label {
                                        anchors.fill: parent
                                        visible: search.text === ""
                                        text: qsTr("Find by name")
                                        color: Ui.muted
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }
                                }
                                ActionButton { visible: search.text !== ""; implicitHeight: 26; glyph: "close"; hint: qsTr("Clear"); onClicked: { win.clearSearch(); backend.query = "" } }
                            }
                        }
                        ActionButton {
                            text: backend.measuresLength ? qsTr("File size") : qsTr("Space on disk")
                            hint: backend.measuresLength ? qsTr("Measuring how long files are. Click for the space they take.") : qsTr("Measuring the space files take. Click for how long they are.")
                            onClicked: backend.measuresLength = !backend.measuresLength
                        }
                        ActionButton { glyph: "refresh"; hint: qsTr("Scan again"); onClicked: backend.rescan() }
                        ActionButton { glyph: "question"; hint: qsTr("Shortcuts"); onClicked: help.open() }
                    }

                    RowLayout {
                        Layout.fillHeight: true
                        spacing: 4
                        Repeater {
                            model: [
                                { title: qsTr("Why it's full"), glyph: "bulb" },
                                { title: qsTr("Map"), glyph: "tiles" },
                                { title: qsTr("Biggest files"), glyph: "file" },
                                { title: qsTr("Duplicates"), glyph: "copy" }
                            ]
                            delegate: AbstractButton {
                                id: tabButton
                                required property var modelData
                                required property int index
                                readonly property bool chosen: win.tab === index
                                objectName: "tab" + index
                                Layout.fillHeight: true
                                implicitWidth: tabRow.implicitWidth + 24
                                focusPolicy: Qt.NoFocus
                                hoverEnabled: true
                                onClicked: win.show(index)
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                background: Item {
                                    Rectangle { anchors.fill: parent; anchors.bottomMargin: 4; radius: Ui.radius; color: tabButton.hovered && !tabButton.chosen ? Ui.raised : "transparent" }
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: theme.accent; visible: tabButton.chosen }
                                }
                                contentItem: Item {
                                    implicitWidth: tabRow.implicitWidth
                                    Row {
                                        id: tabRow
                                        anchors.centerIn: parent
                                        spacing: 8
                                        Glyph { anchors.verticalCenter: parent.verticalCenter; name: tabButton.modelData.glyph; size: 17; tint: tabButton.chosen ? theme.accent : Ui.muted }
                                        Label { anchors.verticalCenter: parent.verticalCenter; text: tabButton.modelData.title; font.pixelSize: 13; font.weight: tabButton.chosen ? Font.DemiBold : Font.Normal; color: tabButton.chosen ? Ui.ink : Ui.muted }
                                    }
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.leftMargin: 16
                            horizontalAlignment: Text.AlignRight
                            text: qsTr("%1 in %2 files, scanned in %3 s").arg(Ui.bytes(backend.summary.bytes || 0)).arg(Ui.number(backend.summary.files || 0))
                                .arg(Math.max(0.1, backend.summary.seconds || 0).toLocaleString(Qt.locale(), 'f', 1))
                            color: Ui.muted
                            font.pixelSize: 12
                            elide: Text.ElideLeft
                        }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Ui.line }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 14
                spacing: 14

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.tab
                    WhyPage {
                        onLocated: id => win.locate(id)
                        onFiltered: (category, age) => { backend.clearFilters(); backend.category = category; backend.age = age; win.tab = Main.Files }
                    }
                    MapPage { id: mapPage; objectName: "mapPage" }
                    FilesPage { onLocated: id => win.locate(id) }
                    DuplicatesPage {}
                }
                DetailsPane {
                    objectName: "details"
                    visible: win.tab === Main.Map || (win.tab !== Main.Why && backend.selectedId >= 0)
                    Layout.preferredWidth: Math.max(250, Math.min(310, win.width * 0.24))
                    Layout.fillHeight: true
                    showsLocate: win.tab !== Main.Map
                    onLocated: id => win.locate(id)
                    onTrashAsked: id => win.askTrash(id)
                }
            }
        }

        // What just happened, with the way back when there is one.
        Rectangle {
            objectName: "toast"
            visible: backend.message !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            width: Math.min(parent.width - 60, toastRow.implicitWidth + 28)
            height: 48
            radius: Ui.radius
            color: Ui.hover
            border.color: Ui.line
            RowLayout {
                id: toastRow
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 10
                spacing: 10
                Label { Layout.fillWidth: true; text: backend.message; font.pixelSize: 13; elide: Text.ElideMiddle; textFormat: Text.PlainText }
                ActionButton { objectName: "undo"; visible: backend.offersUndo; implicitHeight: 30; primary: true; text: qsTr("Undo"); onClicked: backend.undoTrash() }
                ActionButton { implicitHeight: 30; glyph: "close"; hint: qsTr("Dismiss"); onClicked: backend.dismissMessage() }
            }
            Timer {
                // An offer to undo stays until it is answered.
                interval: 6000
                running: backend.message !== "" && !backend.offersUndo
                onTriggered: backend.dismissMessage()
            }
        }
    }

    Popup {
        id: confirm
        objectName: "confirm"
        property var item: ({})
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Panel { color: theme.background }
        Overlay.modal: Rectangle { color: "#a0000000" }
        function accept() { close(); backend.trash(item.nodeId) }

        ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            focus: true
            Keys.onReturnPressed: confirm.accept()
            spacing: 10
            Label { Layout.preferredWidth: 420; text: qsTr("Move this to the trash?"); font.pixelSize: 18; font.weight: Font.Bold; wrapMode: Text.Wrap }
            Label { Layout.preferredWidth: 420; text: confirm.item.path || ""; font.pixelSize: 13; wrapMode: Text.WrapAnywhere; maximumLineCount: 4; elide: Text.ElideRight; textFormat: Text.PlainText }
            Label {
                Layout.preferredWidth: 420
                text: (confirm.item.folder ? qsTr("%Ln files", "", confirm.item.files || 0) + ", " : "") + Ui.bytes(confirm.item.bytes || 0)
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
            Label { Layout.preferredWidth: 420; text: qsTr("It can be put back. The space is freed once the trash is emptied."); color: Ui.muted; font.pixelSize: 13; wrapMode: Text.Wrap }
            RowLayout {
                Layout.topMargin: 8
                Layout.alignment: Qt.AlignRight
                spacing: 8
                ActionButton { text: qsTr("Cancel"); onClicked: confirm.close() }
                ActionButton { objectName: "confirmTrash"; danger: true; glyph: "trash"; text: qsTr("Move to trash"); onClicked: confirm.accept() }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 28
        background: Panel { color: theme.background }
        Overlay.modal: Rectangle { color: "#a0000000" }

        GridLayout {
            columns: 2
            columnSpacing: 44
            rowSpacing: 9
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "1 2 3 4", action: qsTr("Switch between the views") },
                    { keys: "Space", action: qsTr("Open it in the file manager") },
                    { keys: "↑ ↓", action: qsTr("Pick another") },
                    { keys: "T", action: qsTr("Open a terminal there") },
                    { keys: "→  Enter", action: qsTr("Go into the folder") },
                    { keys: "C", action: qsTr("Copy the path") },
                    { keys: "←  Backspace", action: qsTr("Go up a folder") },
                    { keys: "Delete", action: qsTr("Move it to the trash") },
                    { keys: "V", action: qsTr("Tiles or rings") },
                    { keys: "Ctrl+Z", action: qsTr("Put it back from the trash") },
                    { keys: "/", action: qsTr("Find by name") },
                    { keys: "R", action: qsTr("Scan again") },
                    { keys: "S", action: qsTr("Space on disk or file size") },
                    { keys: "O", action: qsTr("Choose a folder to scan") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "H", action: qsTr("Drives and folders") },
                    { keys: "Esc", action: qsTr("Let go, or stop") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 16
                    Label { Layout.preferredWidth: 104; text: modelData.keys; color: theme.accent; font.pixelSize: 13; font.bold: true }
                    Label { Layout.fillWidth: true; text: modelData.action; font.pixelSize: 13 }
                }
            }
        }
    }
}
