import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(520, parent.width - 64)
        spacing: 0

        Item {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 72
            implicitHeight: 72
            Glyph { anchors.centerIn: parent; name: "disk"; size: 34; tint: theme.accent }
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "transparent"
                border.width: 2
                border.color: Ui.line
            }
            Item {
                anchors.fill: parent
                Rectangle { width: 10; height: 10; radius: 5; color: theme.accent; anchors.horizontalCenter: parent.horizontalCenter; y: -4 }
                RotationAnimator on rotation { from: 0; to: 360; duration: 1400; loops: Animation.Infinite; running: backend.state === "scanning" }
            }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 26
            text: Ui.bytes(backend.scannedBytes)
            font.pixelSize: 48
            font.weight: Font.Bold
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("in %1 files so far").arg(Ui.number(backend.scannedFiles))
            color: Ui.muted
            font.pixelSize: 14
        }
        Meter {
            visible: backend.scanProgress >= 0
            Layout.fillWidth: true
            Layout.topMargin: 26
            value: backend.scanProgress
        }
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 16
            horizontalAlignment: Text.AlignHCenter
            text: backend.scanPath
            elide: Text.ElideMiddle
            color: Ui.muted
            font.pixelSize: 12
            textFormat: Text.PlainText
        }
        ActionButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 26
            glyph: "close"
            text: qsTr("Stop")
            onClicked: backend.stop()
        }
    }
}
