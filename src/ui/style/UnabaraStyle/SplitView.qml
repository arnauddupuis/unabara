pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// SplitView (approved mockups: the 1 px pane dividers, mock.css `.side`
// border-left and `.tl` border-top): the handle is a 1 px border line,
// dim under the mouse and accent while dragged. A 1 px line cannot be
// grabbed, so its containmentMask reaches 4 px to either side: the handle
// hovers and drags from a 9 px zone while drawing 1 px.
T.SplitView {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    // Without it the handle never reports hover (SplitHandle.hovered
    // follows the SplitView's hoverEnabled, whose default follows the
    // platform's hover hint — off under the offscreen platform).
    hoverEnabled: true

    handle: Rectangle {
        id: handle

        readonly property bool horizontal: control.orientation === Qt.Horizontal

        implicitWidth: handle.horizontal ? 1 : control.width
        implicitHeight: handle.horizontal ? control.height : 1
        color: T.SplitHandle.pressed ? Theme.accent
               : T.SplitHandle.hovered ? Theme.dim : Theme.border

        containmentMask: Item {
            x: handle.horizontal ? -4 : 0
            y: handle.horizontal ? 0 : -4
            width: handle.horizontal ? 9 : handle.width
            height: handle.horizontal ? handle.height : 9
        }
    }
}
