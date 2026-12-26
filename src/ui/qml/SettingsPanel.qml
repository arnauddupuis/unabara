import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Unabara.Core 1.0
import UnabaraTheme

/**
 * Application settings tab.
 *
 * First-class home for the persisted options that used to hide inside the
 * editors (units, template directory, color-scheme policy) plus settings
 * that previously had no UI at all (update check, camera profile
 * management, default export frame rate). Everything writes straight to the
 * Config singleton, which persists on change or at exit.
 *
 * Look (unified UI, chunk 7): the style's GroupBoxes in one centred 640 px
 * column; the rows of the three gridded groups (Appearance, Templates,
 * Export Defaults) share ONE label column — RowLabel, labelColumn px wide
 * (it holds "Image sequence frame rate" on one line in every look; longer
 * labels wrap) — so their controls all start at the same x. Hints: 12 px,
 * Theme.dim; the two readouts (camera offset, FFmpeg encoders) in the
 * number role.
 */
Item {
    id: root

    // The label column of every gridded row of the tab.
    readonly property int labelColumn: 200

    // Asks main.qml to open the What's New dialog with the full changelog.
    signal showWhatsNew()
    // The export destination is picked with main.qml's single FolderDialog
    // (the export dialog's Destination group uses the same one) — two dialogs
    // for one setting drift apart.
    signal chooseExportDirectory()

    // Reactive mirror of config.cameraPairingNames()
    property var cameraProfileNames: config ? config.cameraPairingNames() : []

    Connections {
        target: config
        enabled: config !== null
        function onCameraPairingsChanged() {
            root.cameraProfileNames = config.cameraPairingNames()
        }
    }

    // What's New "Show me" support, as OverlayEditor.showMeTarget(): hand
    // the group an entry points at back to main.qml. The flash then scrolls
    // the tab to it through ensureItemVisible(), as it does a SidePanel.
    function showMeTarget(name) {
        switch (name) {
        case "settings_appearance":
            return appearanceGroup
        }
        return null
    }

    function ensureItemVisible(item) {
        var flickable = scroll.contentItem as Flickable
        if (!flickable)
            return
        var y = item.mapToItem(settingsColumn, 0, 0).y
        flickable.contentY = Math.max(0, Math.min(
            y - 8, flickable.contentHeight - flickable.height))
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            id: settingsColumn
            // Readable measure: keep the settings column from stretching
            // across the whole window on wide screens.
            width: Math.min(640, parent.width - 40)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 16

            Item { Layout.preferredHeight: 4 }

            // Look of the application itself (not of the overlays). Both
            // apply live: main.qml binds config.uiLook / uiColorScheme into
            // the Theme singleton. Config stores the stable ids below; an
            // unknown stored id shows as the default entry (index 0), which
            // is also what Theme falls back to.
            GroupBox {
                id: appearanceGroup
                objectName: "settingsAppearanceGroup"
                title: qsTr("Appearance")
                Layout.fillWidth: true

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Theme") }
                    ComboBox {
                        id: uiColorSchemeCombo
                        Layout.fillWidth: true
                        readonly property var ids: ["system", "light", "dark"]
                        model: [qsTr("System"), qsTr("Light"), qsTr("Dark")]
                        currentIndex: Math.max(0, ids.indexOf(config ? config.uiColorScheme : "system"))
                        // Same channels as videoCodecCombo: re-derive after
                        // a model change, and resync when the setting
                        // changes from anywhere else.
                        function syncToConfig() {
                            currentIndex = Math.max(0, ids.indexOf(config ? config.uiColorScheme : "system"))
                        }
                        onModelChanged: syncToConfig()
                        onActivated: {
                            if (config)
                                config.uiColorScheme = ids[currentIndex]
                        }
                        Connections {
                            target: config
                            enabled: config !== null
                            function onUiColorSchemeChanged() { uiColorSchemeCombo.syncToConfig() }
                        }
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Style") }
                    ComboBox {
                        id: uiLookCombo
                        Layout.fillWidth: true
                        readonly property var ids: ["unabara", "deepblue", "neutral"]
                        readonly property var hints: [qsTr("Brand colours and typefaces"),
                                                      qsTr("Brand colours, plain typeface"),
                                                      qsTr("Grey, plain typeface")]
                        model: [qsTr("Unabara"), qsTr("Deep Blue"), qsTr("Neutral")]
                        currentIndex: Math.max(0, ids.indexOf(config ? config.uiLook : "unabara"))
                        function syncToConfig() {
                            currentIndex = Math.max(0, ids.indexOf(config ? config.uiLook : "unabara"))
                        }
                        onModelChanged: syncToConfig()
                        onActivated: {
                            if (config)
                                config.uiLook = ids[currentIndex]
                        }
                        Connections {
                            target: config
                            enabled: config !== null
                            function onUiLookChanged() { uiLookCombo.syncToConfig() }
                        }
                    }

                    Item { Layout.preferredWidth: 1 }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        objectName: "settingsHint"
                        font.pixelSize: 12
                        color: Theme.dim
                        text: uiLookCombo.currentIndex >= 0 ? uiLookCombo.hints[uiLookCombo.currentIndex] : ""
                    }
                }
            }

            GroupBox {
                title: qsTr("General")
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    Label {
                        text: qsTr("Units")
                        font.bold: true
                    }

                    // A click assigns `checked` imperatively, which would
                    // break a plain `checked:` binding; the explicit Binding
                    // keeps the radios tracking config if anything else
                    // ever changes the unit system.
                    RadioButton {
                        id: metricRadio
                        text: qsTr("Metric (m, °C, bar)")
                        Binding {
                            target: metricRadio
                            property: "checked"
                            value: config ? config.unitSystem === Units.Metric : true
                            restoreMode: Binding.RestoreNone
                        }
                        onClicked: {
                            if (config)
                                config.unitSystem = Units.Metric
                        }
                    }

                    RadioButton {
                        id: imperialRadio
                        text: qsTr("Imperial (ft, °F, psi)")
                        Binding {
                            target: imperialRadio
                            property: "checked"
                            value: config ? config.unitSystem === Units.Imperial : false
                            restoreMode: Binding.RestoreNone
                        }
                        onClicked: {
                            if (config)
                                config.unitSystem = Units.Imperial
                        }
                    }

                    Rectangle { objectName: "settingsRule"; Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                    CheckBox {
                        text: qsTr("Check for updates at startup")
                        checked: config ? config.checkUpdatesOnStartup : true
                        onToggled: {
                            if (config)
                                config.checkUpdatesOnStartup = checked
                        }
                    }

                    CheckBox {
                        text: qsTr("Reopen the last dive at startup")
                        checked: config ? config.reopenLastDiveOnStartup : true
                        onToggled: {
                            if (config)
                                config.reopenLastDiveOnStartup = checked
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: qsTr("Release notes for this and past versions.")
                            opacity: 0.7
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Button {
                            text: qsTr("Show What's New...")
                            onClicked: root.showWhatsNew()
                        }
                    }
                }
            }

            GroupBox {
                title: qsTr("Templates")
                Layout.fillWidth: true

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Template directory") }
                    RowLayout {
                        Layout.fillWidth: true

                        TextField {
                            Layout.fillWidth: true
                            text: config ? config.templateDirectory : ""
                            readOnly: true
                        }

                        Button {
                            text: qsTr("Browse...")
                            onClicked: templateDirDialog.open()
                        }
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("When a template carries profile colors") }
                    ComboBox {
                        id: colorSchemePolicyCombo
                        Layout.fillWidth: true
                        model: [qsTr("Ask"), qsTr("Always apply"), qsTr("Never apply")]
                        property var policies: ["ask", "always", "never"]
                        currentIndex: {
                            var idx = policies.indexOf(config ? config.profileColorSchemePolicy : "ask")
                            return idx >= 0 ? idx : 0
                        }
                        onActivated: {
                            if (config)
                                config.profileColorSchemePolicy = policies[currentIndex]
                        }
                    }
                }
            }

            GroupBox {
                title: qsTr("Camera Profiles")
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        objectName: "settingsHint"
                        font.pixelSize: 12
                        color: Theme.dim
                        text: qsTr("Saved camera clock offsets, used to suggest the video sync offset automatically. Profiles are created from the Video tab.")
                    }

                    Label {
                        visible: root.cameraProfileNames.length === 0
                        text: qsTr("No camera profiles saved yet.")
                        font.italic: true
                        color: Theme.dim
                    }

                    Repeater {
                        model: root.cameraProfileNames
                        delegate: RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Label {
                                text: modelData
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Label {
                                text: qsTr("offset constant: %1 s")
                                      .arg(config.cameraCalibrationConstant(modelData).toFixed(1))
                                objectName: "settingsReadout"
                                color: Theme.dim
                                font.family: Theme.numFamily
                                font.pixelSize: Theme.numPx
                            }

                            Button {
                                text: qsTr("Delete")
                                onClicked: {
                                    if (config)
                                        config.removeCameraPairing(modelData)
                                }
                            }
                        }
                    }
                }
            }

            GroupBox {
                title: qsTr("Export Defaults")
                Layout.fillWidth: true

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Export directory") }
                    RowLayout {
                        Layout.fillWidth: true

                        TextField {
                            Layout.fillWidth: true
                            text: config ? config.lastExportPath : ""
                            readOnly: true
                        }

                        Button {
                            text: qsTr("Browse...")
                            onClicked: root.chooseExportDirectory()
                        }
                    }

                    Label {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        objectName: "settingsHint"
                        font.pixelSize: 12
                        color: Theme.dim
                        text: qsTr("Each export creates an automatically named sub-folder or file inside this directory. It can also be changed from the export dialog.")
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Image sequence frame rate") }
                    SpinBox {
                        id: frameRateSetting
                        editable: true
                        from: 1
                        to: 60
                        value: config ? Math.round(config.frameRate) : 10
                        onValueModified: {
                            if (config)
                                config.frameRate = value
                        }
                        // Resync channel: typed entry breaks the value
                        // binding under the KDE desktop style, whose SpinBox
                        // assigns `value` from JS while editing.
                        Connections {
                            target: config
                            enabled: config !== null
                            function onFrameRateChanged() {
                                frameRateSetting.value = Math.round(config.frameRate)
                            }
                        }
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Video codec") }
                    ComboBox {
                        id: videoCodecCombo
                        Layout.fillWidth: true
                        // Probe-driven like the export dialog's combo; the
                        // dialog narrows this per export mode, this is just
                        // the default preference.
                        readonly property var codecIds: ffmpegInfo.availableCodecs
                        // Shows the codecs' names (one source, in C++);
                        // what is saved is codecId, the id.
                        model: codecIds.map(function(c) { return ffmpegInfo.codecDisplayName(c) })
                        readonly property string codecId: currentIndex >= 0 && currentIndex < codecIds.length
                                                          ? codecIds[currentIndex] : ""
                        currentIndex: Math.max(0, codecIds.indexOf(config ? config.videoCodec : "vp9"))
                        // Same two channels as the export dialog's codec
                        // combo: the imperative re-derivation on a model
                        // change breaks the binding above, so the config
                        // signal resyncs it when the dialog changes the
                        // saved codec.
                        function syncToConfig() {
                            var idx = codecIds.indexOf(config ? config.videoCodec : "vp9")
                            currentIndex = idx >= 0 ? idx : 0
                        }
                        onModelChanged: syncToConfig()
                        onActivated: {
                            if (config)
                                config.videoCodec = codecId
                        }
                        Connections {
                            target: config
                            enabled: config !== null
                            function onVideoCodecChanged() { videoCodecCombo.syncToConfig() }
                        }
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Video quality") }
                    ComboBox {
                        id: videoQualityCombo
                        Layout.fillWidth: true
                        model: [qsTr("Best"), qsTr("High"), qsTr("Standard"), qsTr("Small file")]
                        readonly property var tiers: ["best", "high", "standard", "small"]
                        currentIndex: {
                            var idx = tiers.indexOf(config ? config.videoQuality : "standard")
                            return idx >= 0 ? idx : 2
                        }
                        onActivated: {
                            if (config)
                                config.videoQuality = tiers[currentIndex]
                        }
                    }

                    RowLabel { columnWidth: root.labelColumn; text: qsTr("Video frame rate") }
                    SpinBox {
                        id: videoFrameRateSetting
                        editable: true
                        from: 1
                        to: 60
                        value: config ? Math.round(config.videoFrameRate) : 30
                        onValueModified: {
                            if (config)
                                config.videoFrameRate = value
                        }
                        // Resync channel (see frameRateSetting): the export
                        // dialog edits the same setting.
                        Connections {
                            target: config
                            enabled: config !== null
                            function onVideoFrameRateChanged() {
                                videoFrameRateSetting.value = Math.round(config.videoFrameRate)
                            }
                        }
                    }

                    Label {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        objectName: "settingsHint"
                        font.pixelSize: 12
                        color: Theme.dim
                        text: qsTr("The video frame rate applies to overlay-only video exports. Composited exports always use the clip's own resolution and frame rate.")
                    }
                }
            }

            GroupBox {
                title: qsTr("FFmpeg")
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    // All strings come pre-assembled from the C++ bridge:
                    // ffmpegInfo probes version/encoders on a worker thread
                    // (each tool run can block for seconds on a broken
                    // install), so QML never calls into FFmpeg itself.
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: ffmpegInfo.summaryText
                    }

                    // The encoders this FFmpeg has: each name, then a
                    // green tick or a red cross. The mark is an icon, not
                    // text: Theme.badText is under 4.5:1 on the dark
                    // grounds and passes the 3:1 an icon needs; and the
                    // drawing says it without the colour.
                    Row {
                        objectName: "ffmpegCapabilities"
                        visible: ffmpegInfo.available
                        spacing: 18

                        Repeater {
                            model: ffmpegInfo.capabilities

                            Row {
                                id: capability
                                required property var modelData
                                spacing: 5

                                Label {
                                    id: capabilityName
                                    objectName: "settingsReadout"
                                    text: ffmpegInfo.codecDisplayName(capability.modelData.name)
                                    font.family: Theme.numFamily
                                    font.pixelSize: Theme.numPx
                                    color: Theme.dim
                                }

                                UIcon {
                                    objectName: "codecMark"
                                    anchors.verticalCenter: capabilityName.verticalCenter
                                    name: capability.modelData.present ? "check" : "close"
                                    size: 12
                                    color: capability.modelData.present ? Theme.okText : Theme.badText
                                }
                            }
                        }
                    }

                    Rectangle { objectName: "settingsRule"; Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        objectName: "settingsHint"
                        font.pixelSize: 12
                        color: Theme.dim
                        text: qsTr("Leave the override empty to use the FFmpeg found automatically. Set it to use a specific FFmpeg executable instead.")
                    }

                    RowLayout {
                        Layout.fillWidth: true

                        TextField {
                            Layout.fillWidth: true
                            text: config ? config.ffmpegPath : ""
                            placeholderText: qsTr("Auto-detect")
                            readOnly: true
                        }

                        Button {
                            text: qsTr("Browse...")
                            onClicked: ffmpegFileDialog.open()
                        }

                        Button {
                            text: qsTr("Clear")
                            enabled: config !== null && config.ffmpegPath !== ""
                            onClicked: {
                                if (config)
                                    config.ffmpegPath = ""
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    FileDialog {
        id: ffmpegFileDialog
        title: qsTr("Select FFmpeg Executable")
        onAccepted: {
            if (config) {
                // The Config setter persists eagerly; FfmpegInfo pushes the
                // override into FFmpegProbe and re-probes asynchronously.
                config.ffmpegPath = mainWindow.urlToLocalFile(selectedFile.toString())
            }
        }
    }

    FolderDialog {
        id: templateDirDialog
        title: qsTr("Select Template Directory")
        currentFolder: config ? mainWindow.localFileToUrl(config.templateDirectory) : ""
        onAccepted: {
            if (config) {
                // OverlayEditor listens to templateDirectoryChanged and
                // refreshes the generator's template list + its ComboBox.
                config.templateDirectory = mainWindow.urlToLocalFile(selectedFolder.toString())
            }
        }
    }
}
