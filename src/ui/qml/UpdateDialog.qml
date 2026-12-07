import QtQuick
import QtQuick.Controls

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
    // No explicit height: the dialog sizes to its text (the buttons are its
    // footer, not part of the content).

    Label {
        width: parent.width
        text: qsTr("A new version of Unabara (%1) is available!\n\nYou are currently running version %2.").arg(updateDialog.latestVersion).arg(appVersion)
        wrapMode: Text.Wrap
    }

    // The footer's buttons, with their roles: the PLATFORM orders them, as
    // it orders OK / Cancel elsewhere. Their roles close the dialog (accept
    // / reject); each button's own effect stays in its onClicked, so Escape
    // and a click outside (a reject) open nothing.
    footer: DialogButtonBox {
        Button {
            text: qsTr("Dismiss")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        Button {
            text: qsTr("Open Downloads")
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            onClicked: Qt.openUrlExternally(updateDialog.releaseUrl)
        }
    }
}
