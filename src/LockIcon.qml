import QtQuick

// Crisp geometric padlock icon that renders identically across every font setup.
Item {
    id: icon
    property bool locked: true
    property color color: theme.foreground
    property int size: 16

    implicitWidth: size
    implicitHeight: size
    width: size
    height: size

    // Shackle arch
    Rectangle {
        width: Math.round(icon.size * 0.52)
        height: Math.round(icon.size * 0.52)
        radius: width / 2
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.horizontalCenterOffset: icon.locked ? 0 : Math.round(icon.size * 0.14)
        y: icon.locked ? Math.round(icon.size * 0.08) : 0
        color: "transparent"
        border.width: Math.max(1.5, icon.size * 0.12)
        border.color: icon.color
    }

    // Lock body
    Rectangle {
        width: Math.round(icon.size * 0.76)
        height: Math.round(icon.size * 0.52)
        radius: Math.max(2, Math.round(icon.size * 0.14))
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Math.round(icon.size * 0.06)
        color: icon.color
    }
}
