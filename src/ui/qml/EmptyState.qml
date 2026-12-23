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
// With `recentItems` the card also offers "Quick import": the recently
// opened dives, newest first, as link rows under the button — the name in
// the accent colour over a dim detail line (site, date, file). Each item is
// { name, detail, available }; a click or Space on a row emits
// recentChosen(index). A dive whose file is gone (available false) is
// listed, dimmed, and cannot be chosen.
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
    // "Quick import" (see above); [] = no list.
    property var recentItems: []
    signal recentChosen(int index)
    // A row is at most this wide: a long file name is elided, it does not
    // widen the card.
    readonly property int recentRowWidth: 460
    readonly property int recentRowHeight: 42
    // The card never leaves its area: in a low one (a small window) only
    // the rows that fit are shown — the list is newest first, so the oldest
    // give way — and with room for none the caption goes too. Computed
    // from the area and the parts above the list, not from the card (which
    // is sized by what is shown).
    readonly property int recentRowsShown: {
        var above = 32 + 48                                    // area margin, card padding
                  + (titleText.visible ? titleText.implicitHeight + column.spacing : 0)
                  + (hintText.visible ? hintText.implicitHeight + column.spacing : 0)
                  + (actionButton.visible ? actionButton.implicitHeight + 4 + column.spacing : 0)
                  + 12 + recentCaption.implicitHeight          // the caption and its top margin
        var fit = Math.floor((root.height - above) / (recentRowHeight + column.spacing))
        var count = root.recentItems ? root.recentItems.length : 0
        return Math.max(0, Math.min(count, fit))
    }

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
                id: titleText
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
                id: hintText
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
                id: actionButton
                objectName: "emptyAction"
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 4
                visible: root.actionText !== ""
                text: root.actionText
                highlighted: true
                onClicked: root.action()
            }

            Text {
                id: recentCaption
                objectName: "emptyRecentCaption"
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 12
                visible: root.recentRowsShown > 0
                text: qsTr("Quick import")
                color: Theme.dim
                font.family: Theme.uiFamily
                font.pixelSize: 11
                font.bold: true
            }
            Repeater {
                id: recentRows
                model: root.recentItems

                // A Button of the app's style with its ground and content
                // replaced (a link row has no button chrome), so it keeps
                // the style's keys and focus behaviour.
                delegate: Button {
                    id: row
                    objectName: "emptyRecentRow"
                    flat: true
                    padding: 0

                    required property var modelData
                    required property int index
                    readonly property bool available: modelData.available === true

                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.min(root.recentRowWidth, Math.max(0, root.width - 64))
                    implicitHeight: root.recentRowHeight
                    visible: index < root.recentRowsShown
                    enabled: available
                    focusPolicy: Qt.StrongFocus
                    hoverEnabled: true
                    onClicked: root.recentChosen(index)

                    background: Rectangle {
                        radius: Theme.radius
                        color: row.down ? Theme.ctlPressed
                             : row.hovered ? Theme.ctlHover : "transparent"

                        FocusRing {
                            objectName: "emptyRecentFocus"
                            shown: row.visualFocus
                        }
                    }

                    contentItem: Item {
                        Column {
                            id: rowTexts
                            x: 10
                            width: parent.width - 20
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1

                            Text {
                                objectName: "emptyRecentName"
                                width: parent.width
                                text: row.modelData.name ? row.modelData.name : qsTr("Unnamed dive")
                                // A dive whose file is gone: information, not
                                // a disabled control — dim, readable (off was
                                // 2.01-2.81:1); not the link colour any more.
                                // Under the pointer the text colour (it keeps
                                // its underline): the accent on the hover
                                // ground was 3.31:1 in blue dark.
                                color: !row.available ? Theme.dim
                                       : row.hovered || row.down ? Theme.text : Theme.accent
                                font.family: Theme.uiFamily
                                font.pixelSize: Theme.uiPx
                                font.underline: row.hovered && row.available
                                elide: Text.ElideRight
                            }
                            Text {
                                objectName: "emptyRecentDetail"
                                width: parent.width
                                text: row.available ? row.modelData.detail
                                                    : qsTr("File not found — %1").arg(row.modelData.detail)
                                color: Theme.dim
                                font.family: Theme.uiFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
}
