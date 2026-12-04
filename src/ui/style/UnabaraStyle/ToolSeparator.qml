import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ToolSeparator (approved mockups, mock.css `.vsep`): a 1 x 22 px border
// line with 6 px on either side; 28 px tall in all, the height of a row of
// controls. Horizontal: the same, transposed.
T.ToolSeparator {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    horizontalPadding: control.vertical ? 6 : 3
    verticalPadding: control.vertical ? 3 : 6

    contentItem: Rectangle {
        implicitWidth: control.vertical ? 1 : 22
        implicitHeight: control.vertical ? 22 : 1
        color: Theme.border
    }
}
