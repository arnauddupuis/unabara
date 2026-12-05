import QtQuick
import QtQuick.Controls

// The What's New "Show me" highlight: a blue frame pulsing slowly twice
// over ~2 seconds around a target item, then gone. It lives in the window's
// overlay layer (not the content item) so it can also frame toolbar
// targets — the header stacks above regular content children.
//
//     ShowMeFlash { id: showMeFlash }
//     ...
//     contentTabs.currentIndex = 1
//     showMeFlash.flash(profileEditorPanel)
//     // a control inside a sidebar: scrolled into the panel's view first
//     showMeFlash.flash(item, overlayEditorPanel)
Rectangle {
    id: flashFrame
    parent: Overlay.overlay
    visible: false
    opacity: 0
    color: "transparent"
    border.color: "#3498db"
    border.width: 4
    radius: 4
    z: 1000

    property Item target: null
    // The SidePanel to scroll first so the target is in its view, or null.
    property Item scrollPanel: null

    // Set by flash(), cleared when the frame is placed.
    property bool waiting: false

    // The caller has just revealed the target (switched tab, expanded a
    // sidebar or a section), and none of that is laid out yet: a section
    // opened a moment ago is not in its panel's scroll range, a tab never
    // shown before has no size. So nothing is measured here, nor from
    // Qt.callLater (which runs BEFORE the layout pass): the frame is placed
    // from the window's next afterAnimating, the signal a frame emits right
    // after it has polished (laid out) every item.
    function flash(item, panel) {
        target = item
        scrollPanel = panel ? panel : null
        waiting = true
        if (Window.window)
            Window.window.update()      // a frame, even if nothing else asks for one
    }

    Connections {
        target: flashFrame.Window.window
        enabled: flashFrame.waiting
        function onAfterAnimating() {
            flashFrame.waiting = false
            flashFrame.begin()
        }
    }

    function begin() {
        if (!target || !target.visible)
            return
        if (scrollPanel)
            scrollPanel.ensureItemVisible(target)
        // 3 px outside the target, but never outside the window: a
        // target that reaches the window edge (the sidebar sections do)
        // would otherwise lose that side of its frame.
        var pos = target.mapToItem(flashFrame.parent, 0, 0)
        var left = Math.max(0, pos.x - 3)
        var top = Math.max(0, pos.y - 3)
        var right = Math.min(flashFrame.parent.width, pos.x + target.width + 3)
        var bottom = Math.min(flashFrame.parent.height, pos.y + target.height + 3)
        // A target wholly outside the window has nothing to frame.
        if (right <= left || bottom <= top)
            return
        x = left
        y = top
        width = right - left
        height = bottom - top
        visible = true
        flashAnimation.restart()
    }

    SequentialAnimation {
        id: flashAnimation
        loops: 2

        NumberAnimation {
            target: flashFrame
            property: "opacity"
            from: 0.0; to: 1.0
            duration: 500
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: flashFrame
            property: "opacity"
            from: 1.0; to: 0.0
            duration: 500
            easing.type: Easing.InOutQuad
        }

        onFinished: flashFrame.visible = false
    }
}
