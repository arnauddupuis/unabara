import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Release-notes dialog fed by whatsnew.json (via the whatsNew context
 * property). Two entry points:
 *   - startup: main.qml opens it with whatsNew.pendingReleases(...) when the
 *     app runs a newer version than the user last saw;
 *   - manual: the Settings tab opens it with whatsNew.allReleases().
 *
 * "Show me" buttons emit showMeRequested(target); main.qml owns the
 * navigation mapping (and, later, the zone tours).
 */
Dialog {
    id: root
    title: qsTr("What's New in Unabara")
    modal: true
    width: 560
    anchors.centerIn: parent
    padding: 10
    // 20 px to the window's edges when the window is too small for it
    // (the 960 x 600 minimum: it touched the top and bottom edges); where
    // it fits, its size does not change.
    margins: 20

    // List of release maps: { version, highlights: [{title, description,
    // showMe}], changes: [string] } — see WhatsNew::loadFromJson().
    property var releases: []

    signal showMeRequested(string target)

    // Its own footer (no accept button): the keyboard focus goes to Close
    // at every opening, with the focus ring showing — not back to the
    // button that had it when the dialog last closed.
    onOpened: closeButton.forceActiveFocus(Qt.TabFocusReason)

    implicitHeight: Math.min(680, contentColumn.implicitHeight + 120)

    // The notes usually overflow the dialog and the transient scrollbar is
    // easy to miss, so the footer carries a reading-progress bar: it shows
    // at a glance that more content sits below the fold and fills up as
    // the user scrolls through it. Hidden when everything fits.
    footer: Item {
        implicitHeight: footerRow.implicitHeight + 20

        RowLayout {
            id: footerRow
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 6
                radius: 3
                color: Theme.border
                visible: scroll.ScrollBar.vertical.size < 1.0

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    radius: parent.radius
                    // The style's ProgressBar look: border track, accent fill.
                    color: Theme.accent
                    // Fraction of the notes already seen: the bottom edge
                    // of the viewport within the content.
                    width: parent.width * Math.min(1.0,
                        scroll.ScrollBar.vertical.position + scroll.ScrollBar.vertical.size)
                    Behavior on width { NumberAnimation { duration: 80 } }
                }
            }

            Button {
                id: closeButton
                text: qsTr("Close")
                icon.name: "window-close"
                onClicked: root.close()
            }
        }
    }

    contentItem: ScrollView {
        id: scroll
        clip: true
        contentWidth: availableWidth
        contentHeight: contentColumn.implicitHeight

        ColumnLayout {
            id: contentColumn
            width: scroll.availableWidth
            spacing: 8

            Repeater {
                model: root.releases

                delegate: ColumnLayout {
                    id: releaseItem
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: qsTr("Version %1").arg(releaseItem.modelData.version)
                        font.bold: true
                        font.pointSize: 13
                    }

                    Repeater {
                        model: releaseItem.modelData.highlights

                        delegate: ColumnLayout {
                            id: highlightItem
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 2

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    text: highlightItem.modelData.title
                                    font.bold: true
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Button {
                                    text: qsTr("Show me")
                                    visible: highlightItem.modelData.showMe !== ""
                                    onClicked: root.showMeRequested(highlightItem.modelData.showMe)
                                }
                            }

                            Label {
                                text: highlightItem.modelData.description
                                wrapMode: Text.WordWrap
                                opacity: 0.85
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Label {
                        text: qsTr("Also in this release")
                        font.bold: true
                        visible: releaseItem.modelData.changes.length > 0
                        Layout.topMargin: 6
                    }

                    Repeater {
                        model: releaseItem.modelData.changes

                        delegate: Label {
                            id: changeItem
                            required property var modelData
                            text: "•  " + changeItem.modelData
                            wrapMode: Text.WordWrap
                            opacity: 0.85
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
