import QtQuick
import QtQuick.Controls

// A dialog button following Omarchy's conventions: the window's corners,
// capped small, a bright border on the one with focus, and the accent on the
// primary one.
Button {
    id: control
    property bool primary: false
    property string mnemonic: ""

    leftPadding: 16
    rightPadding: 16
    topPadding: 8
    bottomPadding: 8
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    readonly property string formattedText: {
        const at = mnemonic.length ? text.toLowerCase().indexOf(mnemonic.toLowerCase()) : -1
        return at < 0 ? text : text.slice(0, at) + "<u>" + text.charAt(at) + "</u>" + text.slice(at + 1)
    }

    contentItem: Label {
        text: control.formattedText
        textFormat: Text.StyledText
        color: control.primary ? theme.accentForeground : theme.foreground
        font.pixelSize: 13
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        implicitWidth: 88
        implicitHeight: 34
        radius: Math.min(4, theme.radius)
        color: control.primary
            ? Qt.darker(theme.accent, control.down ? 1.2 : control.hovered ? 1.08 : 1)
            : theme.light
                ? Qt.darker(theme.background, control.down ? 1.18 : control.hovered ? 1.12 : 1.06)
                : Qt.lighter(theme.background, control.down ? 2.4 : control.hovered ? 2.1 : 1.8)
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? theme.foreground
            : control.primary ? Qt.darker(theme.accent, 1.15) : theme.colors.selection
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Shortcut {
        sequences: [control.mnemonic, "Alt+" + control.mnemonic]
        enabled: control.visible && control.mnemonic !== ""
        autoRepeat: false
        onActivated: control.clicked()
    }
}
