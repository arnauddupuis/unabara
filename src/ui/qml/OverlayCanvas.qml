import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * Unified canvas for the Dive Computer Overlay tab.
 *
 * One main surface with two modes:
 *   - Edit:   the interactive cell editor (drag, snap, guides, selection)
 *   - Render: the exact C++ render of the overlay at the current dive time
 *
 * Clicking a cell in Render mode switches back to Edit with that cell
 * selected (hit-testing runs in C++ with the renderer's own font metrics,
 * so it matches what is actually on screen).
 *
 * This component also owns the cell-visibility *behavior* that used to live
 * in OverlayEditor.qml: reacting to the generator's show* flags by
 * creating/toggling cells, and re-initializing/adjusting the layout when the
 * dive changes. That wiring must exist exactly once — here.
 */
Item {
    id: root

    property var generator: null
    property var dive: null
    property var timeline: null
    property var cellModel: null
    // True while the Dive Computer Overlay tab is the active tab. Gates
    // refresh work so video playback (which moves currentTime) doesn't
    // re-render this canvas while it is hidden.
    property bool tabActive: false

    // 0 = Edit, 1 = Render. The single source of truth: the mode switch
    // only shows it and asks for a change (a controlled component).
    property int mode: 0

    // Emitted by the no-dive placeholder's Import button.
    signal importRequested()
    // The no-dive placeholder's "Quick import" list (EmptyState.recentItems)
    // and the row the user chose in it.
    property var recentDives: []
    signal recentDiveRequested(int index)

    // --- Refresh plumbing -------------------------------------------------

    // Coalesced: a template load fires templateChanged + shadowChanged +
    // cellsChanged + cellLayoutChanged (each routed to refreshAll), and every
    // uncoalesced call copies the cell vector, formats all display texts and
    // fires dataChanged across every delegate. Qt.callLater folds a burst
    // into one refresh per event-loop turn — same pattern as detectOverlaps.
    function updateCellModel() {
        Qt.callLater(root.updateCellModelNow)
    }

    // The immediate variant: the drag/resize commit handlers use it because
    // OverlayCell restores its geometry bindings right after committing and
    // those bindings must evaluate against the already-updated model.
    function updateCellModelNow() {
        if (root.generator && root.dive && root.timeline && root.cellModel) {
            root.cellModel.updateFromGenerator(root.generator, root.dive,
                                               root.timeline.currentTime)
        }
    }

    // The C++ render is only produced while the Render page is actually
    // visible; otherwise we just mark it dirty and regenerate on switch.
    property bool renderDirty: true

    // Space left round the template art on BOTH pages (Edit and Render show
    // it in the same box, so a mode switch moves nothing).
    readonly property int artMargin: 10

    function refreshRender() {
        if (root.mode === 1 && root.tabActive && root.dive) {
            renderTimer.restart()
        } else {
            root.renderDirty = true
        }
    }

    function refreshAll() {
        updateCellModel()
        refreshRender()
    }

    onModeChanged: {
        if (mode === 1 && renderDirty)
            renderTimer.restart()
    }
    onTabActiveChanged: {
        // Nothing refreshes while the tab is hidden (see onCurrentTimeChanged
        // below), so catch up when it shows again: the cursor may have moved
        // on another tab. refreshAll() covers both modes — the cell model for
        // Edit, and for Render the timer or the dirty flag.
        if (tabActive)
            refreshAll()
    }

    // Short debounce so bursts of property changes cost one render.
    Timer {
        id: renderTimer
        interval: 40
        repeat: false
        onTriggered: {
            root.renderDirty = false
            // A unique URL (cache: false on the Image) is enough to re-query
            // the provider. Never blank the source first: with an
            // asynchronous Image that shows an empty frame until the new
            // render arrives, i.e. a flash on every scrub tick.
            renderImage.source = "image://overlay/preview/" + Date.now()
        }
    }

    // --- Behavior: dive / generator / timeline reactions ------------------

    // Inline handlers (not a Connections on self) for root's own properties
    onGeneratorChanged: refreshAll()
    onTimelineChanged: refreshAll()
    onDiveChanged: {
        // Only initialize the default layout when no cells exist yet
        // (don't wipe a loaded template on dive import).
        if (generator && dive && generator.cellCount() === 0) {
            generator.initializeDefaultCellLayout(dive)
        }
        // Hide tank pressure cells that exceed the dive's actual tank count
        if (generator && dive) {
            generator.adjustTankCellVisibility(dive)
        }
        refreshAll()
    }

    Connections {
        target: root.timeline
        enabled: root.timeline !== null
        function onCurrentTimeChanged() {
            // currentTime also moves during video playback on the Video
            // Preview tab — skip the work while this tab is hidden.
            if (root.tabActive)
                root.refreshAll()
        }
    }

    Connections {
        target: config
        enabled: config !== null
        function onUnitSystemChanged() { root.refreshAll() }
    }

    Connections {
        target: root.generator
        enabled: root.generator !== null

        function onCellsChanged() { root.refreshAll() }
        function onCellLayoutChanged() { root.refreshAll() }
        function onTemplateChanged() { root.refreshAll() }
        function onFontChanged() { root.refreshAll() }
        function onLabelColorChanged() { root.refreshAll() }
        function onValueColorChanged() { root.refreshAll() }
        function onShowLabelChanged() { root.refreshAll() }
        function onShadowChanged() { root.refreshAll() }
        function onBackgroundOpacityChanged() { root.refreshRender() }

        // Toggle cell visibility without destroying the layout.
        // setCellTypeVisible creates a default cell when the current
        // template has none for that data type. No explicit refresh here:
        // the setters emit cellsChanged/cellLayoutChanged only when
        // something actually changed, and those are handled above. (A
        // template load fires all 17 of these; refreshing unconditionally
        // used to cost two full model refreshes per flag.)
        function onShowDepthChanged() {
            root.generator.setCellTypeVisible("depth", root.generator.showDepth)
        }
        function onShowTemperatureChanged() {
            root.generator.setCellTypeVisible("temperature", root.generator.showTemperature)
        }
        function onShowNDLChanged() {
            root.generator.setCellTypeVisible("ndl", root.generator.showNDL)
        }
        function onShowPressureChanged() {
            root.generator.setPressureCellsVisible(root.generator.showPressure, root.dive)
        }
        function onShowTimeChanged() {
            root.generator.setCellTypeVisible("time", root.generator.showTime)
        }
        function onShowCNSChanged() {
            root.generator.setCellTypeVisible("cns", root.generator.showCNS)
        }
        function onShowMeanDepthChanged() {
            root.generator.setCellTypeVisible("mean_depth", root.generator.showMeanDepth)
        }
        function onShowMaxDepthChanged() {
            root.generator.setCellTypeVisible("max_depth", root.generator.showMaxDepth)
        }
        function onShowGasChanged() {
            root.generator.setCellTypeVisible("gas", root.generator.showGas)
        }
        function onShowTTSChanged() {
            root.generator.setCellTypeVisible("tts", root.generator.showTTS)
        }
        function onShowStopDepthChanged() {
            root.generator.setCellTypeVisible("stop_depth", root.generator.showStopDepth)
        }
        function onShowStopTimeChanged() {
            root.generator.setCellTypeVisible("stop_time", root.generator.showStopTime)
        }
        function onShowPO2Cell1Changed() {
            root.generator.setCellTypeVisible("po2_cell1", root.generator.showPO2Cell1)
        }
        function onShowPO2Cell2Changed() {
            root.generator.setCellTypeVisible("po2_cell2", root.generator.showPO2Cell2)
        }
        function onShowPO2Cell3Changed() {
            root.generator.setCellTypeVisible("po2_cell3", root.generator.showPO2Cell3)
        }
        function onShowCompositePO2Changed() {
            root.generator.setCellTypeVisible("composite_po2", root.generator.showCompositePO2)
        }
        function onShowCircuitModeChanged() {
            root.generator.setCellTypeVisible("circuit_mode", root.generator.showCircuitMode)
        }
    }

    Component.onCompleted: {
        Qt.callLater(root.refreshAll)
    }

    // --- Layout -----------------------------------------------------------

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Mode strip (approved mock, mock.css .sub): 42 px including its 1 px
        // rule, on the window ground; the Edit / Render switch, then the
        // Edit-mode canvas tools (Snap to grid + its spacing as one group).
        Rectangle {
            id: strip
            objectName: "modeStrip"
            Layout.fillWidth: true
            implicitHeight: 42
            color: Theme.bg

            RowLayout {
                id: stripRow
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                // A 28 px row on whole pixels: 7 above, 6 + the rule below.
                anchors.topMargin: 7
                anchors.bottomMargin: 7
                spacing: 16

                SegmentedSwitch {
                    objectName: "modeSwitch"
                    model: [
                        { text: qsTr("Edit"),
                          toolTip: qsTr("Interactive editor: drag cells to position them") },
                        { text: qsTr("Render"),
                          toolTip: qsTr("Exact render, as it will be exported. Click a cell to edit it.") }
                    ]
                    currentIndex: root.mode
                    onActivated: (index) => root.mode = index
                }

                RowLayout {
                    visible: root.mode === 0
                    spacing: 8

                    CheckBox {
                        enabled: root.dive !== null
                        text: qsTr("Snap to grid")
                        checked: root.generator ? root.generator.snapToGrid : false
                        onToggled: {
                            if (root.generator)
                                root.generator.snapToGrid = checked
                        }
                    }

                    SpinBox {
                        objectName: "gridSpacingBox"
                        enabled: root.dive !== null
                                 && root.generator && root.generator.snapToGrid
                        from: 5
                        to: 100
                        stepSize: 5
                        value: root.generator ? root.generator.gridSpacing : 10
                        onValueModified: {
                            if (root.generator)
                                root.generator.gridSpacing = value
                        }
                        ToolTip.visible: hovered
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("Grid spacing (px)")
                    }
                }

                CheckBox {
                    visible: root.mode === 0
                    enabled: root.dive !== null
                    text: qsTr("Show grid")
                    checked: root.generator ? root.generator.showGrid : false
                    onToggled: {
                        if (root.generator)
                            root.generator.showGrid = checked
                    }
                }

                Item { Layout.fillWidth: true }
            }

            // The strip's rule.
            Rectangle {
                objectName: "modeStripRule"
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.border
            }
        }

        // Canvas area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            StackLayout {
                anchors.fill: parent
                visible: root.dive !== null
                currentIndex: root.mode

                // Edit page: interactive cell editor
                InteractiveOverlayPreview {
                    id: interactivePreview
                    artMargin: root.artMargin
                    generator: root.generator
                    dive: root.dive
                    timePoint: root.timeline ? root.timeline.currentTime : 0.0
                    cellModel: root.cellModel

                    // Sync preview selection when the generator selection
                    // changes externally (Deselect button, Render-mode click).
                    Connections {
                        target: root.generator
                        enabled: root.generator !== null
                        function onSelectedCellIdChanged() {
                            interactivePreview.selectedCellId = root.generator.selectedCellId
                        }
                    }

                    onCellSelected: function(cellId) {
                        if (root.generator)
                            root.generator.selectedCellId = cellId
                    }

                    onCellDeselected: {
                        if (root.generator)
                            root.generator.selectedCellId = ""
                    }

                    onCellPositionChanged: function(cellId, newPosition) {
                        if (root.generator) {
                            root.generator.setCellPosition(cellId, newPosition)
                            root.updateCellModelNow()
                        }
                    }

                    // Resize commit: anchor and fixed size land together so
                    // the box stays put whatever the cell's alignment is —
                    // one atomic setter, so one signal, one refresh and one
                    // undo entry by construction (not by debounce timing).
                    onCellGeometryChanged: function(cellId, newPosition, newSize) {
                        if (root.generator) {
                            root.generator.setCellGeometry(cellId, newPosition, newSize)
                            root.updateCellModelNow()
                        }
                    }
                }

                // Render page: the C++ generator's exact output
                Rectangle {
                    objectName: "renderPage"
                    color: Theme.canvas

                    Image {
                        id: renderImage
                        objectName: "renderArt"
                        anchors.fill: parent
                        anchors.margins: root.artMargin
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        asynchronous: true
                    }

                    // Click a cell to jump back to Edit mode with it selected
                    // (clicking empty space just switches, clearing selection).
                    MouseArea {
                        objectName: "renderClickArea"
                        anchors.fill: renderImage
                        enabled: root.mode === 1 && root.dive !== null

                        onClicked: function(mouse) {
                            // Focus first: this click changes the selected
                            // cell, and a MouseArea takes no focus by itself —
                            // a half-typed editor SpinBox must commit to the
                            // cell it was typed for before the selection moves
                            // (same idiom as InteractiveOverlayPreview). It is
                            // taken AFTER the hit test below: that commit can
                            // resize the old cell, which must not change which
                            // cell this click lands on.
                            var pw = renderImage.paintedWidth
                            var ph = renderImage.paintedHeight
                            var cellId = ""
                            if (pw > 0 && ph > 0 && root.generator && root.timeline) {
                                var nx = (mouse.x - (renderImage.width - pw) / 2) / pw
                                var ny = (mouse.y - (renderImage.height - ph) / 2) / ph
                                if (nx >= 0 && nx <= 1 && ny >= 0 && ny <= 1) {
                                    cellId = root.generator.cellIdAt(
                                                root.dive, root.timeline.currentTime,
                                                Qt.point(nx, ny))
                                }
                            }
                            root.forceActiveFocus()
                            root.mode = 0
                            if (root.generator)
                                root.generator.selectedCellId = cellId
                        }
                    }
                }
            }

            // Placeholder when no dive is loaded
            EmptyState {
                objectName: "noDiveState"
                anchors.fill: parent
                visible: root.dive === null
                title: qsTr("No Dive Data Loaded")
                actionText: qsTr("Import Dive Log")
                onAction: root.importRequested()
                recentItems: root.recentDives
                onRecentChosen: function(index) { root.recentDiveRequested(index) }
            }
        }
    }
}
