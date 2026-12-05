import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ItemDelegate: one 28 px list row (the open ComboBox list is made of
// them). Highlighted = accent fill + textOnAccent, so the row under the
// keyboard/mouse in an open combo is always readable.
T.ItemDelegate {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    hoverEnabled: true
    verticalPadding: 0
    horizontalPadding: 10
    spacing: 8
    icon.width: 16
    icon.height: 16

    readonly property color textColor: !control.enabled ? Theme.off
                                       : control.highlighted ? Theme.textOnAccent : Theme.text

    contentItem: UIconText {
        iconName: control.icon.name
        iconSize: Math.min(control.icon.width, control.icon.height)
        iconColor: control.icon.color.a > 0 ? control.icon.color : control.textColor
        text: control.text
        font: control.font
        color: control.textColor
        display: control.display
        spacing: control.spacing
        mirrored: control.mirrored
        horizontalAlignment: Qt.AlignLeft
    }

    background: Rectangle {
        implicitWidth: 100
        implicitHeight: Theme.ctlHeight
        color: !control.enabled ? "transparent"
               : control.highlighted ? (control.down ? Theme.accentPressed : Theme.accent)
               : control.down ? Theme.ctlPressed
               : control.hovered ? Theme.ctlHover : "transparent"
        // Keyboard focus outside a list (a list drives `highlighted`).
        border.width: control.visualFocus && !control.highlighted ? 1 : 0
        border.color: Theme.accent
    }
}
