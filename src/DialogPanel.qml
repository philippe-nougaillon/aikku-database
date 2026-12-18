import QtQuick

// Every dialog's panel: follows the Omarchy theme surface and border, and the
// corners Hyprland gives windows (sharp on Omarchy's default).
Rectangle {
    color: theme.light ? Qt.darker(theme.background, 1.03) : Qt.lighter(theme.background, 1.45)
    border.width: 1
    border.color: theme.colors.selection
    radius: theme.radius
}
