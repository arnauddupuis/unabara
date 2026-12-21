import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Progress of a video export: main.qml opens it, feeds `value` (0-100) and
 * `statusText`, binds `remainingText` to the exporter's and the batch line
 * to its clip export queue, and owns the cancel logic (onRejected, in
 * main.qml). Escape and a click outside do nothing (NoAutoClose).
 */
Dialog {
    id: videoExportProgressDialog
    title: qsTr("Exporting Video")
    modal: true
    closePolicy: Popup.NoAutoClose
    standardButtons: Dialog.Cancel
    width: 500
    // No explicit height: the dialog sizes to its content, as
    // templateColorsDialog does. A fixed one was either too short (280:
    // the note ran under the button row, and the batch line would have
    // reached the Cancel button) or left an empty band when a single
    // clip is exported and the batch line is absent.

    property int value: 0
    property string statusText: qsTr("Preparing...")
    // The remaining-time line, as the exporter words it (VideoExporter's
    // remainingText): "estimating" at first, an estimate from 5 % on.
    property string remainingText: ""
    
    // The batch line (PR A6): main.qml binds these to its clip export
    // queue.
    property bool batchActive: false
    property int batchPosition: 0
    property int batchTotal: 0
    property string batchName: ""

    ColumnLayout {
        width: parent.width
        spacing: 20

        // Batch position line (PR A6). The bar/percentage below stay
        // per-clip — each clip is its own full 0-100% export run.
        Label {
            visible: videoExportProgressDialog.batchActive
            text: qsTr("Clip %1 of %2 — %3")
                      .arg(videoExportProgressDialog.batchPosition)
                      .arg(videoExportProgressDialog.batchTotal)
                      .arg(videoExportProgressDialog.batchName)
            Layout.fillWidth: true
            elide: Text.ElideRight
        }

        Label {
            text: videoExportProgressDialog.statusText
            Layout.fillWidth: true
            font.bold: true
        }
        
        // Wrap the ProgressBar in a container
        Item {
            id: progressBarContainer
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            
            ProgressBar {
                id: exportProgressBar
                anchors.fill: parent
                value: videoExportProgressDialog.value / 100
                
                // A pulse travelling over the bar: the sign of activity
                // while the bar has not moved yet (FFmpeg starting, the
                // first frames of a long export). Once the bar moves and
                // the frame counts run, they show it and the pulse goes.
                Rectangle {
                    id: pulseAnimation
                    width: Math.min(30, exportProgressBar.width / 10) // Make width proportional but not too wide
                    height: Math.min(4, parent.height * 0.5)
                    radius: height / 2 // Rounded corners to match progress bar
                    // Theme.text: it shows on the bar's track, in light
                    // and dark (white at 25 % vanished on the light tracks).
                    color: Theme.text
                    visible: videoExportProgressDialog.value <= 0
                    y: (parent.height - height) / 2

                    // ...and a 1 px Theme.textOnAccent edge just outside it:
                    // over the accent fill the text core alone was
                    // 1.78-2.82:1, the edge reads there (>= 5.77). With it
                    // the pulse is as tall as the bar.
                    Rectangle {
                        objectName: "pulseEdge"
                        anchors.fill: parent
                        anchors.margins: -1
                        radius: height / 2
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.textOnAccent
                    }
                    
                    SequentialAnimation on x {
                        loops: Animation.Infinite
                        running: pulseAnimation.visible
                        // Start from the left side. 1 px in at either end:
                        // the pulse's edge is drawn 1 px outside it and
                        // must stay inside the bar.
                        PropertyAnimation {
                            from: 1
                            to: exportProgressBar.width - pulseAnimation.width - 1
                            duration: 1500
                            easing.type: Easing.InOutQuad // Smoother easing
                        }
                        // Go back to the start
                        PropertyAnimation {
                            from: exportProgressBar.width - pulseAnimation.width - 1
                            to: 1
                            duration: 1500
                            easing.type: Easing.InOutQuad
                        }
                    }
                }
                
                onValueChanged: {
                    // console.log("Progress bar value updated to:", Math.round(value * 100), "%");
                }
            }
        }
        
        // The percentage and, under it, the remaining time. The second
        // line holds its place while its text is empty (a Label is one
        // line high without text): the dialog does not change height
        // when the estimate arrives.
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 4

            Label {
                text: qsTr("Progress: %1%").arg(videoExportProgressDialog.value)
                Layout.alignment: Qt.AlignHCenter
            }

            Label {
                objectName: "remainingLabel"
                text: videoExportProgressDialog.remainingText
                color: Theme.dim
                Layout.alignment: Qt.AlignHCenter
            }
        }

        Label {
            text: qsTr("This process can take several minutes depending on video length and settings.\nDo not close the application during export.")
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.italic: true
        }
    }
}
