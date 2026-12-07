import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * "A new version is available": main.qml sets `latestVersion` and
 * `releaseUrl`, then calls open() (from the update check, or once the
 * What's New dialog that held the notice back has closed).
 */
Dialog {
    id: updateDialog
    title: qsTr("Update Available")
    property string latestVersion: ""
    property string releaseUrl: ""
    modal: true
    width: 450
    height: 200

    ColumnLayout {
        anchors.fill: parent
        spacing: 15

        Label {
            text: qsTr("A new version of Unabara (%1) is available!\n\nYou are currently running version %2.").arg(updateDialog.latestVersion).arg(appVersion)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            Button {
                text: qsTr("Dismiss")
                onClicked: updateDialog.close()
            }

            Button {
                text: qsTr("Open Downloads")
                highlighted: true
                onClicked: {
                    Qt.openUrlExternally(updateDialog.releaseUrl)
                    updateDialog.close()
                }
            }
        }
    }
}
