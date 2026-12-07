import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * The app's message box (import, template and export errors): main.qml
 * sets `title` and `message`, then calls open().
 */
Dialog {
    id: messageDialog
    title: ""
    property string message: ""
    modal: true
    standardButtons: Dialog.Ok
    width: 400
    height: 200

    ColumnLayout {
        anchors.fill: parent

        Label {
            text: messageDialog.message
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
    }
}
