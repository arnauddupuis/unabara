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
    
    function show(dives) {
        diveList = dives
        selectedDiveIndex = -1
        listView.currentIndex = -1
        open()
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

                        Label {
                            text: qsTr("Dive #%1").arg(modelData.diveNumber)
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
