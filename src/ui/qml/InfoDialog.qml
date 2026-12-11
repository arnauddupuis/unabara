import QtQuick
import QtQuick.Controls

/**
 * The app's message box (import, template and export errors): main.qml
 * sets `title` and `message`, then calls open(). 400 px wide and as tall as
 * its message (no fixed height: a long one ran under OK, a short one
 * floated in the middle of a 200 px box) — as far as the window goes: a
 * message too long for it scrolls, in a box that stays 20 px clear of the
 * window's top and bottom (Qt alone squeezes the box to the window's very
 * edges and lets the text run under OK).
 */
Dialog {
    id: messageDialog
    title: ""
    property string message: ""
    modal: true
    standardButtons: Dialog.Ok
    width: 400
    height: Math.min(implicitHeight, parent ? Math.max(0, parent.height - 40) : implicitHeight)

    // Every message starts at its first line.
    onAboutToShow: scroller.contentY = 0

    // One content item (the dialog sizes itself to it: the whole message),
    // holding the text's view and, beside it, the scroll bar.
    Item {
        anchors.fill: parent
        implicitHeight: messageText.implicitHeight

        Flickable {
            id: scroller
            anchors.fill: parent
            contentHeight: messageText.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            // In the dialog's side padding, beside the text: the message
            // keeps its full width (and its line breaks) whether it scrolls
            // or not.
            ScrollBar.vertical: ScrollBar {
                parent: scroller.parent
                x: scroller.width + 1
                height: scroller.height
            }

            Label {
                id: messageText
                text: messageDialog.message
                width: scroller.width
                wrapMode: Text.Wrap
            }
        }
    }
}
