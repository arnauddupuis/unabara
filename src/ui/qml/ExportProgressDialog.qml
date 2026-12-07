import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * Progress of an image-sequence export: main.qml opens it, feeds `value`
 * (0-100) and closes it; its Cancel (onRejected, in main.qml) stops the
 * exporter. Escape and a click outside do nothing (NoAutoClose).
 */
Dialog {
    id: exportProgressDialog
    title: qsTr("Exporting Images")
    modal: true
    closePolicy: Popup.NoAutoClose
    standardButtons: Dialog.Cancel
    width: 400
    // No explicit height: as tall as its content (the progress line and
    // the bar), as the video-export progress is.
    
    property int value: 0
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 20
        
        Label {
            text: qsTr("Generating overlay images...")
            Layout.fillWidth: true
        }
        
        ProgressBar {
            value: exportProgressDialog.value / 100
            Layout.fillWidth: true
        }
    }
}
