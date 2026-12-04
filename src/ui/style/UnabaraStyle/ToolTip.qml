import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ToolTip: the popup-family surface (panel, control edge, radius) holding
// body text, above its item and centred on it, at most 320 px wide (a
// sentence-long tip wraps instead of running across the window).
//
// The app uses the ATTACHED form almost everywhere (ToolTip.text /
// .visible / .delay): Qt creates ONE shared instance per engine from
// `import QtQuick.Controls; ToolTip {}`, i.e. from this file. That instance
// takes delay and timeout from each site on every show, so this file sets
// NEITHER: a value here would never reach the attached uses, and would only
// delay an explicit open() (the gallery's).
//
// It never takes focus (a SpinBox value half-typed elsewhere commits on
// focus loss), and it opens as an item of the window on every OS.
T.ToolTip {
    id: control

    readonly property bool unabaraStyled: true

    // Above the item, centred on it. Required: the attached form makes the
    // hovered item the parent, and without a position the tip would sit on
    // top of that item (and flicker as it steals the hover).
    x: parent ? Math.round((parent.width - implicitWidth) / 2) : 0
    y: -implicitHeight - 3

    // The Qt 6.8 formula (see Dialog.qml).
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    // Kept 6 px inside the window.
    margins: 6
    verticalPadding: 5
    horizontalPadding: 8
    // The width cap: the text wraps at 320 px (its natural width below that).
    contentWidth: Math.min(Math.ceil(contentItem.implicitWidth), 320)

    popupType: T.Popup.Item
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
                 | T.Popup.CloseOnReleaseOutsideParent

    contentItem: Text {
        text: control.text
        font: control.font
        wrapMode: Text.Wrap
        color: Theme.text
    }

    background: Rectangle {
        color: Theme.panel
        border.width: 1
        border.color: Theme.ctlBorder
        radius: Theme.radius
    }
}
