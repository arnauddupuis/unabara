import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Unabara.UI 1.0
import UnabaraTheme

Item {
    id: root
    
    property alias currentTime: timeline.currentTime
    // Expose the timeline object and its properties
    property alias timeline: timeline
    property alias visibleStartTime: timeline.startTime
    property alias visibleEndTime: timeline.endTime
    
    // References to video properties
    property alias videoPath: timeline.videoPath
    property alias videoDuration: timeline.videoDuration
    property alias videoOffset: timeline.videoOffset

    // Height of the header bar — also the pane's height when collapsed
    // (main.qml's timelineArea reads it: one source for both).
    readonly property int barHeight: 38

    // True while the Video tab is active with a video loaded. In this
    // mode the red cursor is driven by video playback (cursorTime = videoPos +
    // videoOffset), so clicking the timeline must NOT seek the cursor — that
    // would clobber the derived position. Dragging the zone/cursor still adjusts
    // videoOffset (the sync gesture).
    property bool videoSyncMode: false

    // Manual, session-only collapse: hides the canvas + data readout, leaving
    // the header row. Deliberately not persisted and never set
    // programmatically — the timeline is central to navigation and video
    // sync, so every session starts expanded and only the user's click on
    // the header chevron collapses it.
    property bool collapsed: false

    // Config's unit system (0 metric, 1 imperial): every value the timeline
    // shows that has one (depths, temperature, pressures) is formatted in
    // C++ in it (Timeline's format* / depthAxisTicks over Units), and
    // follows a switch at once.
    readonly property int unitSystem: typeof config !== "undefined" ? config.unitSystem : 0

    // Slim, icon-only header buttons (28 x 26, dim glyph: the mock's .ibtn).
    component TimelineButton: ToolButton {
        padding: 4
        implicitHeight: 26
        icon.width: 16
        icon.height: 16
        icon.color: Theme.dim
        ToolTip.visible: hovered
        ToolTip.delay: 500
        // Icon-only: the tooltip text is the button's name for assistive
        // technology.
        Accessible.name: ToolTip.text
    }

    // Reference to C++ Timeline object. Its videoPath/videoOffset/
    // videoDuration properties are a facade over clipList's active clip
    // (PR A2) — same names/signals, data lives on the VideoClip.
    Timeline {
        id: timeline
        diveData: mainWindow.currentDive
        clipModel: clipList
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        
        // Header bar for the timeline controls. No fill of its own: the
        // pane's Theme.panel shows through (the mock's .tl-bar). No top rule
        // either — the SplitView handle above the pane is that rule.
        Item {
            objectName: "timelineBar"
            Layout.fillWidth: true
            Layout.preferredHeight: root.barHeight

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 2

                // Collapse chevron, from the same icon set as the buttons.
                TimelineButton {
                    icon.name: root.collapsed ? "chevron-right" : "chevron-down"
                    ToolTip.text: root.collapsed ? qsTr("Show the timeline")
                                                 : qsTr("Hide the timeline")
                    onClicked: root.collapsed = !root.collapsed
                }

                TimelineButton {
                    icon.name: "go-first"
                    ToolTip.text: qsTr("Go to Start")
                    onClicked: timeline.goToStart()
                }

                TimelineButton {
                    icon.name: "go-previous"
                    ToolTip.text: qsTr("Move Left")
                    onClicked: timeline.moveLeft()
                }

                TimelineButton {
                    icon.name: "zoom-out"
                    ToolTip.text: qsTr("Zoom Out")
                    onClicked: timeline.zoomOut()
                }

                TimelineButton {
                    icon.name: "zoom-original"
                    ToolTip.text: qsTr("Reset Zoom")
                    onClicked: timeline.resetZoom()
                }

                TimelineButton {
                    icon.name: "zoom-in"
                    ToolTip.text: qsTr("Zoom In")
                    onClicked: timeline.zoomIn()
                }

                TimelineButton {
                    icon.name: "go-next"
                    ToolTip.text: qsTr("Move Right")
                    onClicked: timeline.moveRight()
                }

                TimelineButton {
                    icon.name: "go-last"
                    ToolTip.text: qsTr("Go to End")
                    onClicked: timeline.goToEnd()
                }

                Item { Layout.fillWidth: true }

                // The clock: a dim caption, 8 px, then the readout in the
                // number face (size, weight and colour are Theme's clock*
                // tokens), both on one baseline.
                Label {
                    text: qsTr("Time")
                    color: Theme.dim
                    font.pixelSize: 12
                    Layout.alignment: Qt.AlignBaseline
                    Layout.rightMargin: 6   // + the row's 2 px spacing = 8
                }

                Label {
                    objectName: "timelineClock"
                    text: formatTime(timeline.currentTime)
                    color: Theme.clockColor
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.clockPx
                    font.weight: Theme.clockWeight
                    Layout.alignment: Qt.AlignBaseline

                    function formatTime(seconds) {
                        let mins = Math.floor(seconds / 60)
                        let secs = Math.floor(seconds % 60)
                        return mins + ":" + (secs < 10 ? "0" : "") + secs
                    }
                }

                // Explicit sync-mode hint: the only prior signal was the
                // resize cursor over the video band, which is easy to miss.
                // It gives way first when the window narrows: fillWidth with
                // a zero minimum lets it shrink and elide, and the maximum
                // (its own width, at most 360) keeps it from taking room off
                // the two spacers, so the clock does not move.
                Label {
                    visible: root.videoSyncMode
                    text: qsTr("cursor follows video — drag the orange band to sync")
                    color: Theme.videoText
                    font.italic: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.maximumWidth: Math.min(360, Math.ceil(implicitWidth))
                    Layout.leftMargin: 12
                    Layout.alignment: Qt.AlignBaseline
                }

                Item { Layout.fillWidth: true }
                
                // Video offset controls (visible when video is loaded)
                RowLayout {
                    spacing: 5
                    visible: timeline.videoPath !== ""
                    
                    Label {
                        text: qsTr("Video Offset")
                        color: Theme.dim
                    }
                    
                    // Whole-second view of the active clip's syncOffset (a
                    // double — timecode auto-sync yields fractions).
                    //
                    // Write contract (the old flag + 50 ms timer echo
                    // suppression lost typed input — see the follow-up plan):
                    //  - ONLY user edits write timeline.videoOffset, and a
                    //    facade write marks the clip SyncSource::Manual:
                    //    arrow clicks commit per step via valueModified
                    //    (the mouse wheel does not step: our style ignores
                    //    it); typed text commits on Enter or
                    //    focus-out (commitText), never per keystroke. The
                    //    focus gate matters under the KDE desktop style,
                    //    whose editable field sets value AND emits
                    //    valueModified on every acceptable keystroke
                    //    ("-3" of "-3723").
                    //  - A commit writes only when the entered whole second
                    //    differs from the displayed rounding, so a bare
                    //    focus-out can't shave a stored sub-second fraction.
                    //  - Facade echoes (auto-sync, camera profile, restore,
                    //    our own writes) only re-display via showOffset():
                    //    programmatic value writes never emit valueModified,
                    //    so they can't write back. No flag, no timer.
                    SpinBox {
                        id: videoOffsetSpinBox
                        from: -18000
                        to: 18000
                        editable: true
                        Layout.maximumHeight: 28
                        // Any whole number of up to nine digits may be
                        // typed: the style's validator does not bound it
                        // by from / to (a bounded one refused the keystroke
                        // that made "-18001" of "-1800", committed as
                        // such); commitText() clamps it to from..to.

                        // Every style's contentItem is a TextInput (the KDE
                        // style's T.TextField derives from it).
                        readonly property TextInput field: contentItem as TextInput
                        // The exact offset currently displayed; facade
                        // re-emits of an unchanged offset (refreshActiveClip
                        // fires on any clip-model change) are ignored so they
                        // can't wipe text the user is still typing.
                        property real shownOffset: 0

                        function showOffset() {
                            shownOffset = timeline.videoOffset
                            value = Math.round(shownOffset)
                            // Re-sync the text even when value didn't change
                            // (declined/invalid/no-op entry left stale text):
                            // re-installing the style's own text binding
                            // re-evaluates it.
                            // The explicit assignment matters: while the user
                            // types, displayText mirrors the typed text, so
                            // re-binding alone would re-evaluate to the stale
                            // text whenever `value` did not change (a clip
                            // switch between two clips at the same offset —
                            // every fresh clip sits at 0) and the next focus
                            // loss would commit it onto the new clip.
                            if (field) {
                                field.text = textFromValue(value, locale)
                                field.text = Qt.binding(function() {
                                    return videoOffsetSpinBox.displayText
                                })
                            }
                        }

                        function commitOffset(seconds) {
                            if (!isNaN(seconds) && seconds !== Math.round(timeline.videoOffset))
                                timeline.videoOffset = seconds
                            showOffset()
                        }

                        // No group separators ("-3 723" under Fusion in
                        // some locales); the KDE style already omits them.
                        textFromValue: function(value, locale) {
                            return Number(value).toLocaleString(locale, 'f', 0)
                                    .split(locale.groupSeparator).join("")
                        }

                        // Unparseable text ("" or a lone "-") means "keep the
                        // current offset". The default throws (or yields
                        // NaN), which SpinBox's own focus-out update turns
                        // into 0 — a lone "-" then committed a 0 offset.
                        valueFromText: function(text, locale) {
                            var v = NaN
                            try {
                                v = Number.fromLocaleString(locale, text)
                            } catch (e) {
                                v = NaN
                            }
                            return isNaN(v) ? Math.round(timeline.videoOffset) : v
                        }

                        function commitText() {
                            // Non-acceptable text only re-syncs the display.
                            var v = (field && field.acceptableInput)
                                    ? Math.max(from, Math.min(to, Math.round(valueFromText(field.text, locale))))
                                    : NaN
                            commitOffset(v)
                        }

                        Component.onCompleted: showOffset()

                        onValueModified: {
                            // While the field has focus, value moves with
                            // typing (KDE style) — defer to commitText().
                            // The up/down.pressed escape covers keyboard
                            // Up/Down and press-and-hold auto-repeat, which
                            // emit while pressed is still true; a single
                            // indicator CLICK clears pressed before emitting
                            // and is committed by the release-edge handlers
                            // below instead.
                            if (!field || !field.activeFocus || up.pressed || down.pressed)
                                commitOffset(value)
                        }

                        // Single indicator click while the text field keeps
                        // focus: Qt clears up/down.pressed BEFORE emitting
                        // valueModified on release, so the focus gate above
                        // would defer it and the preview would lag the
                        // display. Commit on the release edge, but only when
                        // the step really changed the whole second — a
                        // cancelled press (drag off the arrow) must not wipe
                        // text the user is still typing via showOffset().
                        Connections {
                            target: videoOffsetSpinBox.up
                            function onPressedChanged() {
                                var sb = videoOffsetSpinBox
                                if (!sb.up.pressed && sb.field && sb.field.activeFocus
                                        && sb.value !== Math.round(timeline.videoOffset))
                                    sb.commitOffset(sb.value)
                            }
                        }
                        Connections {
                            target: videoOffsetSpinBox.down
                            function onPressedChanged() {
                                var sb = videoOffsetSpinBox
                                if (!sb.down.pressed && sb.field && sb.field.activeFocus
                                        && sb.value !== Math.round(timeline.videoOffset))
                                    sb.commitOffset(sb.value)
                            }
                        }

                        Connections {
                            target: timeline
                            function onVideoOffsetChanged() {
                                if (timeline.videoOffset !== videoOffsetSpinBox.shownOffset)
                                    videoOffsetSpinBox.showOffset()
                            }
                            // A clip switch is never an echo: re-display
                            // unconditionally, wiping any half-typed text so
                            // it can't commit onto the NEW clip (the equal-
                            // offset case would otherwise slip past the
                            // shownOffset guard above).
                            function onActiveClipChanged() {
                                videoOffsetSpinBox.showOffset()
                            }
                        }

                        Connections {
                            target: videoOffsetSpinBox.field
                            function onEditingFinished() {
                                videoOffsetSpinBox.commitText()
                            }
                            // editingFinished needs acceptable input; this
                            // also restores the display after "" or "-".
                            function onActiveFocusChanged() {
                                if (!videoOffsetSpinBox.field.activeFocus)
                                    videoOffsetSpinBox.commitText()
                            }
                        }
                    }
                    
                    Label {
                        text: qsTr("sec")
                        color: Theme.dim
                    }
                }
            }
        }
        
        // The chart: a framed sunken well, 20 px in from the pane's sides,
        // directly under the bar (the mock's .chart). The Canvas sits 1 px
        // inside the frame; everything drawn AND hit-tested is in the
        // Canvas's own coordinates (bandRangesPx reads depthCanvas.width).
        Rectangle {
            id: chartFrame
            objectName: "timelineChart"
            visible: !root.collapsed
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            color: Theme.sunken
            border.width: 1
            border.color: Theme.border

            // Draw the depth profile
            Canvas {
                id: depthCanvas
                objectName: "timelineCanvas"
                anchors.fill: parent
                anchors.margins: 1

                property var timelineData: []

                // Per-clip timeline bands (clipList.bandData()), refreshed
                // off the clip model's signals. Each entry carries path,
                // displayName, start, end, enabled, active, synced,
                // probeState, plus (follow-up K) outOfDive, stacked and
                // visualStart/visualEnd — see ClipListModel::bandData().
                property var clipBands: []

                function refreshBands() {
                    clipBands = clipList.bandData()
                    requestPaint()
                }

                // Pixel-space geometry for all bands, shared by onPaint and
                // the mouse hit-testing so the clickable regions always
                // match what is drawn. A clip whose duration is still
                // unknown (probe pending or failed, player duration not in
                // yet) keeps the historical provisional length: 5 minutes
                // or half the visible range.
                //
                // Stacked bands (clip FULLY outside the dive, follow-up K)
                // are drawn at the C++-assigned slot [visualStart,
                // visualEnd] — never recomputed here, so slots can't drift
                // from what the model laid out — and are listed FIRST: the
                // inactive paint pass is ascending and the inactive hit-test
                // descending, so a real band sharing pixels with a stacked
                // one always paints on top AND wins the click.
                function bandRangesPx() {
                    var ranges = []
                    var timeRange = timeline.endTime - timeline.startTime
                    if (timeRange <= 0)
                        return ranges
                    var w = depthCanvas.width
                    for (var pass = 0; pass < 2; pass++) {
                        for (var i = 0; i < clipBands.length; i++) {
                            var b = clipBands[i]
                            if ((pass === 0) !== b.stacked)
                                continue
                            var t0, t1, provisional
                            if (b.stacked) {
                                t0 = b.visualStart
                                t1 = b.visualEnd
                                provisional = b.end - b.start <= 0
                            } else {
                                var dur = b.end - b.start
                                provisional = dur <= 0
                                if (provisional)
                                    dur = Math.min(300, timeRange / 2)
                                t0 = b.start
                                t1 = b.start + dur
                            }
                            ranges.push({
                                index: i,
                                startX: ((t0 - timeline.startTime) / timeRange) * w,
                                endX: ((t1 - timeline.startTime) / timeRange) * w,
                                // Dive time of the band's drawn left edge:
                                // the drag origin for a stacked band.
                                visualStartTime: t0,
                                active: b.active,
                                enabled: b.enabled,
                                stacked: b.stacked,
                                outOfDive: b.outOfDive,
                                name: b.displayName,
                                duration: provisional ? -1 : b.end - b.start
                            })
                        }
                    }
                    return ranges
                }

                // A band's rectangle: square corners, 1 px in from the
                // chart's top and bottom (the mock). Fill, hatch clip and
                // stroke share it; `inset` pulls it in by half the stroke
                // width so the stroke stays inside the band.
                function bandPath(ctx, x0, x1, height, inset) {
                    ctx.beginPath()
                    ctx.rect(x0 + inset, 1 + inset, x1 - x0 - 2 * inset, height - 2 - 2 * inset)
                }

                // One clip band, in the video colour: the active band at a
                // stronger fill and a 2 px edge, inactive ones lighter with
                // a 1 px edge; a disabled clip is drawn in Theme.off.
                // The edge and the hatch are Theme.videoText, not the
                // mock's Theme.video: the same orange in dark schemes, a
                // darker one in light ones, where #ff8c00 on the white
                // ground is 2.3:1. The label is 11 px in the UI face (the
                // mock: 10 px number face) — a clip name is free text, and
                // U+26A0 exists only in DejaVu.
                // A STACKED band (clip fully outside the dive, drawn at a
                // placeholder slot — not a real sync) has half the fill and
                // is diagonally hatched, dash-outlined and labelled
                // "UNPLACED", so it can never pass for a synced position.
                // A band only PARTLY outside keeps its real look plus a ⚠
                // label prefix.
                //
                // labelMinX: the right edge of the depth-label column. A
                // band label never starts left of it — a stacked slot always
                // begins at x = 0, exactly where the depth labels are, and
                // the two texts would overprint each other.
                function drawBand(ctx, x0, x1, height, band, labelMinX) {
                    // Whole pixels: a 1 px edge on a pixel boundary stays one
                    // crisp pixel (hit-testing keeps the unrounded edges,
                    // half a pixel away at most).
                    x0 = Math.round(x0)
                    x1 = Math.max(x0 + 1, Math.round(x1))
                    var fill, stroke, labelColor, hatch
                    if (!band.enabled) {
                        fill = Qt.alpha(Theme.off, 0.15)
                        stroke = Theme.off
                        labelColor = Theme.dim
                        hatch = Qt.alpha(Theme.off, 0.35)
                    } else {
                        var fillAlpha = band.active ? 0.26 : 0.14
                        fill = Qt.alpha(Theme.video, band.stacked ? fillAlpha / 2 : fillAlpha)
                        stroke = Theme.videoText
                        labelColor = Theme.text
                        hatch = Qt.alpha(Theme.videoText, band.active ? 0.45 : 0.25)
                    }
                    var lineWidth = band.active ? 2 : 1

                    depthCanvas.bandPath(ctx, x0, x1, height, 0)
                    ctx.fillStyle = fill
                    ctx.fill()

                    if (band.stacked) {
                        // Diagonal hatching clipped to the band.
                        ctx.save()
                        depthCanvas.bandPath(ctx, x0, x1, height, 0)
                        ctx.clip()
                        ctx.strokeStyle = hatch
                        ctx.lineWidth = 1.5
                        ctx.beginPath()
                        var step = 10
                        for (var hx = x0 - height; hx < x1; hx += step) {
                            ctx.moveTo(hx, height)
                            ctx.lineTo(hx + height, 0)
                        }
                        ctx.stroke()
                        ctx.restore()
                    }

                    depthCanvas.bandPath(ctx, x0, x1, height, lineWidth / 2)
                    ctx.strokeStyle = stroke
                    ctx.lineWidth = lineWidth
                    ctx.lineJoin = "miter"   // square corners (the curve leaves it "round")
                    if (band.stacked)
                        ctx.setLineDash([6, 4])
                    ctx.stroke()
                    if (band.stacked)
                        ctx.setLineDash([])

                    var labelX = Math.max(x0 + 6, labelMinX)
                    if (x1 - x0 > 80 && x1 - labelX > 40) {
                        var label = band.name
                        if (band.duration >= 0) {
                            var durationMins = Math.floor(band.duration / 60)
                            var durationSecs = Math.floor(band.duration % 60)
                            label += " (" + durationMins + ":"
                                   + (durationSecs < 10 ? "0" : "") + durationSecs + ")"
                        }
                        // Marker FIRST: a stacked slot is often narrow and
                        // the label is clipped to the band.
                        if (band.stacked)
                            label = "⚠ " + qsTr("UNPLACED") + " · " + label
                        else if (band.outOfDive)
                            label = "⚠ " + label
                        ctx.fillStyle = labelColor
                        // The UI face: U+26A0 exists only in DejaVu, not in
                        // the number faces.
                        ctx.font = "11px '" + Theme.uiFamily + "'"
                        // Clip the label to the band so a narrow stacked
                        // slot never spills its text over its neighbours.
                        ctx.save()
                        ctx.beginPath()
                        ctx.rect(x0, 0, x1 - x0 - 4, height)
                        ctx.clip()
                        // Near the TOP of the chart (the time labels run
                        // along its bottom): the active band on the first
                        // row, inactive ones on a second row, so overlapping
                        // bands keep both labels readable.
                        ctx.fillText(label, labelX, band.active ? 14 : 28)
                        ctx.restore()
                    }
                }

                // Every colour and font here is a Theme token read at paint
                // time; the Connections on Theme below repaints on every
                // look or scheme switch.
                onPaint: {
                    var ctx = getContext("2d");
                    ctx.reset();
                    
                    if (timelineData.length === 0) return;
                    
                    var width = depthCanvas.width;
                    var height = depthCanvas.height;
                    // Depths are plotted on [0, plotHeight]: the strip below
                    // it holds the time labels, so the curve (which reaches
                    // maxDepth by definition) never runs through them. Grid
                    // columns, bands and the cursor use the full height.
                    var timeLabelStrip = 14;
                    var plotHeight = Math.max(1, height - timeLabelStrip);
                    // ONE depth -> y mapping for every layer (grid, area,
                    // deco zone, curve). A dive that never leaves the
                    // surface has maxDepth 0: everything then sits at y = 0
                    // (no 0 / 0) and there is no depth grid.
                    var maxDepth = timeline.maxDepth;
                    var depthScale = maxDepth > 0 ? plotHeight / maxDepth : 0;
                    
                    // Draw background
                    ctx.fillStyle = Theme.sunken;
                    ctx.fillRect(0, 0, width, height);

                    // Grid lines (labels are drawn later, on top of the
                    // fills). 1 px lines on the half pixel: one crisp pixel
                    // instead of two at half strength.
                    ctx.strokeStyle = Qt.alpha(Theme.dim, 0.13);
                    ctx.lineWidth = 1;
                    ctx.beginPath();
                    
                    // Time grid lines
                    var timeRange = timeline.endTime - timeline.startTime;
                    var timeStep = Math.ceil(timeRange / 10); // Aim for about 10 vertical grid lines
                    var timeLabels = [];
                    
                    for (var t = Math.ceil(timeline.startTime / timeStep) * timeStep; t <= timeline.endTime; t += timeStep) {
                        var x = Math.round(((t - timeline.startTime) / timeRange) * width);
                        ctx.moveTo(x + 0.5, 0);
                        ctx.lineTo(x + 0.5, height);
                        var mins = Math.floor(t / 60);
                        var secs = Math.floor(t % 60);
                        timeLabels.push({ x: x, text: mins + ":" + (secs < 10 ? "0" : "") + secs });
                    }
                    
                    // Depth grid lines: about 5, at whole numbers of the
                    // SHOWN unit (Units::depthAxisTicks; none for a 0 m
                    // dive — a loop stepping by a 0 step once froze the
                    // window).
                    var depthTicks = timeline.depthAxisTicks(root.unitSystem);
                    var depthLabels = [];
                    for (var dn = 0; dn < depthTicks.length; dn++) {
                        var y = Math.round(depthTicks[dn].depth * depthScale);
                        ctx.moveTo(0, y + 0.5);
                        ctx.lineTo(width, y + 0.5);
                        depthLabels.push({ y: y, text: depthTicks[dn].label });
                    }
                    ctx.stroke();

                    // Axis labels are in the UI face, not the number face:
                    // at 10 px Share Tech Mono's dotted zero is one pixel
                    // away from its eight ("0:00" read as "8:88").
                    // Right edge of the depth-label column (see drawBand).
                    ctx.font = "10px '" + Theme.uiFamily + "'";
                    var depthLabelsRight = 0;
                    for (var dm = 0; dm < depthLabels.length; dm++)
                        depthLabelsRight = Math.max(depthLabelsRight,
                                                    4 + ctx.measureText(depthLabels[dm].text).width + 6);

                    // The depth profile in canvas pixels.
                    var points = [];
                    for (var i = 0; i < timelineData.length; i++) {
                        var point = timelineData[i];
                        points.push({
                            x: ((point.timestamp - timeline.startTime) / timeRange) * width,
                            y: point.depth * depthScale
                        });
                    }

                    // Area fill. The path follows the curve and closes along
                    // y = areaBaseY. 0 fills SURFACE-TO-CURVE (the mock: the
                    // water above the diver is tinted); `height` would fill
                    // curve-to-floor, as before chunk 4. This is the one
                    // place that decides it.
                    var areaBaseY = 0;
                    ctx.beginPath();
                    ctx.moveTo(points[0].x, areaBaseY);
                    for (var ai = 0; ai < points.length; ai++)
                        ctx.lineTo(points[ai].x, points[ai].y);
                    ctx.lineTo(points[points.length - 1].x, areaBaseY);
                    ctx.closePath();
                    ctx.fillStyle = Theme.chartFill;
                    ctx.fill();
                    
                    // Draw deco zone: filled polygons from surface (y=0) down to
                    // the ceiling at each timestamp, for each consecutive run of
                    // samples where ceiling > 0. Reads color/opacity from the
                    // shared profile config so the timeline and the profile
                    // graphic visually match.
                    if (typeof config !== "undefined" && config) {
                        var decoOpacity = config.profileDecoZoneOpacity;
                        if (decoOpacity > 0) {
                            var decoColor = config.profileDecoZoneColor;
                            // Qt.rgba, not a hand-built "rgba(...)" string: fractional
                            // channel values (any color whose channels aren't 0 or 255)
                            // make an invalid CSS string that Canvas silently rejects
                            ctx.fillStyle = Qt.rgba(decoColor.r, decoColor.g,
                                                    decoColor.b, decoOpacity);
                            var inRun = false;
                            var runStartX = 0;
                            for (var j = 0; j < timelineData.length; j++) {
                                var dp = timelineData[j];
                                var dx = ((dp.timestamp - timeline.startTime) / timeRange) * width;
                                if (dp.ceiling > 0) {
                                    if (!inRun) {
                                        ctx.beginPath();
                                        ctx.moveTo(dx, 0);
                                        runStartX = dx;
                                        inRun = true;
                                    }
                                    var dy = dp.ceiling * depthScale;
                                    ctx.lineTo(dx, dy);
                                } else if (inRun) {
                                    // Close: walk back along y=0 to runStartX
                                    var prevDp = timelineData[j - 1];
                                    var prevX = ((prevDp.timestamp - timeline.startTime) / timeRange) * width;
                                    ctx.lineTo(prevX, 0);
                                    ctx.closePath();
                                    ctx.fill();
                                    inRun = false;
                                }
                            }
                            if (inRun) {
                                var lastDp = timelineData[timelineData.length - 1];
                                var lastX = ((lastDp.timestamp - timeline.startTime) / timeRange) * width;
                                ctx.lineTo(lastX, 0);
                                ctx.closePath();
                                ctx.fill();
                            }
                        }
                    }

                    // Depth curve
                    ctx.beginPath();
                    for (var ci = 0; ci < points.length; ci++) {
                        if (ci === 0)
                            ctx.moveTo(points[ci].x, points[ci].y);
                        else
                            ctx.lineTo(points[ci].x, points[ci].y);
                    }
                    ctx.strokeStyle = Theme.accent;
                    ctx.lineWidth = 2;
                    ctx.lineJoin = "round";
                    ctx.stroke();
                    
                    // Draw every clip as a band (PR A4). Inactive bands first
                    // so the active one paints on top where they overlap.
                    var bands = depthCanvas.bandRangesPx();
                    for (var pass = 0; pass < 2; pass++) {
                        for (var bi = 0; bi < bands.length; bi++) {
                            var band = bands[bi];
                            if ((pass === 1) !== band.active) continue;
                            if (band.endX < 0 || band.startX > width) continue;
                            var bx0 = Math.max(0, band.startX);
                            var bx1 = Math.min(width, band.endX);
                            depthCanvas.drawBand(ctx, bx0, bx1, height, band, depthLabelsRight);
                        }
                    }

                    // Axis labels, on top of the fills: times along the
                    // bottom edge, depths just above their grid line. In
                    // text, not dim: at 10 px on the area under the curve
                    // or under a clip band dim fell under 4.5:1.
                    ctx.fillStyle = Theme.text;
                    ctx.font = "10px '" + Theme.uiFamily + "'";
                    for (var tl = 0; tl < timeLabels.length; tl++)
                        ctx.fillText(timeLabels[tl].text, timeLabels[tl].x + 4, height - 4);
                    for (var dl = 0; dl < depthLabels.length; dl++)
                        ctx.fillText(depthLabels[dl].text, 4, depthLabels[dl].y - 4);

                    // Draw current time indicator (2 px on whole pixels: crisp)
                    var currentX = Math.round(((timeline.currentTime - timeline.startTime) / timeRange) * width);
                    // ...with a 1 px edge of the chart's own ground on each
                    // side: over the deco zone (or a band) the red alone was
                    // 1.54-2.86:1, against the ground it is >= 3.86.
                    var edge = Theme.sunken;
                    ctx.strokeStyle = Qt.rgba(edge.r, edge.g, edge.b, 1);
                    ctx.lineWidth = 1;
                    for (var side = -1.5; side <= 1.5; side += 3) {
                        ctx.beginPath();
                        ctx.moveTo(currentX + side, 0);
                        ctx.lineTo(currentX + side, height);
                        ctx.stroke();
                    }
                    ctx.beginPath();
                    ctx.moveTo(currentX, 0);
                    ctx.lineTo(currentX, height);
                    ctx.strokeStyle = Theme.bad;
                    ctx.lineWidth = 2;
                    ctx.stroke();
                }
                
                // Update the data and redraw when timeline changes
                Connections {
                    target: timeline
                    function onViewRangeChanged() {
                        depthCanvas.updateTimelineData()
                    }
                    function onCurrentTimeChanged() {
                        depthCanvas.requestPaint()
                    }
                    function onDiveDataChanged() {
                        depthCanvas.updateTimelineData()
                    }
                }

                // Band changes all flow through the clip model: add/remove
                // and offset/enabled/duration edits emit clipsChanged, a
                // finished probe emits clipProbed, and activation changes
                // which band is highlighted. (The Timeline facade's video*
                // signals mirror the active clip, so listening there too
                // would only double the repaints.)
                Connections {
                    target: clipList
                    function onClipsChanged() { depthCanvas.refreshBands() }
                    function onClipProbed(clip) { depthCanvas.refreshBands() }
                    function onActiveIndexChanged() { depthCanvas.refreshBands() }
                }

                // Repaint on every look or scheme switch. A Canvas does not
                // repaint by itself when a token read in onPaint changes,
                // and every token is a function of these two: lookId (which
                // palette: deepblue <-> neutral changes every ink within one
                // scheme) and dark. unabara <-> deepblue changes nothing
                // painted here today (same palette, UI-face labels); the
                // repaint then costs one frame. A misspelt handler name
                // warns at load with file:line, which app_boot_smoke
                // catches.
                Connections {
                    target: Theme
                    function onLookIdChanged() { depthCanvas.requestPaint() }
                    function onDarkChanged() { depthCanvas.requestPaint() }
                }

                // Repaint when deco zone styling changes in the profile editor.
                Connections {
                    target: typeof config !== "undefined" ? config : null
                    ignoreUnknownSignals: true
                    function onProfileDecoZoneColorChanged() { depthCanvas.requestPaint() }
                    function onProfileDecoZoneOpacityChanged() { depthCanvas.requestPaint() }
                }

                // The depth axis is labelled in the configured unit.
                Connections {
                    target: root
                    function onUnitSystemChanged() { depthCanvas.requestPaint() }
                }
                
                function updateTimelineData() {
                    var numPoints = Math.max(100, depthCanvas.width);
                    timelineData = timeline.getTimelineData(numPoints);
                    requestPaint();
                }
                
                Component.onCompleted: {
                    updateTimelineData()
                    refreshBands()
                }
                
                // Handle mouse interactions
                MouseArea {
                    id: canvasMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    
                    property bool isDraggingVideo: false
                    // Offset writes start only once the press has moved
                    // past dragThreshold: a plain click (or sub-threshold
                    // jitter) on the active band must not rewrite its sync —
                    // for a stacked band that would destroy the preserved
                    // out-of-dive offset.
                    property bool dragEngaged: false
                    property double dragStartX: 0
                    property double initialVideoOffset: 0
                    property int dragThreshold: 3
                    // Row index of the inactive band under the press;
                    // release without drag activates it (click-to-activate).
                    property int pendingActivateIndex: -1
                    property double pressX: 0
                    // Set in onReleased when the gesture was a band drag or
                    // a band activation: the trailing clicked event must
                    // then neither seek the cursor nor double-handle.
                    property bool suppressClick: false

                    onClicked: function(mouseEvent) {
                        if (suppressClick) {
                            suppressClick = false;
                            return;
                        }
                        // In video-sync mode the cursor mirrors the video position;
                        // a click must not seek it independently.
                        if (root.videoSyncMode) return;
                        var timeRange = timeline.endTime - timeline.startTime;
                        var clickTime = timeline.startTime + (mouseEvent.x / parent.width) * timeRange;
                        timeline.currentTime = clickTime;
                    }

                    onPressed: function(mouseEvent) {
                        pressX = mouseEvent.x;
                        pendingActivateIndex = -1;
                        // A release outside the area emits no clicked, so a
                        // stale flag from that gesture must not swallow the
                        // next legitimate click.
                        suppressClick = false;

                        var bands = depthCanvas.bandRangesPx();

                        // Only the ACTIVE band drags (it paints on top, so
                        // it also wins overlap hit-testing).
                        for (var i = 0; i < bands.length; i++) {
                            var b = bands[i];
                            if (b.active && mouseEvent.x >= b.startX && mouseEvent.x <= b.endX) {
                                isDraggingVideo = true;
                                dragEngaged = false;
                                dragStartX = mouseEvent.x;
                                // Dragging a STACKED band (follow-up K) is a
                                // normal sync gesture from where the band is
                                // DRAWN: the drag origin is its slot, so the
                                // written offset follows the pointer and the
                                // clip becomes a placed clip. (Starting from
                                // the real out-of-dive offset would move an
                                // invisible span and leave the band stacked.)
                                initialVideoOffset = b.stacked ? b.visualStartTime
                                                               : timeline.videoOffset;

                                // Change cursor to indicate draggable
                                cursorShape = Qt.SizeHorCursor;
                                return;
                            }
                        }

                        // An inactive band never moves on drag; a clean
                        // click on it activates its clip on release.
                        // Reverse order: overlapping inactive bands paint
                        // ascending (higher index on top), so the topmost
                        // painted band must win the click too.
                        for (var j = bands.length - 1; j >= 0; j--) {
                            var ib = bands[j];
                            if (!ib.active && mouseEvent.x >= ib.startX && mouseEvent.x <= ib.endX) {
                                pendingActivateIndex = ib.index;
                                break;
                            }
                        }
                    }

                    onReleased: function(mouseEvent) {
                        // A band drag must not fall through to the
                        // click-to-seek handler at the release position.
                        if (isDraggingVideo && Math.abs(mouseEvent.x - pressX) > dragThreshold)
                            suppressClick = true;
                        if (pendingActivateIndex >= 0) {
                            if (Math.abs(mouseEvent.x - pressX) <= dragThreshold) {
                                // Take the focus FIRST, as the clip strip's
                                // cards do: a field holding half-typed text
                                // (the Video Inspector's, or Video Offset
                                // above) commits it to the clip it was typed
                                // for, not to the one activated here.
                                root.forceActiveFocus();
                                clipList.activeIndex = pendingActivateIndex;
                                suppressClick = true;
                            }
                            pendingActivateIndex = -1;
                        }
                        isDraggingVideo = false;
                        dragEngaged = false;
                        cursorShape = Qt.ArrowCursor;
                    }

                    onPositionChanged: function(mouseEvent) {
                        if (isDraggingVideo) {
                            var timeRange = timeline.endTime - timeline.startTime;
                            var dx = mouseEvent.x - dragStartX;
                            if (!dragEngaged) {
                                if (Math.abs(dx) <= dragThreshold)
                                    return;
                                dragEngaged = true;
                            }

                            // Convert pixel movement to time offset
                            var timeOffset = (dx / depthCanvas.width) * timeRange;

                            // Update video offset with new position (writes
                            // through the Timeline facade: active clip only,
                            // marks the clip manually synced)
                            timeline.videoOffset = initialVideoOffset + timeOffset;
                        } else {
                            // Hover cursor per band: the active band keeps
                            // the sync-mode resize hint; inactive bands show
                            // a pointing hand (click to activate).
                            var bands = depthCanvas.bandRangesPx();
                            var shape = Qt.ArrowCursor;
                            for (var i = 0; i < bands.length; i++) {
                                var b = bands[i];
                                if (mouseEvent.x < b.startX || mouseEvent.x > b.endX)
                                    continue;
                                if (b.active) {
                                    // In sync mode dragging the zone/cursor adjusts the
                                    // offset horizontally — signal that with a resize cursor.
                                    shape = root.videoSyncMode ? Qt.SizeHorCursor
                                                               : Qt.PointingHandCursor;
                                    break; // active band wins overlaps
                                }
                                shape = Qt.PointingHandCursor;
                            }
                            cursorShape = shape;
                        }
                    }
                    
                    onExited: {
                        if (!isDraggingVideo) {
                            cursorShape = Qt.ArrowCursor;
                        }
                    }
                    
                    onWheel: function(wheelEvent) {
                        // A horizontal notch (tilt wheel, Alt+wheel) has
                        // angleDelta.y === 0: it is not a zoom request.
                        // The event stays accepted, so it goes nowhere else.
                        if (wheelEvent.angleDelta.y === 0)
                            return
                        if (wheelEvent.angleDelta.y > 0) {
                            timeline.zoomIn()
                        } else {
                            timeline.zoomOut()
                        }
                    }
                }
            }
        }

        // Status line: the values at the current time, in their own row
        // under the chart (the mock's .status; 34 px here instead of the
        // mock's 45, so the chart keeps more of the pane).
        Item {
            id: statusRow
            objectName: "timelineStatus"
            visible: !root.collapsed
            Layout.fillWidth: true
            Layout.preferredHeight: 34

            // What to show, as {label, value} entries ({label, warn: true}
            // for the DECO marker). Rebuilt by updateDetails() on the same
            // triggers as before; the Text's `text` is a BINDING over this
            // data and the colour tokens, so a look or scheme switch
            // recolours the line at once.
            property var entries: []

            // Body size, not the mock's 12 px: below 13 px the number
            // face's dotted zero is too close to its eight ("0.0 m").
            FontMetrics {
                id: statusMetrics
                font.family: Theme.numFamily
                font.pixelSize: Theme.uiPx
            }
            // Non-breaking spaces for a ~22 px gap between two entries in
            // the current number face (StyledText collapses plain spaces).
            // The font read makes the binding follow a look switch.
            readonly property int gapSpaces: statusMetrics.font.family.length > 0
                                             ? Math.max(1, Math.round(22 / statusMetrics.advanceWidth(" ")))
                                             : 1

            function markup(entries, labelColor, valueColor, decoColor, gapSpaces) {
                function ink(colour, s) {
                    return "<font color=\"" + colour + "\">" + s + "</font>"
                }
                var parts = []
                for (var i = 0; i < entries.length; i++) {
                    var e = entries[i]
                    parts.push(e.warn ? ink(decoColor, e.label)
                                      : ink(labelColor, e.label) + " " + ink(valueColor, e.value))
                }
                return parts.join("&nbsp;".repeat(gapSpaces))
            }

            function updateDetails() {
                var dataPoint = timeline.getCurrentDataPoint();
                if (!dataPoint || dataPoint.depth === undefined) return;
                
                var list = [];
                
                // Add depth
                list.push({ label: "Depth", value: timeline.formatDepth(dataPoint.depth, root.unitSystem) });
                
                // Add temperature if available
                if (dataPoint.temperature > 0) {
                    list.push({ label: "Temp", value: timeline.formatTemperature(dataPoint.temperature, root.unitSystem) });
                }
                
                // Add NDL or TTS based on decompression status.
                // ndl < 0 means the computer never reported NDL — show neither.
                if (dataPoint.ndl === 0) {
                    list.push({ label: "TTS", value: Math.round(dataPoint.tts) + " min" });
                    list.push({ label: "DECO", warn: true });
                } else if (dataPoint.ndl > 0) {
                    list.push({ label: "NDL", value: Math.round(dataPoint.ndl) + " min" });
                }

                // Add CNS if the dive computer reported it
                if (dataPoint.cns >= 0) {
                    list.push({ label: "CNS", value: Math.round(dataPoint.cns) + " %" });
                }
                
                // Add tank pressures
                var tankCount = dataPoint.tankCount;
                if (tankCount > 0) {
                    // Check if pressures array exists
                    if (dataPoint.pressures) {
                        // Use the pressures array
                        for (var i = 0; i < tankCount; i++) {
                            if (i < dataPoint.pressures.length) {
                                var pressure = dataPoint.pressures[i];
                                list.push({ label: "Tank " + (i+1), value: timeline.formatPressure(pressure, root.unitSystem) });
                            }
                        }
                    } else {
                        // Fallback: use getPressure method or individual pressure properties
                        for (var i = 0; i < tankCount; i++) {
                            // Try different ways to get the pressure value
                            var pressure;
                            if (typeof dataPoint.getPressure === 'function') {
                                pressure = dataPoint.getPressure(i);
                            } else if (i === 0 && dataPoint.pressure !== undefined) {
                                pressure = dataPoint.pressure;
                            } else {
                                // Try using indexed properties
                                var propName = "pressure" + i;
                                pressure = dataPoint[propName];
                            }
                            
                            if (pressure !== undefined) {
                                list.push({ label: "Tank " + (i+1), value: timeline.formatPressure(pressure, root.unitSystem) });
                            }
                        }
                    }
                }
                
                entries = list;
            }

            Text {
                id: detailsText
                objectName: "timelineStatusText"
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.StyledText
                elide: Text.ElideRight
                color: Theme.dim   // the elide mark
                font.family: Theme.numFamily
                font.pixelSize: Theme.uiPx
                text: statusRow.markup(statusRow.entries, Theme.dim, Theme.text, Theme.warnText,
                                       statusRow.gapSpaces)
            }

            Connections {
                target: timeline
                function onCurrentTimeChanged() {
                    statusRow.updateDetails();
                }
                function onDiveDataChanged() {
                    statusRow.updateDetails();
                }
            }
            Connections {
                target: root
                function onUnitSystemChanged() { statusRow.updateDetails() }
            }
            
            Component.onCompleted: {
                updateDetails();
            }
        }
    }
}
