import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ToolButton (approved mockups): flat until hovered, pressed or
// checked. Text and/or an icon from OUR set (see Button.qml); icon-only at
// small sizes (the timeline's TimelineButton: padding 4, 16 px icon).
T.ToolButton {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Same click-focus rule as Button: a click commits a SpinBox / field
    // being typed into before onClicked runs, on every platform.
    focusPolicy: Qt.StrongFocus
    padding: 6
    horizontalPadding: control.text !== "" && control.display !== T.AbstractButton.IconOnly ? 10 : padding
    spacing: 7
    icon.width: 16
    icon.height: 16

    readonly property color textColor: !control.enabled ? Theme.off
                                       : control.checked ? Theme.textOnAccent : Theme.text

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
    }

    background: Rectangle {
        implicitWidth: Theme.ctlHeight
        implicitHeight: Theme.ctlHeight
        radius: Theme.radius
        color: !control.enabled ? "transparent"
               : control.checked ? (control.down ? Theme.accentPressed
                                    : control.hovered ? Theme.accentHover : Theme.accent)
               : control.down ? Theme.ctlPressed
               : control.hovered ? Theme.ctlHover : "transparent"
        border.width: control.visualFocus ? 1 : 0
        border.color: Theme.accent

        FocusRing { shown: control.visualFocus }
    }
}
