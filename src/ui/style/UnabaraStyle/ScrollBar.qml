import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ScrollBar: a 6 px thumb in a 10 px lane, the interactive sibling of
// ScrollIndicator.qml and drawn the same way — shown whenever its view can
// scroll, with no fade in or out (the style adds no animations: a bar that
// comes and goes is easy to miss, and a long panel should always say there
// is more). Resting thumb ctlBorder; under the mouse or while scrolling
// dim; dragged accent; disabled border. No track.
//
// The 10 px thickness is load-bearing: ClipStrip.qml reserves
// `implicitHeight + 2` below its cards for the horizontal bar, and
// ScrollView.qml reserves a literal 10 px lane for the vertical one.
//
// The control itself is hidden (not just its thumb) when there is nothing
// to scroll, so an empty lane never swallows clicks. AlwaysOn / AlwaysOff
// win either way (the export dialog switches between the two).
T.ScrollBar {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    // Hover look (Qt's default follows the platform's hover hint, which is
    // off under the offscreen platform and in some desktop sessions).
    hoverEnabled: true
    padding: 2
    visible: control.policy === T.ScrollBar.AlwaysOn
             || (control.policy === T.ScrollBar.AsNeeded && control.size < 1.0)
    // Never shorter than it is thick.
    minimumSize: orientation === Qt.Horizontal ? height / width : width / height

    contentItem: Rectangle {
        implicitWidth: 6
        implicitHeight: 6
        radius: 3
        color: !control.enabled ? Theme.border
               : control.pressed ? Theme.accent
               : control.hovered || control.active ? Theme.dim : Theme.ctlBorder
    }
}
