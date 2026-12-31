import QtQuick
import QtQuick.Controls

// What a pane says when it has nothing to list.
Column {
    id: note
    property string glyph: "check"
    property string title
    property string text
    spacing: 10
    width: 380
    Glyph { anchors.horizontalCenter: parent.horizontalCenter; name: note.glyph; size: 40; tint: Ui.muted }
    Label {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: note.title
        font.pixelSize: 17
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
    }
    Label {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: note.text
        color: Ui.muted
        font.pixelSize: 13
        lineHeight: 1.25
        wrapMode: Text.Wrap
    }
}
