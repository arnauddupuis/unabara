import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Unabara.Core 1.0
import UnabaraTheme

// Horizontal strip of imported video clips (PR A4), shown above the video
// player on the Video tab. One card per clip in list (import)
// order, plus a trailing "+" card that opens the import dialog. Clicking a
// card activates its clip; the context menu offers rename (inline edit),
// enable/disable, remove and reveal-in-file-manager.
//
// Reads the `clipList` context property directly (same pattern as the rest
// of the UI); main.qml only wires addRequested to the import FileDialog.
//
// Look (unified UI, chunk 6): the panel ground with a rule under it; each
// card is its thumbnail, a name / duration band on Theme.veil at its foot,
// state badges top right and a "disabled" tag top left (both on the veil),
// and its frame drawn last: border, dim under the mouse, videoText (2 px)
// on the active clip. The texts are plain Text items, which do not inherit
// the window font: each one sets its whole font from Theme.
Rectangle {
    id: root

    // Compact by design: the strip must not steal vertical space from the
    // player below it.
    implicitHeight: 100
    color: Theme.panel

    signal addRequested()

    // Whether a dive is loaded. Clips belong to a dive, so without one
    // nothing can be added: the "+" card is dimmed and the strip says what
    // to do first. The card still emits addRequested (main.qml answers with
    // its "import a dive log first" toast), so a click is never silent.
    property bool diveLoaded: true

    // FFmpeg availability feeds the thumbnail URLs: when the user configures
    // FFmpeg in Settings mid-session, ffmpegInfo.available flips and every
    // card's URL changes, so Qt Quick re-requests it and the provider's
    // cached failures (keyed to the old FFmpeg path) are retried. The typeof
    // guard keeps the component instantiable without the context property.
    readonly property bool ffmpegReady:
        typeof ffmpegInfo !== "undefined" && ffmpegInfo ? ffmpegInfo.available : false

    // mm:ss, matching the timeline's and the player's time labels. Clip
    // duration is plain time, not a unit-system value, so QML formatting
    // is fine here (the Units rule covers metric/imperial values).
    function formatDuration(seconds) {
        var s = Math.max(0, Math.floor(seconds))
        var m = Math.floor(s / 60)
        var ss = s % 60
        return m + ":" + (ss < 10 ? "0" : "") + ss
    }

    function syncSourceLabel(source) {
        switch (source) {
        case VideoClip.Timecode:      return qsTr("Synced from embedded timecode")
        case VideoClip.CameraProfile: return qsTr("Synced from camera profile")
        case VideoClip.Manual:        return qsTr("Synced manually")
        case VideoClip.Restored:      return qsTr("Sync restored from last session")
        default:                      return qsTr("Not synced")
        }
    }

    // The rule under the strip, inside its 100 px (the player below keeps
    // every pixel it had).
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.border
    }

    ListView {
        id: clipListView
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 10
        anchors.bottomMargin: 10 + 1    // + the rule
        orientation: ListView.Horizontal
        spacing: 8
        clip: true
        model: clipList

        // The scrollbar gets its own lane below the cards once they
        // overflow: attached to the ListView it paints over the bottom
        // edge, which used to sit right on the cards' badge row. Cards and
        // the "+" card shrink by the lane height instead of the strip
        // growing, so adding the clip that starts the overflow doesn't make
        // the player below jump.
        ScrollBar.horizontal: ScrollBar { id: hScrollBar }
        readonly property real scrollLane:
            contentWidth > width ? hScrollBar.implicitHeight + 2 : 0

        // Mouse-wheel scrolling (follow-up D): a horizontal-only Flickable
        // ignores the vertical wheel, so map it onto contentX ourselves.
        // orientation: Vertical means this handler (while inactive) only
        // accepts events with a vertical component; pure horizontal wheel/
        // tilt events keep going to the ListView's own (animated) wheel
        // scrolling. Once a vertical event activates the handler it grabs
        // horizontal events too for ~100 ms (Qt's activeTimeout), but onWheel
        // scrolls them by the same dominant-axis rule in the direction the
        // ListView would, so the user sees no difference. For a mixed
        // trackpad event the dominant axis wins. Wheel events don't touch
        // press/click delivery, so the cards' MouseAreas keep working.
        WheelHandler {
            target: null
            orientation: Qt.Vertical
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: function(event) {
                var view = clipListView
                var dx, dy
                if (event.pixelDelta.x !== 0 || event.pixelDelta.y !== 0) {
                    // Trackpads report precise pixel deltas.
                    dx = event.pixelDelta.x
                    dy = event.pixelDelta.y
                } else {
                    // Classic wheel: 120 units per notch → 60 px per notch.
                    dx = event.angleDelta.x / 2
                    dy = event.angleDelta.y / 2
                }
                var delta = Math.abs(dy) >= Math.abs(dx) ? dy : dx
                var maxX = view.originX + Math.max(0, view.contentWidth - view.width)
                if (delta === 0 || view.contentWidth <= view.width)
                    return
                view.cancelFlick()
                // Wheel up / swipe left → toward the start of the list.
                view.contentX = Math.max(view.originX,
                                         Math.min(maxX, view.contentX - delta))
            }
        }

        // The "+" card scrolls with the cards so it always sits after the
        // last clip: 40 px wide, a dashed frame (a Rectangle's border has no
        // dash style) and a plus. Without a dive it reads as off.
        footer: Item {
            width: 40 + (clipListView.count > 0 ? clipListView.spacing : 0)
            height: clipListView.height - clipListView.scrollLane

            Item {
                id: addCard
                objectName: "clipAddCard"
                anchors.fill: parent
                anchors.leftMargin: clipListView.count > 0 ? clipListView.spacing : 0

                readonly property bool hot: addCardArea.containsMouse && root.diveLoaded
                readonly property color frameColor: !root.diveLoaded ? Theme.border
                                                  : addCard.hot ? Theme.dim : Theme.ctlBorder

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radius
                    color: addCard.hot ? Theme.ctlHover : "transparent"
                }

                // The dashed frame, on half pixels so the 1 px strokes stay
                // crisp; CurveRenderer as UIcon (the corners on the RHI path).
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: addCard.frameColor
                        strokeWidth: 1
                        fillColor: "transparent"
                        strokeStyle: ShapePath.DashLine
                        dashPattern: [3, 2]
                        capStyle: ShapePath.FlatCap
                        startX: 0.5 + Theme.radius; startY: 0.5
                        PathLine { x: addCard.width - 0.5 - Theme.radius; y: 0.5 }
                        PathArc { x: addCard.width - 0.5; y: 0.5 + Theme.radius; radiusX: Theme.radius; radiusY: Theme.radius }
                        PathLine { x: addCard.width - 0.5; y: addCard.height - 0.5 - Theme.radius }
                        PathArc { x: addCard.width - 0.5 - Theme.radius; y: addCard.height - 0.5; radiusX: Theme.radius; radiusY: Theme.radius }
                        PathLine { x: 0.5 + Theme.radius; y: addCard.height - 0.5 }
                        PathArc { x: 0.5; y: addCard.height - 0.5 - Theme.radius; radiusX: Theme.radius; radiusY: Theme.radius }
                        PathLine { x: 0.5; y: 0.5 + Theme.radius }
                        PathArc { x: 0.5 + Theme.radius; y: 0.5; radiusX: Theme.radius; radiusY: Theme.radius }
                    }
                }

                UIcon {
                    objectName: "clipAddGlyph"
                    anchors.centerIn: parent
                    name: "plus"
                    size: 16
                    color: !root.diveLoaded ? Theme.off : addCard.hot ? Theme.text : Theme.dim
                }

                MouseArea {
                    id: addCardArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: root.diveLoaded ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: root.addRequested()
                }

                ToolTip.visible: addCardArea.containsMouse
                ToolTip.delay: 500
                ToolTip.text: root.diveLoaded ? qsTr("Import videos")
                                              : qsTr("Import a dive log before adding videos.")
            }
        }

        delegate: Item {
            id: card
            objectName: "clipCard"

            // Role names only, through `model`: the "enabled" and "active"
            // roles would otherwise collide with the Item properties of the
            // same names.
            required property var model
            required property int index

            // Live VideoClip for what the roles don't carry (probeError,
            // writable displayName/enabled). Row order never changes while
            // a clip exists (list order = import order), so index is stable.
            readonly property var videoClip: clipList.clipAt(index)

            // First-frame thumbnail (follow-up C), served asynchronously by
            // image://clipthumb/ (ClipThumbImageProvider). The provider
            // answers a 1x1 transparent image when FFmpeg is missing or the
            // clip can't be decoded, so "has a thumbnail" = wider than 1 px;
            // without one the card is exactly the plain card. Loading counts
            // once a frame exists (implicitWidth > 1 from the retained
            // image): a grade edit swaps the url, and the card must not
            // blink back to plain while the regraded frame renders. Not
            // gated on probing: the image simply appears when ready.
            readonly property bool hasThumbnail: (thumbnail.status === Image.Ready
                                                  || thumbnail.status === Image.Loading)
                                                 && thumbnail.implicitWidth > 1

            width: 142
            height: clipListView.height - clipListView.scrollLane

            // Hover only draws the frame (no ground change: the ground is
            // the picture); it takes no button, so the card's MouseArea
            // below and the badges' tooltips work as before.
            HoverHandler { id: cardHover }

            Rectangle {
                anchors.fill: parent
                radius: Theme.radius
                color: Theme.sunken
            }

            // Picture and labels, inset 1 px and clipped: the frame is drawn
            // ON TOP (last child), so the square corners of the picture and
            // of the band lie under its rounded corners in both the 1 px and
            // the 2 px state.
            Item {
                anchors.fill: parent
                anchors.margins: 1
                clip: true

                // A disabled clip dims its picture only (matching its grey
                // timeline band); frame, band and tag stay readable. The dim
                // sits on this wrapper, not on the Image, whose opacity is
                // the fade-in.
                Item {
                    objectName: "clipCardPicture"
                    anchors.fill: parent
                    visible: card.hasThumbnail
                    opacity: card.model.enabled ? 1.0 : 0.3

                    Image {
                        id: thumbnail
                        anchors.fill: parent
                        // Re-evaluated when ffmpegReady flips or the clip's
                        // debounced thumbnailUrl NOTIFY fires (grade edits).
                        // The url carries the file's mtime (overwritten clip
                        // re-extracts on delegate recreation) and, when the
                        // clip is graded, a "?g=" ops query the provider
                        // applies — so the vignette is the GRADED frame. The
                        // "f=" FFmpeg-availability param rides the same query
                        // string; the provider's id decoder strips the query
                        // for path/mtime and parses "g=" separately.
                        source: {
                            if (!card.videoClip)
                                return ""
                            var u = card.videoClip.thumbnailUrl
                            if (u === "")
                                return ""
                            return u + (u.indexOf("?") >= 0 ? "&f=" : "?f=")
                                     + (root.ffmpegReady ? "1" : "0")
                        }
                        asynchronous: true
                        // Keep showing the previous frame while a regraded
                        // url loads — without this every grade edit blinks
                        // the card back to plain (Qt 6.8+).
                        retainWhileLoading: true
                        fillMode: Image.PreserveAspectCrop
                        smooth: true
                        opacity: card.hasThumbnail ? 1.0 : 0.0
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                    }
                }

                // The name / duration band: legible on any footage, in light
                // and dark schemes (the veil is the scheme's sunken ground).
                Rectangle {
                    objectName: "clipCardMeta"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 20
                    color: Theme.veil
                    // The rename field takes the band's place.
                    visible: !renameField.visible

                    Text {
                        id: durationText
                        objectName: "clipCardDuration"
                        anchors.right: parent.right
                        anchors.rightMargin: 5
                        anchors.baseline: nameText.baseline
                        text: card.model.duration > 0
                              ? root.formatDuration(card.model.duration)
                              : "--:--"
                        color: Theme.dim
                        font.family: Theme.uiFamily
                        font.pixelSize: 11
                    }

                    Text {
                        id: nameText
                        objectName: "clipCardName"
                        anchors.left: parent.left
                        anchors.leftMargin: 5
                        anchors.right: durationText.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        text: card.model.name
                        // ElideMiddle keeps a camera file's clip number.
                        elide: Text.ElideMiddle
                        color: Theme.text
                        font.family: Theme.uiFamily
                        font.pixelSize: 11
                    }
                }

                // Inline rename editor, opened from the context menu; it
                // replaces the band (24 px: the card is 67 px high with the
                // scroll-bar lane).
                TextField {
                    id: renameField
                    objectName: "clipCardNameField"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 2
                    height: 24
                    font.pixelSize: 11
                    visible: false
                    onAccepted: commit()
                    onEditingFinished: commit()
                    Keys.onEscapePressed: visible = false

                    function startEditing() {
                        text = card.model.name
                        visible = true
                        forceActiveFocus()
                        selectAll()
                    }
                    function commit() {
                        if (!visible)
                            return
                        visible = false
                        var trimmed = text.trim()
                        if (trimmed.length > 0 && card.videoClip
                                && trimmed !== card.model.name)
                            card.videoClip.displayName = trimmed
                    }
                }

                // State badges, top right, from the right: synced | failed |
                // probing — 18 px discs on the veil, each with its tooltip
                // (a hover-only area: the card's MouseArea, below, keeps
                // every click). Probing and failed exclude each other.
                Row {
                    anchors.top: parent.top
                    anchors.topMargin: 3
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    spacing: 3
                    layoutDirection: Qt.RightToLeft

                    Rectangle {
                        objectName: "clipBadgeSynced"
                        visible: card.model.synced
                        width: 18
                        height: 18
                        radius: 9
                        color: Theme.veil
                        UIcon {
                            anchors.centerIn: parent
                            name: "check"
                            size: 12
                            color: Theme.okText
                        }
                        ToolTip.visible: syncedBadgeArea.containsMouse
                        ToolTip.delay: 300
                        ToolTip.text: root.syncSourceLabel(card.model.syncSource)
                        MouseArea {
                            id: syncedBadgeArea
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                    }

                    Rectangle {
                        objectName: "clipBadgeFailed"
                        visible: card.model.probeState === VideoClip.Failed
                        width: 18
                        height: 18
                        radius: 9
                        color: Theme.veil
                        UIcon {
                            anchors.centerIn: parent
                            name: "warning"
                            size: 12
                            color: Theme.badText
                        }
                        ToolTip.visible: failedBadgeArea.containsMouse
                        ToolTip.delay: 300
                        ToolTip.text: card.videoClip && card.videoClip.probeError !== ""
                                      ? card.videoClip.probeError
                                      : qsTr("Could not read video metadata")
                        MouseArea {
                            id: failedBadgeArea
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                    }

                    Rectangle {
                        objectName: "clipBadgeProbing"
                        visible: card.model.probeState === VideoClip.Probing
                        width: 18
                        height: 18
                        radius: 9
                        color: Theme.veil
                        BusyIndicator {
                            anchors.centerIn: parent
                            width: 12
                            height: 12
                            running: parent.visible
                        }
                    }
                }

                // "disabled", top left, on the veil.
                Rectangle {
                    objectName: "clipDisabledTag"
                    visible: !card.model.enabled
                    x: 5
                    y: 4
                    width: tagText.implicitWidth + 10
                    height: tagText.implicitHeight + 2
                    radius: 2
                    color: Theme.veil

                    Text {
                        id: tagText
                        anchors.centerIn: parent
                        text: qsTr("disabled")
                        color: Theme.dim
                        font.family: Theme.uiFamily
                        font.pixelSize: 10
                    }
                }
            }

            // The frame, drawn last (see above).
            Rectangle {
                objectName: "clipCardFrame"
                anchors.fill: parent
                radius: Theme.radius
                color: "transparent"
                border.width: card.model.active ? 2 : 1
                border.color: card.model.active ? Theme.videoText
                              : cardHover.hovered ? Theme.dim : Theme.border
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                // Below the badge hover areas and the rename field in z so
                // their tooltips/editing keep working.
                z: -1
                onClicked: function(mouse) {
                    if (mouse.button === Qt.RightButton) {
                        cardMenu.popup()
                    } else {
                        // Take the focus FIRST: an inspector field may hold
                        // half-typed text (the percent fields, "Dive time at
                        // this frame": they commit on Enter or focus loss).
                        // This MouseArea-driven click would not move the
                        // focus by itself, so the pending text would later
                        // be applied to the clip activated below.
                        // forceActiveFocus() commits it, synchronously, to
                        // the clip it was typed for.
                        root.forceActiveFocus()
                        clipList.activeIndex = card.index
                    }
                }
            }

            Menu {
                id: cardMenu

                MenuItem {
                    text: qsTr("Rename")
                    onTriggered: renameField.startEditing()
                }
                // Not a checkable item: MenuItem toggles its own `checked`
                // on trigger, which would break a `checked:` binding to the
                // model (the imperative-write-kills-binding trap).
                MenuItem {
                    text: card.model.enabled ? qsTr("Disable") : qsTr("Enable")
                    onTriggered: {
                        if (card.videoClip)
                            card.videoClip.enabled = !card.model.enabled
                    }
                }
                MenuItem {
                    text: qsTr("Reveal in File Manager")
                    onTriggered: mainWindow.revealInFileManager(card.model.path)
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("Remove")
                    onTriggered: clipList.removeClip(card.index)
                }
            }
        }
    }

    // The empty strip says what to do, beside the "+" card (left-anchored
    // after it, wrapping: at the stage's 400 px minimum a centred line ran
    // under the "+" and off the strip).
    Text {
        objectName: "clipStripHint"
        anchors.left: parent.left
        anchors.leftMargin: clipListView.anchors.leftMargin + 40 + 12
        anchors.right: parent.right
        anchors.rightMargin: clipListView.anchors.rightMargin
        anchors.verticalCenter: clipListView.verticalCenter
        visible: clipListView.count === 0
        text: root.diveLoaded
              ? qsTr("No videos imported — click + or drop video files anywhere in the window.")
              : qsTr("Import a dive log first — videos are attached to a dive.")
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.family: Theme.uiFamily
        font.pixelSize: 12
    }
}
