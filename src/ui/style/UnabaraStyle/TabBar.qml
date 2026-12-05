import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// TabBar (approved mockups, mock.css `.tabs`): 38 px, panel ground, a 1 px
// border rule along the edge facing the content (bottom; top in a footer),
// tabs packed from a 12 px side padding, 2 px apart. The height is fixed in
// every look (Orbitron 11 px and DejaVu 13 px differ in line height): a
// look switch moves nothing.
//
// Tabs are laid out by T.TabBar: a tab with a `width:` keeps it, the
// others share the bar equally (main.qml gives its tabs their content
// width). Overflowing tabs flick sideways, clipped to the padding.
//
// The mouse wheel never switches tabs (Qt's own default, stated here
// because it is a decision — see ComboBox.qml): a notch over the bar is left
// to whatever contains it.
T.TabBar {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    wheelEnabled: false
    spacing: 2
    horizontalPadding: 12
    // The rule's 1 px is outside the tabs, so the underline sits ON it.
    topPadding: control.position === T.TabBar.Footer ? 1 : 0
    bottomPadding: control.position === T.TabBar.Footer ? 0 : 1

    contentItem: ListView {
        model: control.contentModel
        currentIndex: control.currentIndex

        spacing: control.spacing
        orientation: ListView.Horizontal
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.AutoFlickIfNeeded
        snapMode: ListView.SnapToItem
        clip: true

        highlightMoveDuration: 0
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: 40
        preferredHighlightEnd: width - 40
    }

    background: Rectangle {
        implicitHeight: 38
        color: Theme.panel

        Rectangle {
            objectName: "rule"
            width: parent.width
            height: 1
            y: control.position === T.TabBar.Footer ? 0 : parent.height - 1
            color: Theme.border
        }
    }
}
