import QtQuick
import QtQuick.Templates as T

// ScrollView: our two ScrollBars, and a lane of its own for the vertical
// one. The bar never fades away (see ScrollBar.qml), so drawn over the
// content it would sit on the right end of every field and button of the
// app's editor panels; instead the view keeps a 10 px strip on its right
// (the KDE desktop style did the same). The horizontal bar overlays the
// bottom edge: every app ScrollView pins contentWidth to availableWidth, so
// it never shows there.
//
// The lane is a LITERAL padding, on purpose: a padding bound to anything —
// the bar's visibility, its width, `mirrored`, effectiveScrollBarWidth
// (which is stale anyway) — loops on implicitWidth for an explicit-width
// ScrollView with `contentWidth: availableWidth` (the shape the app uses),
// and a visibility-bound one gets stuck. The gallery keeps that shape
// (probe_scrollExplicit) so ui_style_test's warning check guards it. The
// app has no right-to-left layout, so a right padding is always right.
T.ScrollView {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    rightPadding: 10

    T.ScrollBar.vertical: ScrollBar {
        parent: control
        x: control.mirrored ? 0 : control.width - width
        y: control.topPadding
        height: control.availableHeight
        active: control.T.ScrollBar.horizontal.active

        // The lane is outside the Flickable, so a wheel notch over it would
        // be swallowed (the bar ignores the wheel, the view's own handler
        // never sees it): scroll the view from here. Declared in the bar
        // because a handler in the ScrollView itself would land in the
        // Flickable's content and never fire. Off with the view's own wheel
        // (`wheelEnabled: false` at a site).
        WheelHandler {
            target: null
            enabled: control.wheelEnabled
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (event) => {
                const flick = control.contentItem as Flickable
                if (!flick)
                    return
                const step = event.pixelDelta.y !== 0
                             ? event.pixelDelta.y
                             : event.angleDelta.y / 120 * Application.styleHints.wheelScrollLines * 24
                // Stop where the view itself stops: a ListView's origin
                // moves (rows of different heights) and its margins extend
                // both ends, so [0, contentHeight - height] is wrong there.
                const top = flick.originY - flick.topMargin
                const bottom = Math.max(top, flick.originY + flick.contentHeight
                                             + flick.bottomMargin - flick.height)
                flick.cancelFlick()
                flick.contentY = Math.max(top, Math.min(bottom, flick.contentY - step))
            }
        }
    }

    T.ScrollBar.horizontal: ScrollBar {
        parent: control
        x: control.leftPadding
        y: control.height - height
        width: control.availableWidth
        active: control.T.ScrollBar.vertical.active
    }
}
