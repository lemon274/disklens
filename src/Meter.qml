import QtQuick

// How much of a whole: a bar on a quiet track.
Rectangle {
    id: meter
    property real value: 0
    property color fill: theme.accent
    implicitHeight: 6
    radius: Math.min(height / 2, Ui.small)
    color: Ui.track

    Rectangle {
        // Anchored, so that it grows from the right in Arabic.
        anchors.left: parent.left
        height: parent.height
        width: meter.value > 0 ? Math.max(2, parent.width * Math.min(1, meter.value)) : 0
        radius: parent.radius
        color: meter.fill
        Behavior on width { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    }
}
