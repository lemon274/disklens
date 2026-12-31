import QtQuick

Item {
    id: glyph
    property string name
    property color tint: Ui.ink
    property int size: 18
    property alias mirror: picture.mirror

    implicitWidth: size
    implicitHeight: size

    Image {
        id: picture
        width: glyph.size
        height: glyph.size
        sourceSize: Qt.size(glyph.size * Screen.devicePixelRatio, glyph.size * Screen.devicePixelRatio)
        source: glyph.name === "" ? "" : "image://icon/" + glyph.name + "/"
            + encodeURIComponent(glyph.tint.toString().replace(/^#..(......)$/, "#$1"))
    }
}
