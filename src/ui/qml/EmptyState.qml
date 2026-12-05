import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

// "Nothing to show yet" for a canvas area (no dive loaded): the canvas
// ground, and in its middle a card with a title, an optional hint and an
// optional action button.
//
//     EmptyState {
//         anchors.fill: parent
//         visible: root.dive === null
//         title: qsTr("No Dive Data Loaded")
//         actionText: qsTr("Import Dive Log")        // "" = no button
//         onAction: root.importRequested()
//     }
//
// The card is not decoration: Theme.dim on the LIGHT canvas grounds is
// below 4.5:1, on the panel colour it is 5.4:1 or more.
//
// The texts are plain Text items, which do not inherit the window font:
// each one sets its whole font from Theme.
Rectangle {
    id: root

    property string title: ""
    property string hint: ""
    property string actionText: ""
    signal action()

    color: Theme.canvas

    Rectangle {
        id: card
        objectName: "emptyCard"
        anchors.centerIn: parent
        width: Math.min(root.width - 32, Math.max(280, Math.ceil(column.implicitWidth) + 64))
        height: Math.ceil(column.implicitHeight) + 48
        radius: Theme.radius
        color: Theme.panel
        border.width: 1
        border.color: Theme.border

        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(implicitWidth, card.width - 32)
            spacing: 8

            Text {
                objectName: "emptyTitle"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.max(0, root.width - 64)
                visible: text !== ""
                text: root.title
                color: Theme.text
                font.family: Theme.headFamily
                font.pixelSize: Theme.titlePx
                font.weight: Theme.headWeightOn
                font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
                font.letterSpacing: Theme.headSpacing
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Text {
                objectName: "emptyHint"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.max(0, root.width - 64)
                visible: text !== ""
                text: root.hint
                color: Theme.dim
                font.family: Theme.uiFamily
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Button {
                objectName: "emptyAction"
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 4
                visible: root.actionText !== ""
                text: root.actionText
                highlighted: true
                onClicked: root.action()
            }
        }
    }
}
