import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Progress of an image-sequence export: main.qml opens it, feeds `value`
 * (0-100), binds `remainingText` to the exporter's and closes it; its
 * Cancel (onRejected, in main.qml) stops the exporter. Escape and a click
 * outside do nothing (NoAutoClose).
 */
Dialog {
    id: exportProgressDialog
    title: qsTr("Exporting Images")
    modal: true
    closePolicy: Popup.NoAutoClose
    standardButtons: Dialog.Cancel
    width: 400
    // No explicit height: as tall as its content (the progress line, the
    // bar and the remaining time), as the video-export progress is.
    
    property int value: 0
    // The remaining-time line, as the exporter words it (ImageExporter's
    // remainingText): "estimating" at first, an estimate from 5 % on.
    property string remainingText: ""
    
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

        // It holds its place while its text is empty (a Label is one line
        // high without text): the dialog keeps its height.
        Label {
            objectName: "remainingLabel"
            text: exportProgressDialog.remainingText
            color: Theme.dim
            Layout.alignment: Qt.AlignHCenter
        }
    }
}
