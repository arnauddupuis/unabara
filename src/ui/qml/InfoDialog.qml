import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * The app's message box (import, template and export errors): main.qml
 * sets `title` and `message`, then calls open(). 400 px wide and as tall as
 * its message (no fixed height: a long one ran under OK, a short one
 * floated in the middle of a 200 px box).
 */
Dialog {
    id: messageDialog
    title: ""
    property string message: ""
    modal: true
    standardButtons: Dialog.Ok
    width: 400

    ColumnLayout {
        anchors.fill: parent

        Label {
            text: messageDialog.message
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
    }
}
