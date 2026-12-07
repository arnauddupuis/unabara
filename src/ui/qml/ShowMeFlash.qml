import QtQuick
import QtQuick.Controls
import UnabaraTheme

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
    border.color: Theme.brand
    border.width: 4
    radius: 4
    z: 1000

    property Item target: null
    // The SidePanel to scroll first so the target is in its view, or null.
    property Item scrollPanel: null

    // True from flash() until the frame is placed (or given up on); where
    // the last frame found the target, and since when (ms) it has been
    // there; when the wait began.
    property bool waiting: false
    property rect lastRect: Qt.rect(0, 0, -1, -1)
    property double restingSince: 0
    property double waitingSince: 0
    // The target counts as settled after this long at one place, and is
    // framed where it is after this long at the latest.
    readonly property int restMs: 60
    readonly property int giveUpMs: 1500

    // The caller has just revealed the target (switched tab, expanded a
    // sidebar or a section), and none of that is laid out yet: a section
    // opened a moment ago is not in its panel's scroll range, a tab never
    // shown before has no size, and a section's content can take several
    // frames to reach its height. So nothing is measured here, nor from
    // Qt.callLater (which runs BEFORE the layout pass): the target is
    // looked at from the window's afterAnimating — the signal a frame emits
    // right after it has polished (laid out) every item — frame after
    // frame, and framed once it has been at the same place for restMs.
    function flash(item, panel) {
        target = item
        scrollPanel = panel ? panel : null
        lastRect = Qt.rect(0, 0, -1, -1)
        waitingSince = Date.now()
        restingSince = waitingSince
        waiting = true
        if (Window.window)
            Window.window.update()      // a frame, even if nothing else asks for one
    }

    Connections {
        target: flashFrame.Window.window
        enabled: flashFrame.waiting
        function onAfterAnimating() {
            var t = Date.now()
            var late = t - flashFrame.waitingSince >= flashFrame.giveUpMs
            if (!flashFrame.target || !flashFrame.target.visible) {
                // Nothing to frame (yet); a target that never shows up is
                // given up on.
                flashFrame.waiting = !late
            } else {
                // The panel is scrolled on every frame: its range grows
                // with the content, and the scroll no longer changes once
                // that has settled.
                if (flashFrame.scrollPanel)
                    flashFrame.scrollPanel.ensureItemVisible(flashFrame.target)
                var pos = flashFrame.target.mapToItem(flashFrame.parent, 0, 0)
                var now = Qt.rect(pos.x, pos.y, flashFrame.target.width, flashFrame.target.height)
                var last = flashFrame.lastRect
                if (now.x !== last.x || now.y !== last.y
                        || now.width !== last.width || now.height !== last.height) {
                    flashFrame.lastRect = now
                    flashFrame.restingSince = t
                }
                if (late || t - flashFrame.restingSince >= flashFrame.restMs) {
                    flashFrame.waiting = false
                    flashFrame.begin(now)
                }
            }
            if (flashFrame.waiting)
                flashFrame.Window.window.update()
        }
    }

    // Place the frame round `rect` (the target, in the overlay's
    // coordinates) and start the pulse.
    function begin(rect) {
        // 3 px outside the target, but never outside the window: a
        // target that reaches the window edge (the sidebar sections do)
        // would otherwise lose that side of its frame.
        var left = Math.max(0, rect.x - 3)
        var top = Math.max(0, rect.y - 3)
        var right = Math.min(flashFrame.parent.width, rect.x + rect.width + 3)
        var bottom = Math.min(flashFrame.parent.height, rect.y + rect.height + 3)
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
