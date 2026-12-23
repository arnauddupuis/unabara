import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

// The editor sidebar of a tab (Overlay Editor on tab 0, Profile Editor on
// tab 1), as one component: a SplitView pane on the panel colour with a
// title bar that collapses it to a 40 px strip, and a vertical ScrollView
// holding the editor.
//
//     SidePanel {
//         id: overlayEditorPanel
//         title: qsTr("Overlay Editor")
//         showTip: qsTr("Show the overlay editor")
//         hideTip: qsTr("Hide the overlay editor")
//         initialWidth: 420
//         minimumExpandedWidth: 300
//         OverlayEditor { width: overlayEditorPanel.availableWidth; ... }
//     }
//
// Look (approved mock, mock.css .side / .side-h): no frame of its own —
// the SplitView handle is the single 1 px rule between canvas and sidebar;
// a 42 px title bar (its 1 px Theme.border rule included) with the title
// in the heading role at Theme.titlePx, 14 px in; a 16 px chevron 12 px
// from the right end, pointing right (hide) or, turned round, left (show):
// the collapsed strip shows it alone at the same place, so collapsing and
// expanding are the same pointer position. The scroll view has no margins
// and no scroll-bar lane (rightPadding 0): section bands reach the panel's
// edge and the bar lies over the sections' 14 px body padding.
//
// The WHOLE title bar is the collapse control, a bare MouseArea as before:
// not a tab stop, and a click takes no focus (a value half-typed in a
// SpinBox of the panel is neither committed nor lost by a collapse).
Rectangle {
    id: panel

    property string title: ""
    // Title-bar tooltips: while collapsed / while expanded.
    property string showTip: ""
    property string hideTip: ""
    // First-run width, and the narrowest the user may drag the panel to.
    // initialWidth is a constant at every site: the collapse handler below
    // replaces the preferredWidth binding with the widths it saves.
    property real initialWidth: 400
    property real minimumExpandedWidth: 280

    property bool collapsed: false
    readonly property int collapsedWidth: 40
    property real expandedWidth: initialWidth

    // What the content sizes itself with (its `width:`).
    readonly property alias availableWidth: scroll.availableWidth
    // The content: one item (the editor), whose implicitHeight is the
    // scrolled height.
    default property alias contentData: holder.data

    // Scroll a control of the content into view (What's New "Show me"
    // targets can sit below the fold).
    function ensureItemVisible(item) {
        var flickable = scroll.contentItem as Flickable
        if (!flickable)
            return
        var y = item.mapToItem(holder, 0, 0).y
        flickable.contentY = Math.max(0, Math.min(
            y - 8, flickable.contentHeight - flickable.height))
    }

    // Keyboard focus that lands on a control outside the view (Tab and
    // Shift+Tab walk every control of the content, also the ones scrolled
    // away) scrolls just far enough to show it, 8 px clear of the edge.
    // Only the keyboard's focus: a click lands on a control that is in view
    // already, and moving the content under the pointer during a press would
    // be a fault of its own.
    function followKeyboardFocus(item) {
        var flickable = scroll.contentItem as Flickable
        if (!flickable || panel.collapsed)
            return
        // The control holding the focus: the item itself, or the control it
        // belongs to (the active focus item of a SpinBox is its text field;
        // the focus reason is the control's).
        var control = null
        for (var p = item; p && p !== holder; p = p.parent) {
            if (!control && p.focusReason !== undefined)
                control = p
        }
        if (!p || !control)
            return      // not in this panel, or nothing that tells how it got the focus
        if (control.focusReason !== Qt.TabFocusReason && control.focusReason !== Qt.BacktabFocusReason)
            return
        var top = control.mapToItem(holder, 0, 0).y
        var bottom = top + control.height
        var last = Math.max(0, flickable.contentHeight - flickable.height)
        if (top - 8 < flickable.contentY)
            flickable.contentY = Math.max(0, top - 8)
        else if (bottom + 8 > flickable.contentY + flickable.height)
            flickable.contentY = Math.min(last, bottom + 8 - flickable.height)
    }

    Connections {
        target: panel.Window.window
        function onActiveFocusItemChanged() {
            panel.followKeyboardFocus(panel.Window.window.activeFocusItem)
        }
    }

    SplitView.preferredWidth: initialWidth
    SplitView.minimumWidth: collapsed ? collapsedWidth : minimumExpandedWidth
    SplitView.maximumWidth: collapsed ? collapsedWidth : Infinity
    color: Theme.panel

    onCollapsedChanged: {
        // SplitView writes preferredWidth when the user drags the handle,
        // so restore it imperatively.
        if (collapsed) {
            expandedWidth = width
            panel.SplitView.preferredWidth = collapsedWidth
        } else {
            panel.SplitView.preferredWidth = expandedWidth
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // The title bar: the whole bar collapses / expands the panel.
        Item {
            id: titleBar
            objectName: "sidePanelTitleBar"
            Layout.fillWidth: true
            Layout.preferredHeight: 42

            Rectangle {
                objectName: "sidePanelTitleGround"
                anchors.fill: parent
                color: titleMouse.containsMouse ? Theme.ctlHover : Theme.panel
            }

            Text {
                objectName: "sidePanelTitle"
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.right: chevron.left
                anchors.rightMargin: 8
                // Centred in the bar above its rule, on a whole pixel.
                y: Math.round((parent.height - 1 - height) / 2)
                visible: !panel.collapsed
                text: panel.title
                color: Theme.text
                font.family: Theme.headFamily
                font.pixelSize: Theme.titlePx
                font.weight: Theme.headWeightOn
                font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
                font.letterSpacing: Theme.headSpacing
                elide: Text.ElideRight
            }

            UIcon {
                id: chevron
                objectName: "sidePanelChevron"
                anchors.right: parent.right
                anchors.rightMargin: 12
                y: Math.round((parent.height - 1 - height) / 2)
                name: "chevron-right"
                size: 16
                // Right = hide the panel; turned round = show it again.
                rotation: panel.collapsed ? 180 : 0
                color: titleMouse.containsMouse ? Theme.text : Theme.dim
            }

            // The bar's rule.
            Rectangle {
                objectName: "sidePanelTitleRule"
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.border
            }

            MouseArea {
                id: titleMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: panel.collapsed = !panel.collapsed
            }

            ToolTip.visible: titleMouse.containsMouse
            ToolTip.delay: 500
            ToolTip.text: panel.collapsed ? panel.showTip : panel.hideTip
        }

        ScrollView {
            id: scroll
            objectName: "sidePanelScroll"
            visible: !panel.collapsed
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            // A literal, not the style's 10 px lane: the section bands reach
            // the panel's edge, the bar lies over their body padding.
            rightPadding: 0
            contentWidth: availableWidth
            contentHeight: holder.children.length > 0 ? holder.children[0].implicitHeight : 0

            Item {
                id: holder
                width: scroll.availableWidth
                height: scroll.contentHeight
            }
        }

        // Keeps the title bar pinned to the top while the ScrollView is
        // hidden (a lone layout child gets vertically centered otherwise).
        Item {
            visible: panel.collapsed
            Layout.fillHeight: true
        }
    }
}
