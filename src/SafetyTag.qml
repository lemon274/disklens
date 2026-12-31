import QtQuick
import QtQuick.Controls

// Whether something can go, in an icon and words as well as a color.
Row {
    id: tag
    property int safety: 1
    spacing: 6
    Glyph {
        anchors.verticalCenter: parent.verticalCenter
        size: 15
        name: ["check", "alert", "shield"][tag.safety]
        tint: [Ui.good, theme.light ? "#a86b00" : Ui.warning, Ui.muted][tag.safety]
    }
    Label {
        anchors.verticalCenter: parent.verticalCenter
        font.pixelSize: 12
        font.weight: Font.Medium
        text: [qsTr("Safe to clear"), qsTr("Check first"), qsTr("Better kept")][tag.safety]
    }
}
