import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Frame: a 1 px border box, the same frame as GroupBox.qml without a title.
// Transparent: it sits on whatever ground holds it. (No app site uses a
// Frame today; the gallery does.)
T.Frame {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    padding: 12

    background: Rectangle {
        color: "transparent"
        border.width: 1
        border.color: Theme.border
        radius: Theme.radius
    }
}
