import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Unabara.Core 1.0
import UnabaraTheme

// Right-side inspector for the Video tab (PR A5). Three collapsible
// sections, mirroring the tab-0/1 editor sidebars: Clip (active clip
// metadata), Sync (SyncSection — the sync workflow moved out of the
// player), and Colour (ColorPanel — track C's grading controls).
// Reads the `clipList` context property directly (same pattern as
// ClipStrip); main.qml wires the clip/dive/offset/position inputs and the
// syncOffsetComputed output.
Item {
    id: root

    // Active clip (clipList.activeClip) and current dive, bound in main.qml.
    property var videoClip: null
    property var dive: null
    // Mirror of the Timeline facade's videoOffset (dive time at clip t=0).
    property double videoOffset: 0
    // Player position in seconds (VideoSyncPlayer.videoPositionSeconds).
    property double videoPositionSeconds: 0

    // Manual sync gesture from the Sync section; main.qml routes it to the
    // Timeline facade (which attributes the write as SyncSource.Manual).
    signal syncOffsetComputed(double offset)
    // Bulk camera-profile apply summary, relayed from SyncSection for the
    // main-window toast (main.qml owns the toast).
    signal profileApplied(string profileName, int clipCount)

    implicitHeight: mainColumn.implicitHeight
    implicitWidth: 400

    // What's New "Show me" support, as OverlayEditor.showMeTarget(): open
    // the section an entry points at (without the slide — the flash frames
    // its final geometry) and hand it back to main.qml.
    function showMeTarget(name) {
        switch (name) {
        case "video_sync_section":
            syncSection.expandNow()
            return syncSection
        case "video_colour_section":
            colourSection.expandNow()
            return colourSection
        }
        return null
    }

    readonly property bool hasClip: videoClip !== null
    // The panel's width decides two row forms (the inspector fills its
    // SidePanel: width = panel width). Under a 320 px panel the percent
    // fields go two per row; under 400 px (the default width) the LUT and
    // anchor rows of Colour take two lines.
    readonly property bool narrow: width < 320
    readonly property bool wideRows: width >= 400
    // Overlay Positions is locked while the clip's probe is in flight (see
    // VideoClip.overlayLayoutEditable).
    readonly property bool overlayEditable: videoClip ? videoClip.overlayLayoutEditable : false

    // 10-bit or HDR-transfer sources render through an 8-bit SDR pipeline in
    // v0.4 (plan risk list) — surface that on the clip, not at export time.
    readonly property bool hdrSource: hasClip
                                      && (videoClip.bitDepth > 8
                                          || videoClip.colorTransfer === "smpte2084"
                                          || videoClip.colorTransfer === "arib-std-b67")

    // mm:ss — same formatting as the clip strip's duration label.
    function formatDuration(seconds) {
        var s = Math.max(0, Math.floor(seconds))
        var m = Math.floor(s / 60)
        var ss = s % 60
        return m + ":" + (ss < 10 ? "0" : "") + ss
    }

    // Embedded timecode is seconds-of-day; show it as HH:MM:SS.
    function formatTimecode(secondsOfDay) {
        if (secondsOfDay < 0)
            return qsTr("none")
        var s = Math.floor(secondsOfDay)
        var h = Math.floor(s / 3600)
        var m = Math.floor((s % 3600) / 60)
        var ss = s % 60
        function pad(v) { return (v < 10 ? "0" : "") + v }
        return pad(h) + ":" + pad(m) + ":" + pad(ss)
    }

    function tagOrUntagged(tag) {
        return tag && tag !== "" ? tag : qsTr("untagged")
    }

    // ── Overlay Positions helpers (Loïc's request) ───────────────────────
    // The fields edit videoClip.overlayLayoutMap (normalized rects) in
    // percent and commit through clipList.commitOverlayLayout — the ONE
    // layout channel; the player re-applies via overlayLayoutChanged, so no
    // player wiring. During a handle drag the fields show the last
    // committed values and refresh on release (gesture-commit contract).

    function overlayPct(overlay, key) {
        if (!videoClip)
            return 0
        var m = videoClip.overlayLayoutMap[overlay]
        return (m && m[key] !== undefined) ? m[key] * 100 : 0
    }

    function commitOverlayField(overlay, key, percent) {
        if (!videoClip || !overlayEditable)
            return
        var map = videoClip.overlayLayoutMap
        var dc = Object.assign({}, map.diveComputer)
        var dp = Object.assign({}, map.diveProfile)
        var target = (overlay === "diveComputer") ? dc : dp
        target[key] = percent / 100
        // No clamping here: OverlayPlacement::fromVariantMap clamps at the
        // parse boundary (the ONE enforcement site — a grown W/H pulls X/Y
        // back in range there), and the committed model values re-display
        // into the fields.
        clipList.commitOverlayLayout(videoClip,
                                     { diveComputer: dc, diveProfile: dp })
    }

    function resetOverlayPositions() {
        if (!videoClip || !overlayEditable)
            return
        var defs = clipList.defaultOverlayLayout()
        var cur = videoClip.overlayLayoutMap
        // Rects reset; visibility is clip state and stays.
        defs.diveComputer.visible = cur.diveComputer.visible
        defs.diveProfile.visible = cur.diveProfile.visible
        clipList.commitOverlayLayout(videoClip, defs)
    }

    // ONE derivation for template display names, shared with the template
    // list and main.qml's template-colors dialog.
    function templateDisplayName() {
        var p = config.activeTemplatePath
        return p ? overlayGenerator.templateDisplayName(p) : ""
    }

    ColumnLayout {
        id: mainColumn
        anchors.fill: parent
        // Sections touch, each ending in its own rule (as on tabs 0/1).
        spacing: 0

        // ── Clip: metadata of the active clip ────────────────────────────
        CollapsibleSection {
            title: qsTr("Clip")
            Layout.fillWidth: true
            // First-run defaults (item J): Clip and Sync collapsed, Colour
            // expanded. Stored ui/sections/video_* states still win.
            expanded: false
            settingsKey: "video_clip"

            Label {
                objectName: "inspectorHint"
                visible: !root.hasClip
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.dim
                font.pixelSize: 12
                text: qsTr("No clip selected — import or select a video in the strip above the player.")
            }

            ColumnLayout {
                visible: root.hasClip
                Layout.fillWidth: true
                spacing: 8

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    RowLabel { text: qsTr("Name") }

                    // Editable display name — same write path as the clip
                    // strip's inline rename. Typing breaks the live binding
                    // (user value wins); committing restores it.
                    TextField {
                        id: nameField
                        Layout.fillWidth: true
                        text: root.videoClip ? root.videoClip.displayName : ""
                        onEditingFinished: {
                            var trimmed = text.trim()
                            if (root.videoClip && trimmed.length > 0
                                    && trimmed !== root.videoClip.displayName)
                                root.videoClip.displayName = trimmed
                            // Re-establish the live binding (clip switches
                            // and strip renames must keep updating us).
                            text = Qt.binding(function() {
                                return root.videoClip ? root.videoClip.displayName : ""
                            })
                        }
                        // Escape cancels, like the clip strip's inline
                        // rename: restore the binding (discarding the
                        // edit) and drop focus so editingFinished's
                        // trimmed === displayName guard makes the commit
                        // a no-op.
                        Keys.onEscapePressed: {
                            text = Qt.binding(function() {
                                return root.videoClip ? root.videoClip.displayName : ""
                            })
                            focus = false
                        }
                    }
                }

                // The clip's facts (mock .kv): the key in the 112 px label
                // column, dim, 12 px; the value fills and elides, in the
                // number face (the Path in the UI face: not a number).
                // Plain Labels, not RowLabels: a read-only grid keeps its
                // rows text-high.
                GridLayout {
                    id: kvGrid
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 6

                    Label { objectName: "kvKey"; text: qsTr("Path"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvPath"
                        Layout.fillWidth: true
                        text: root.videoClip ? root.videoClip.path : ""
                        elide: Text.ElideMiddle
                        font.pixelSize: 12
                        ToolTip.visible: pathHoverArea.containsMouse
                        ToolTip.delay: 300
                        ToolTip.text: text
                        MouseArea {
                            id: pathHoverArea
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                    }

                    Label { objectName: "kvKey"; text: qsTr("Duration"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip && root.videoClip.durationSeconds > 0
                              ? root.formatDuration(root.videoClip.durationSeconds)
                              : "--:--"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Resolution"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip && root.videoClip.width > 0
                              ? root.videoClip.width + " × " + root.videoClip.height
                              : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Frame rate"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    // No trailing filler: it would add one more spacing and
                    // push the row past a 280 px panel. The value takes no
                    // more than its text, so the pill sits right after it.
                    // Rounded UP: the layout hands out whole pixels, and a
                    // cap at the fractional text width (45.28 px for
                    // "30 fps") left 45 px and elided the value.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            objectName: "kvValue"
                            Layout.fillWidth: true
                            Layout.maximumWidth: Math.ceil(implicitWidth)
                            elide: Text.ElideRight
                            font.family: Theme.numFamily
                            font.pixelSize: Theme.numPx
                            text: root.videoClip && root.videoClip.fps > 0
                                  ? qsTr("%1 fps").arg(Number(root.videoClip.fps.toFixed(3)))
                                  : "—"
                        }

                        // Plan risk list: VFR footage drifts against the
                        // constant-rate overlay math — warn on the clip.
                        // A pill (mock .pill): frame and text in warnText,
                        // the UI face (the "⚠" exists only in DejaVu Sans).
                        Rectangle {
                            objectName: "vfrPill"
                            // The "assumed" badge below says more; never both.
                            visible: root.videoClip
                                     ? root.videoClip.vfr && !root.videoClip.fpsAssumed
                                     : false
                            implicitWidth: vfrText.implicitWidth + 12
                            implicitHeight: 17
                            radius: height / 2
                            color: "transparent"
                            border.width: 1
                            border.color: Theme.warnText
                            Label {
                                id: vfrText
                                anchors.centerIn: parent
                                text: qsTr("⚠ VFR")
                                color: Theme.warnText
                                font.family: Theme.uiFamily
                                font.pixelSize: 10
                            }
                            ToolTip.visible: vfrHoverArea.containsMouse
                            ToolTip.delay: 300
                            ToolTip.text: qsTr("Variable frame rate — overlay sync can drift over the clip's length.")
                            MouseArea {
                                id: vfrHoverArea
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                            }
                        }

                        // The file gave no usable frame rate at all: the
                        // rate shown is a stand-in (VideoClip.fpsAssumed).
                        Rectangle {
                            objectName: "assumedPill"
                            visible: root.videoClip ? root.videoClip.fpsAssumed : false
                            implicitWidth: assumedText.implicitWidth + 12
                            implicitHeight: 17
                            radius: height / 2
                            color: "transparent"
                            border.width: 1
                            border.color: Theme.warnText
                            Label {
                                id: assumedText
                                anchors.centerIn: parent
                                text: qsTr("⚠ assumed")
                                color: Theme.warnText
                                font.family: Theme.uiFamily
                                font.pixelSize: 10
                            }
                            ToolTip.visible: assumedFpsHoverArea.containsMouse
                            ToolTip.delay: 300
                            ToolTip.text: qsTr("This file does not report a frame rate (its frames are irregularly timed), so %1 fps is assumed. Exports of this clip run at that rate, and overlay sync can drift over the clip's length. Re-encoding the file at a constant frame rate before importing it avoids both.")
                                              .arg(root.videoClip ? Number(root.videoClip.fps.toFixed(3)) : "")
                            MouseArea {
                                id: assumedFpsHoverArea
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                            }
                        }
                    }

                    Label { objectName: "kvKey"; text: qsTr("Codec"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip && root.videoClip.codec !== ""
                              ? root.videoClip.codec : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Pixel format"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip && root.videoClip.pixFmt !== ""
                              ? qsTr("%1 (%2-bit)").arg(root.videoClip.pixFmt)
                                                   .arg(root.videoClip.bitDepth)
                              : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Colour space"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip ? root.tagOrUntagged(root.videoClip.colorSpace) : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Transfer"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip ? root.tagOrUntagged(root.videoClip.colorTransfer) : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Primaries"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip ? root.tagOrUntagged(root.videoClip.colorPrimaries) : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Range"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip ? root.tagOrUntagged(root.videoClip.colorRange) : "—"
                    }

                    Label { objectName: "kvKey"; text: qsTr("Created"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        // The locale's short date and time, local time
                        // ("2/28/26 10:41 AM" in en_US). Not
                        // Qt.formatDateTime(d, Locale.ShortFormat): that
                        // reads ShortFormat (1) as Qt.ISODate.
                        text: root.videoClip && root.videoClip.creationTimeSecs >= 0
                              ? root.videoClip.creationTimeUtc.toLocaleString(Qt.locale(), Locale.ShortFormat)
                              : qsTr("none")
                    }

                    Label { objectName: "kvKey"; text: qsTr("Timecode"); color: Theme.dim; font.pixelSize: 12; Layout.preferredWidth: 112; Layout.minimumWidth: 112; Layout.maximumWidth: 112 }
                    Label {
                        objectName: "kvValue"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        text: root.videoClip
                              ? root.formatTimecode(root.videoClip.embeddedTimecode)
                              : qsTr("none")
                    }
                }

                Label {
                    objectName: "hdrNote"
                    visible: root.hdrSource
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.warnText
                    font.pixelSize: 12
                    text: qsTr("10-bit/HDR source — exported as 8-bit SDR in v0.4")
                }

                // The probe error: the warning icon carries the colour
                // (badText fails as text on the dark panels), the message
                // reads in the text colour.
                RowLayout {
                    visible: root.videoClip
                             ? root.videoClip.probeState === VideoClip.Failed : false
                    Layout.fillWidth: true
                    spacing: 6

                    UIcon {
                        objectName: "probeErrorIcon"
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 2
                        name: "warning"
                        size: 12
                        color: Theme.badText
                    }
                    Label {
                        objectName: "probeErrorText"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.text
                        font.pixelSize: 12
                        text: root.videoClip && root.videoClip.probeError !== ""
                              ? root.videoClip.probeError
                              : qsTr("Could not read video metadata")
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    CheckBox {
                        id: enabledCheck
                        text: qsTr("Enabled")
                        onToggled: {
                            if (root.videoClip)
                                root.videoClip.enabled = checked
                        }
                    }
                    // Clicking a CheckBox writes `checked` imperatively,
                    // which would kill a plain binding — and the strip's
                    // context menu can toggle this same clip. A Binding
                    // element re-asserts on every model change.
                    Binding {
                        target: enabledCheck
                        property: "checked"
                        value: root.videoClip ? root.videoClip.enabled : false
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        text: qsTr("Remove")
                        onClicked: clipList.removeClip(clipList.activeIndex)
                    }
                }
            }
        }

        // ── Sync: workflow moved out of VideoSyncPlayer (PR A5) ──────────
        CollapsibleSection {
            id: syncSection
            title: qsTr("Sync")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "video_sync"

            SyncSection {
                Layout.fillWidth: true
                videoClip: root.videoClip
                dive: root.dive
                videoOffset: root.videoOffset
                videoPositionSeconds: root.videoPositionSeconds
                onSyncOffsetComputed: function(offset) {
                    root.syncOffsetComputed(offset)
                }
                onProfileApplied: function(profileName, clipCount) {
                    root.profileApplied(profileName, clipCount)
                }
            }
        }

        // ── Overlay Positions: numeric placement (Loïc's request) ────────
        CollapsibleSection {
            title: qsTr("Overlay Positions")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "video_overlay_positions"

            Label {
                objectName: "inspectorHint"
                visible: !root.hasClip
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.dim
                font.pixelSize: 12
                text: qsTr("No clip selected — import or select a video to place overlays.")
            }

            // Scope hint: makes the two-layer placement memory visible at
            // the exact place numbers are typed.
            Label {
                objectName: "inspectorHint"
                visible: root.hasClip
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.dim
                font.pixelSize: 12
                text: root.templateDisplayName() !== ""
                      ? qsTr("Applies to this dive's matching clips and is remembered for template \"%1\".").arg(root.templateDisplayName())
                      : qsTr("Applies to this dive's matching clips.")
            }

            // The two captions are hints (mock .hint), not headings.
            Label {
                objectName: "positionsCaption"
                visible: root.hasClip
                Layout.fillWidth: true
                text: qsTr("Dive Computer (% of frame)")
                color: Theme.dim
                font.pixelSize: 12
            }

            // Mock .pct: four equal cells, a dim letter and its field
            // (Theme.off with the grid: locked while the probe is in
            // flight). Two per row under a 320 px panel.
            GridLayout {
                objectName: "positionsGrid"
                visible: root.hasClip
                enabled: root.overlayEditable
                Layout.fillWidth: true
                columns: root.narrow ? 2 : 4
                columnSpacing: 10
                rowSpacing: 8
                uniformCellWidths: true

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("X")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveComputer", "x")
                        maxPercent: 100 - root.overlayPct("diveComputer", "w")
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveComputer", "x", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("Y")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveComputer", "y")
                        maxPercent: 100 - root.overlayPct("diveComputer", "h")
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveComputer", "y", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("W")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveComputer", "w")
                        minPercent: 5
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveComputer", "w", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("H")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveComputer", "h")
                        minPercent: 5
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveComputer", "h", percent)
                        }
                    }
                }
            }

            Label {
                objectName: "positionsCaption"
                visible: root.hasClip
                Layout.fillWidth: true
                text: qsTr("Dive Profile (% of frame)")
                color: Theme.dim
                font.pixelSize: 12
            }

            GridLayout {
                objectName: "positionsGrid"
                visible: root.hasClip
                enabled: root.overlayEditable
                Layout.fillWidth: true
                columns: root.narrow ? 2 : 4
                columnSpacing: 10
                rowSpacing: 8
                uniformCellWidths: true

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("X")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveProfile", "x")
                        maxPercent: 100 - root.overlayPct("diveProfile", "w")
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveProfile", "x", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("Y")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveProfile", "y")
                        maxPercent: 100 - root.overlayPct("diveProfile", "h")
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveProfile", "y", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("W")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveProfile", "w")
                        minPercent: 5
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveProfile", "w", percent)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        objectName: "positionsLetter"
                        text: qsTr("H")
                        color: enabled ? Theme.dim : Theme.off
                    }
                    PercentField {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 40
                        modelValue: root.overlayPct("diveProfile", "h")
                        minPercent: 5
                        onCommitted: function(percent) {
                            root.commitOverlayField("diveProfile", "h", percent)
                        }
                    }
                }
            }

            RowLayout {
                visible: root.hasClip
                Layout.fillWidth: true

                Item { Layout.fillWidth: true }

                Button {
                    enabled: root.overlayEditable
                    text: qsTr("Reset positions")
                    onClicked: root.resetOverlayPositions()
                }
            }
        }

        // ── Colour: track C grading controls (PR C2) ─────────────────────
        CollapsibleSection {
            id: colourSection
            title: qsTr("Colour")
            Layout.fillWidth: true
            expanded: true
            settingsKey: "video_colour"

            ColorPanel {
                Layout.fillWidth: true
                oneLineRows: root.wideRows
                narrow: root.narrow
            }
        }

        Item { Layout.fillHeight: true }
    }
}
