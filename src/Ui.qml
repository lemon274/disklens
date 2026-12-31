pragma Singleton
import QtQuick

// The shades in between the theme's few colors, so that every surface and
// every quiet label in the app comes from the same place.
QtObject {
    readonly property color surface: mix(theme.background, theme.foreground, 0.045)
    readonly property color raised: mix(theme.background, theme.foreground, 0.09)
    readonly property color hover: mix(theme.background, theme.foreground, 0.13)
    readonly property color line: mix(theme.background, theme.foreground, 0.15)
    readonly property color track: mix(theme.background, theme.foreground, 0.12)
    readonly property color ink: theme.foreground
    readonly property color muted: mix(theme.foreground, theme.background, 0.3)
    readonly property color picked: mix(theme.background, theme.accent, 0.2)

    readonly property color good: theme.light ? "#0a8a1d" : "#0aac23"
    readonly property color warning: "#fbb315"
    readonly property color critical: theme.light ? "#dc3c3d" : "#eb6263"

    readonly property int radius: theme.radius
    readonly property int small: Math.min(4, theme.radius)

    function mix(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1)
    }
    function category(index) { return backend.categoryColor(index, theme.light) }
    function categoryIcon(index) {
        return ["video", "archive", "code", "document", "image", "package", "music", "database", "file"][index] || "file"
    }
    // White or near-black, whichever stands out more on a fill.
    function inkOn(fill) {
        const linear = c => c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4)
        return 0.2126 * linear(fill.r) + 0.7152 * linear(fill.g) + 0.0722 * linear(fill.b) > 0.18 ? "#0b0b0b" : "#ffffff"
    }
    // Reading translator.language makes a binding follow a language switch.
    function bytes(value) { return translator.language ? backend.bytes(value) : "" }
    function percent(value) { return translator.language ? backend.percent(value) : "" }
    function ago(value) { return translator.language ? backend.ago(value) : "" }
    function number(value) { return translator.language ? Number(value).toLocaleString(Qt.locale(), 'f', 0) : "" }
}
