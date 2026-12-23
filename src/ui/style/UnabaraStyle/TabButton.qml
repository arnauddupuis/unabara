import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// TabButton (approved mockups, mock.css `.tab`): no fill in any state; the
// text is in the heading type role (Orbitron uppercase in the Unabara
// look), dim when not selected, Theme.text under the mouse, Theme.tabOn
// when selected, with a 2 px accent underline sitting on the bar's 1 px
// rule (TabBar.qml). Keyboard focus = an inset accent frame and halo.
//
// Content width: the 14 px side padding around the text. A tab does not
// change width when it becomes current, although the plain looks set the
// selected title bold: the tab reserves the bold width while not selected
// (measured by two hidden Texts — TextMetrics' advance left 1 px).
// T.TabBar still gives every tab WITHOUT a `width:` an equal share of the
// bar; main.qml's tabs set `width: implicitWidth` to pack left as drawn.
T.TabButton {
    id: control

    readonly property bool unabaraStyled: true

    // Width the selected (heavier) weight needs beyond the current one.
    readonly property real boldReserve: control.checked || control.display === T.AbstractButton.IconOnly
                                        ? 0 : Math.max(0, selectedText.implicitWidth - restText.implicitWidth)

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding + boldReserve)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Click focus on every platform (Qt's default is TabFocus on macOS): a
    // typed SpinBox value commits on focus loss, so clicking a tab commits
    // it BEFORE the tab switch runs its handlers. See Button.qml.
    focusPolicy: Qt.StrongFocus
    verticalPadding: 0
    horizontalPadding: 14
    spacing: 6
    icon.width: 16
    icon.height: 16

    // The heading role. A tab is a leaf control: a site's own font.* wins.
    font.family: Theme.headFamily
    font.pixelSize: Theme.headPx
    font.weight: control.checked ? Theme.headWeightOn : Theme.headWeight
    font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
    font.letterSpacing: Theme.headSpacing

    readonly property bool footer: control.T.TabBar.position === T.TabBar.Footer
    readonly property color textColor: !control.enabled ? Theme.off
                                       : control.checked ? Theme.tabOn
                                       : control.hovered || control.down ? Theme.text : Theme.dim

    Text {
        id: selectedText
        visible: false
        text: control.text
        font.family: control.font.family
        font.pixelSize: control.font.pixelSize
        font.weight: Theme.headWeightOn
        font.capitalization: control.font.capitalization
        font.letterSpacing: control.font.letterSpacing
    }
    Text {
        id: restText
        visible: false
        text: control.text
        font.family: control.font.family
        font.pixelSize: control.font.pixelSize
        font.weight: Theme.headWeight
        font.capitalization: control.font.capitalization
        font.letterSpacing: control.font.letterSpacing
    }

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

    background: Item {
        // 37 px: the 38 px bar minus its 1 px rule.
        implicitHeight: 37

        Rectangle {
            objectName: "underline"
            width: parent.width
            height: 2
            y: control.footer ? 0 : parent.height - 2
            color: Theme.accent
            visible: control.checked && control.enabled
        }
        // Inset so the 2 px halo stays inside the tab, clear of the
        // underline, the bar's rule and the neighbouring tabs.
        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 3
            anchors.rightMargin: 3
            anchors.topMargin: control.footer ? 5 : 3
            anchors.bottomMargin: control.footer ? 3 : 5
            radius: Theme.radius
            color: "transparent"
            visible: control.visualFocus
            border.width: 1
            border.color: Theme.accent

            FocusRing { shown: control.visualFocus }
        }
    }
}
