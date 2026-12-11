import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Button (approved mockups): 28 px, control fill and border. highlighted =
// primary (accent fill, bold); checked = the accent "on" state of the
// mock's segmented Edit/Render switch; flat = no fill until hovered.
//
// `icon.name` is drawn by OUR icon set (UIconText -> UIcon), never through
// the desktop icon theme; an unknown name draws nothing. The icon takes the
// state's text colour unless the site sets icon.color.
T.Button {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Click focus on every platform (Qt's own default is TabFocus on macOS
    // only): a click on a button then always takes focus from a SpinBox /
    // field being typed into, which commits the typed value BEFORE the
    // button's onClicked reads it.
    focusPolicy: Qt.StrongFocus
    // Zero vertical padding: the content fills the height and puts its text
    // on the shared row baseline (Theme.ctlBaseline).
    verticalPadding: 0
    // Icon-only: as much side room as above and below the icon (square).
    horizontalPadding: control.display === T.AbstractButton.IconOnly || control.text === ""
                       ? Math.max(0, (Theme.ctlHeight - control.icon.width) / 2) : 12
    spacing: 6
    icon.width: 16
    icon.height: 16
    // Primary buttons are bold (a site's own font.bold still wins).
    font.bold: control.highlighted

    readonly property bool accentFill: control.checked || control.highlighted
    // Is this the accept button of a dialog's footer? The footer box says
    // (DialogButtonBox.qml's acceptButton(): one definition); a button that
    // is in no box of ours is not.
    readonly property bool dialogAccept: {
        const box = control.T.DialogButtonBox.buttonBox as DialogButtonBox
        return box !== null && box.acceptButton() === control
    }
    readonly property color textColor: !control.enabled ? Theme.off
                                       : control.accentFill ? Theme.textOnAccent : Theme.text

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
        // Icon-only: square; otherwise a sensible minimum for short labels.
        implicitWidth: control.display === T.AbstractButton.IconOnly || control.text === ""
                       ? Theme.ctlHeight : 64
        implicitHeight: Theme.ctlHeight
        radius: Theme.radius
        color: !control.enabled ? "transparent"
               : control.accentFill ? (control.down ? Theme.accentPressed
                                       : control.hovered ? Theme.accentHover : Theme.accent)
               : control.down ? Theme.ctlPressed
               : control.hovered ? Theme.ctlHover
               : control.flat ? "transparent" : Theme.ctl
        border.width: 1
        border.color: control.visualFocus ? Theme.accent
                      : !control.enabled ? (control.flat ? "transparent" : Theme.border)
                      : control.accentFill ? Theme.accent
                      : control.flat && !control.down && !control.hovered ? "transparent"
                      : Theme.ctlBorder

        // A dialog's accept button — the one a Return presses — has the
        // strong ring (accent, 2 px clear of it): its accent edge is there
        // with or without focus, and the halo is lost against it. Every
        // other button keeps the halo, accent-filled or not: in a row of
        // checked buttons (tab 0's alignment segments) the strong ring ran
        // into the neighbours.
        FocusRing { shown: control.visualFocus; strong: control.dialogAccept }
        // Keyboard focus on an accent fill: the accent edge cannot be seen
        // there (1.00:1), so a 1 px on-accent frame 2 px inside the fill
        // shows it, as on the segmented switch's current segment. Not on a
        // dialog's accept button: its strong ring carries the focus.
        Rectangle {
            objectName: "accentFocusFrame"
            anchors.fill: parent
            anchors.margins: 2
            radius: Math.max(0, parent.radius - anchors.margins)
            color: "transparent"
            border.width: 1
            border.color: Theme.textOnAccent
            visible: control.visualFocus && control.accentFill && control.enabled && !control.dialogAccept
        }
    }
}
