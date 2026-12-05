import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ScrollIndicator (the combo list's): a thin bar, shown whenever the view
// can scroll — no fade in/out (the style adds no animations), and a long
// list such as the font combo always tells that there is more.
T.ScrollIndicator {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 2

    contentItem: Rectangle {
        implicitWidth: 4
        implicitHeight: 4
        radius: 2
        color: control.active ? Theme.dim : Theme.ctlBorder
        visible: control.size < 1.0
    }
}
