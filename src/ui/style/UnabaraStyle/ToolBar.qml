import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ToolBar (approved mockups, mock.css `.tb`): 46 px, panel ground, 12 px
// side padding, and a 1 px border rule along the edge facing the content —
// the bottom of a header, the top of a footer. A site's content
// (`RowLayout { anchors.fill: parent }`) fills the 45 px above the rule,
// so a 28 px button sits centred in it.
T.ToolBar {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    horizontalPadding: 12
    topPadding: control.position === T.ToolBar.Footer ? 1 : 0
    bottomPadding: control.position === T.ToolBar.Footer ? 0 : 1

    background: Rectangle {
        implicitHeight: 46
        color: Theme.panel

        Rectangle {
            objectName: "rule"
            width: parent.width
            height: 1
            y: control.position === T.ToolBar.Footer ? 0 : parent.height - 1
            color: Theme.border
        }
    }
}
