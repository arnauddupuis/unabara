import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// MenuItem: a 28 px row like the combo list's (ItemDelegate.qml). The row
// under the mouse or the keyboard (`highlighted`, driven by the Menu) is
// accent + textOnAccent, darker while pressed; a disabled row is dimmed and
// never highlighted. A checkable row gets room for the "check" glyph on
// the left, a submenu row room for the "chevron-right" arrow on the right,
// so neither is drawn over the text. Icons come from OUR set (UIconText).
T.MenuItem {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    // The Menu highlights the row under the mouse only if the row hovers.
    hoverEnabled: true
    verticalPadding: 0
    spacing: 8
    icon.width: 16
    icon.height: 16

    // Room for the check glyph / the submenu arrow, through the paddings.
    readonly property real indicatorRoom: control.checkable ? 16 + control.spacing : 0
    readonly property real arrowRoom: control.subMenu ? 16 + control.spacing : 0
    leftPadding: 10 + (control.mirrored ? arrowRoom : indicatorRoom)
    rightPadding: 10 + (control.mirrored ? indicatorRoom : arrowRoom)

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
        horizontalAlignment: control.mirrored ? Qt.AlignRight : Qt.AlignLeft
    }

    indicator: UIcon {
        x: control.mirrored ? control.width - width - 10 : 10
        y: Math.round((control.height - height) / 2)
        visible: control.checkable && control.checked
        name: "check"
        size: 16
        color: control.textColor
    }

    arrow: UIcon {
        x: control.mirrored ? 10 : control.width - width - 10
        y: Math.round((control.height - height) / 2)
        visible: control.subMenu !== null
        name: "chevron-right"
        // Right-to-left: the submenu opens on the left, the arrow points there.
        rotation: control.mirrored ? 180 : 0
        size: 16
        color: control.textColor
    }

    background: Rectangle {
        implicitWidth: 160
        implicitHeight: Theme.ctlHeight
        color: !control.enabled || !control.highlighted ? "transparent"
               : control.down ? Theme.accentPressed : Theme.accent
    }
}
