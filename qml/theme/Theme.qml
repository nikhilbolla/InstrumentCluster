pragma Singleton
import QtQuick

// Single source of truth for the palette. The UI binds to these roles and
// never hardcodes a color; flipping `dark` restyles the whole cluster.
QtObject {
    property bool dark: true

    // Surfaces
    readonly property color background: dark ? "#0a0e12" : "#e9ecef"
    readonly property color dialFace: dark ? "#11161c" : "#f7f8fa"
    readonly property color bezel: dark ? "#2a323c" : "#c4ccd4"

    // Dial furniture
    readonly property color tick: dark ? "#c9d4df" : "#2f3a44"
    readonly property color track: dark ? "#3a4450" : "#aab4be"
    readonly property color needle: dark ? "#ff4633" : "#e03a2a"
    readonly property color hub: dark ? "#1c232c" : "#d7dde3"

    // Text
    readonly property color textPrimary: dark ? "#e8f0f7" : "#1e272e"
    readonly property color textSecondary: dark ? "#8a98a6" : "#5a6671"

    // Semantic states (telltales and zones reuse these in later stages)
    readonly property color ok: dark ? "#2ecc71" : "#1e9e54"
    readonly property color warning: dark ? "#ffb300" : "#c98c00"
    readonly property color danger: dark ? "#e5484d" : "#c73a3f"
    readonly property color accent: dark ? "#4cc2ff" : "#0077c8"
}
