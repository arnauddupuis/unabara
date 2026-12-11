import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// MenuSeparator: a 1 px rule in the border colour, 4 px of room above and
// below (9 px). Its width never widens a menu (the rows' minimum is 160).
T.MenuSeparator {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    horizontalPadding: 0
    verticalPadding: 4

    contentItem: Rectangle {
        implicitWidth: 160
        implicitHeight: 1
        color: Theme.border
    }
}
