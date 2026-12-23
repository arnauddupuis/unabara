import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Bottom-anchored, auto-dismissing toast host.
 *
 * Replaces the informational modal dialogs (export completed, video
 * imported, FFmpeg missing) that used to interrupt the workflow. Errors and
 * anything that needs a decision stay modal — this is for notifications the
 * user may safely ignore.
 *
 * Parent it to Overlay.overlay (so it paints above modal popups and their
 * dim — a startup toast shown alongside a modal dialog would otherwise
 * expire unseen behind it) and give it a high z. It is pointer-transparent
 * everywhere except the toast box itself.
 *
 * Usage:
 *   toast.show(qsTr("Video imported"))
 *   toast.show(qsTr("Export finished"), {
 *       duration: 8000,                      // ms, default 5000
 *       actionText: qsTr("Open folder"),
 *       onAction: function() { ... }         // dismisses after invoking
 *   })
 *
 * Toasts queue: one is shown at a time, the next appears when the current
 * one times out or is dismissed with its close button.
 *
 * It never covers an open MODAL dialog: over one tall enough to reach it
 * (the export dialog on the Video tab, What's New in a small window) it sat
 * on the footer, on OK and Cancel. While its box would overlap such a
 * dialog the toast WAITS — not drawn, its time not running, so it cannot
 * expire unseen — and shows for its full time once the dialog has closed.
 * A dialog it does not reach, and every other popup (menus, lists,
 * tooltips, a dialog that is not modal), leave it where it is.
 */
Item {
    id: root

    property int defaultDuration: 5000

    // FIFO of pending {text, duration, actionText, onAction} entries.
    property var queue: []
    property var current: null

    function show(text, options) {
        var opts = options || {}
        // Reassign rather than push(): mutating a `property var` array in
        // place never fires change notifications, so anything bound to the
        // queue (even just a future debug counter) would silently go stale.
        queue = queue.concat([{
            text: text,
            duration: opts.duration !== undefined ? opts.duration : defaultDuration,
            actionText: opts.actionText !== undefined ? opts.actionText : "",
            onAction: opts.onAction !== undefined ? opts.onAction : null
        }])
        if (!current)
            advance()
    }

    function advance() {
        // Stopped first: when a toast replaces another, the timer restarts
        // for the new one (assigning `current` rebinds the box contents).
        dismissTimer.stop()
        if (queue.length === 0) {
            current = null
            return
        }
        current = queue[0]
        queue = queue.slice(1)
        syncTimer()
    }

    // Would the box cover an open modal dialog? An open popup's item is a
    // child of the overlay, as this host is; the style's Dialog marks its
    // background (Dialog.qml). Only that marker counts: the dim behind a
    // dialog, menus, lists and tooltips are overlay children too.
    readonly property bool blocked: {
        if (!root.current || !root.parent)
            return false
        const left = root.x + toastBox.x
        const top = root.y + toastBox.y
        const siblings = root.parent.children
        for (let i = 0; i < siblings.length; ++i) {
            const popupItem = siblings[i]
            if (popupItem === root || !popupItem.visible)
                continue
            const surface = popupItem.background
            if (!surface || surface.unabaraModalDialog !== true)
                continue
            if (popupItem.x < left + toastBox.width && popupItem.x + popupItem.width > left
                    && popupItem.y < top + toastBox.height && popupItem.y + popupItem.height > top)
                return true
        }
        return false
    }
    onBlockedChanged: syncTimer()

    // The current toast's time runs only while it is on screen; coming back
    // after a wait it gets its full time again.
    function syncTimer() {
        if (root.current && !root.blocked) {
            if (!dismissTimer.running) {
                dismissTimer.interval = root.current.duration
                dismissTimer.restart()
            }
        } else {
            dismissTimer.stop()
        }
    }

    function dismiss() {
        advance()
    }

    Timer {
        id: dismissTimer
        repeat: false
        onTriggered: root.advance()
    }

    Rectangle {
        id: toastBox
        objectName: "toastBox"
        visible: root.current !== null && !root.blocked
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        // As wide as its content, but never wider than 640 px (a long
        // message wraps to a second line instead of running window-wide)
        // nor than the window minus 24 px each side.
        width: Math.min(contentRow.implicitWidth + 24, root.width - 48, 640)
        height: contentRow.implicitHeight + 16
        radius: Theme.radius
        // Panel ground with a Theme.dim edge: the toast usually sits on the
        // timeline pane, which is Theme.panel too, so the edge is what
        // separates it (ctlBorder, the popup family's edge, is too faint
        // there).
        color: Theme.panel
        border.color: Theme.dim
        border.width: 1
        opacity: visible ? 1 : 0

        Behavior on opacity { NumberAnimation { duration: 150 } }

        // Swallow clicks on the toast itself; without this a click on the
        // text falls through to whatever is underneath (timeline seek, a
        // canvas cell). The buttons below sit above this area.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: function(wheel) { wheel.accepted = true }
        }

        RowLayout {
            id: contentRow
            anchors.centerIn: parent
            width: toastBox.width - 24
            spacing: 12

            Label {
                objectName: "toastText"
                Layout.fillWidth: true
                text: root.current ? root.current.text : ""
                // Wrap, not WordWrap: a long file name has no space to
                // break at and would run on under the buttons.
                wrapMode: Text.Wrap
            }

            // Both buttons take focus by Tab only, never by a click. The
            // toast sits in the overlay, above and outside any open modal
            // dialog: a button that took focus on click pulled keyboard
            // focus out of the dialog (Escape stopped closing it and the
            // keyboard reached the window behind), and, with no dialog,
            // committed a value half-typed in a SpinBox.
            Button {
                objectName: "toastAction"
                flat: true
                focusPolicy: Qt.TabFocus
                visible: root.current !== null && root.current.actionText !== ""
                text: root.current ? root.current.actionText : ""
                font.bold: true
                onClicked: {
                    var action = root.current ? root.current.onAction : null
                    root.dismiss()
                    if (action)
                        action()
                }
            }

            ToolButton {
                objectName: "toastClose"
                icon.name: "close"
                Accessible.name: qsTr("Dismiss")
                focusPolicy: Qt.TabFocus
                onClicked: root.dismiss()
            }
        }
    }
}
