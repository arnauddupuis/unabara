import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Picks one dive of a multi-dive log: main.qml calls show(dives); the
 * chosen dive is loaded through mainWindow.selectDiveByIndex().
 */
Dialog {
    id: diveSelectionDialog
    title: qsTr("Select Dive")
    modal: true
    standardButtons: Dialog.Ok | Dialog.Cancel
    width: 500
    height: 400
    
    property var diveList: []
    property int selectedDiveIndex: -1
    // OK needs a chosen row: without one it is disabled (Return then
    // accepts nothing either), and the keyboard goes to the list.
    readonly property bool rowChosen: selectedDiveIndex >= 0 && selectedDiveIndex < diveList.length

    function show(dives) {
        diveList = dives
        selectedDiveIndex = -1
        listView.currentIndex = -1
        open()
        // Every opening starts at the top of the list (a long log's list
        // used to come back at its last scroll position).
        listView.positionViewAtBeginning()
    }

    // OK: the standard button the footer box made. It has no `enabled`
    // binding of its own, so a Binding element drives it.
    property Item okButton: null
    Component.onCompleted: okButton = standardButton(Dialog.Ok)
    Binding {
        target: diveSelectionDialog.okButton
        when: diveSelectionDialog.okButton !== null
        property: "enabled"
        value: diveSelectionDialog.rowChosen
    }

    // No row chosen yet (every opening, as show() resets the choice): the
    // keyboard goes to the list — to its FIRST row (the list itself would
    // hand it back to whichever row had it when the dialog last closed).
    // The style paints no focus ring on a row inside a list: the arrow keys
    // then move the chosen row, which is highlighted; Space chooses the
    // focused one. Runs after the style's own onOpened (which skips a
    // disabled OK) and INSIDE show()'s open(): the list is put back at its
    // top here first, or the first row of a list left scrolled down does
    // not exist yet.
    onOpened: {
        if (!rowChosen) {
            listView.positionViewAtBeginning()
            const first = listView.itemAtIndex(0)
            if (first)
                first.forceActiveFocus(Qt.TabFocusReason)
            else
                listView.forceActiveFocus(Qt.TabFocusReason)
        }
    }
    
    onAccepted: {
        if (selectedDiveIndex >= 0 && selectedDiveIndex < diveList.length) {
            // Get the selected dive data
            var selectedDiveData = diveList[selectedDiveIndex]
            console.log("User selected dive:", selectedDiveData.diveNumber, selectedDiveData.diveName)
            
            // Use the index to select the dive
            mainWindow.selectDiveByIndex(selectedDiveData.index)
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        
        Label {
            text: qsTr("This file contains multiple dives. Please select one:")
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.bold: true
        }
        
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            ListView {
                id: listView
                model: diveSelectionDialog.diveList
                clip: true
                // The highlighted row IS the chosen one, whether a click or
                // the list's own arrow keys moved it.
                onCurrentIndexChanged: diveSelectionDialog.selectedDiveIndex = currentIndex

                delegate: ItemDelegate {
                    id: diveRow
                    width: listView.width
                    height: 60
                    // The chosen row is the style's highlighted row
                    // (accent ground, text on accent). It wins over the
                    // hover look, so a click shows at once on the row
                    // under the pointer; the row paints no ground of
                    // its own.
                    highlighted: listView.currentIndex === index

                    contentItem: ColumnLayout {
                        spacing: 2

                        Item { Layout.fillHeight: true }

                        // The dive's name as its parser gives it, the
                        // one the toolbar shows ("Dive" for a dive
                        // without a number): not rebuilt here.
                        Label {
                            text: modelData.diveName
                            font.bold: true
                            color: diveRow.highlighted ? Theme.textOnAccent : Theme.text
                            Layout.fillWidth: true
                        }

                        Label {
                            text: {
                                var info = modelData.startText ? modelData.startText : ""
                                if (modelData.diveSiteName && modelData.diveSiteName !== "") {
                                    if (info !== "") info += " - "
                                    info += modelData.diveSiteName
                                } else if (modelData.location && modelData.location !== "") {
                                    if (info !== "") info += " - "
                                    info += modelData.location
                                }
                                return info
                            }
                            color: diveRow.highlighted ? Theme.textOnAccent : Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }

                        Item { Layout.fillHeight: true }
                    }

                    onClicked: {
                        listView.currentIndex = index
                        diveSelectionDialog.selectedDiveIndex = index
                    }
                    
                    onDoubleClicked: {
                        listView.currentIndex = index
                        diveSelectionDialog.selectedDiveIndex = index
                        diveSelectionDialog.accept()
                    }
                }
            }
        }
        
        Label {
            text: qsTr("Double-click a dive to select it, or select and click OK.")
            Layout.fillWidth: true
            color: Theme.dim
            font.italic: true
        }
    }
}
