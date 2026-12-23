pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Segmented switch (approved mock: mock.css `.seg`, the Edit / Render
// control of the strip above the overlay canvas): ONE 1 px ctlBorder frame
// with the theme radius, 26 px segments, a 1 px divider, the UI face at
// 13 px in every look. Off segment: the control fill, dim text (under the
// mouse: ctlHover, text). On segment: the accent fill, textOnAccent, bold
// (under the mouse: accentHover). A segment is as wide as its BOLD text
// plus 14 px each side, so nothing moves when the selection does.
//
// A CONTROLLED component: `currentIndex` is an input that nothing in this
// file ever writes, so an owner's binding can neither break nor go stale.
// The user's pick only EMITS activated(index), and only for a segment that
// is not the current one; the owner decides:
//
//     property int mode: 0
//     SegmentedSwitch {
//         model: [ { text: qsTr("Edit"),   toolTip: qsTr("...") },
//                  { text: qsTr("Render"), toolTip: qsTr("...") } ]
//         currentIndex: root.mode
//         onActivated: (index) => root.mode = index
//     }
//
// Keyboard and focus: those of the TabBar + TabButtons it replaced
// (measured under our style on Qt 6.8.3 and 6.10.3; app_chrome_test
// segmentedSwitchKeyboardIsTheTabBars holds the facts), segment by segment:
//  - every segment is a tab stop (Tab / Shift+Tab visit them in order) and
//    a click takes focus first (so a half-typed SpinBox value commits
//    before activated() is emitted);
//  - Space picks the focused segment; Return / Enter do nothing;
//  - Left / Right pick the previous / next segment (no wrap; Up, Down,
//    Home, End do nothing). When the focused segment was the current one,
//    focus follows the selection, without the keyboard focus ring (the
//    TabBar moved it the same way); otherwise focus stays where it is.
//
// The segments are not `checkable`: a checkable button toggles itself on a
// click, and a click on the current segment then left NO segment drawn as
// selected while the owner's value had not changed.
Item {
    id: control

    // [{ text: string, toolTip: string (optional) }]
    property var model: []
    property int currentIndex: 0
    signal activated(int index)

    readonly property int count: control.model ? control.model.length : 0

    // The user picks `index`: tell the owner, unless it is already current.
    function request(index: int) {
        if (index >= 0 && index < control.count && index !== control.currentIndex)
            control.activated(index)
    }

    // Left / Right on `from` (a segment).
    function step(delta: int, from: Item) {
        const target = control.currentIndex + delta
        if (target < 0 || target >= control.count)
            return
        const follow = from.activeFocus && segments.itemAt(control.currentIndex) === from
        control.activated(target)
        const now = segments.itemAt(control.currentIndex)
        if (follow && now && now !== from)
            now.forceActiveFocus(Qt.OtherFocusReason)
    }

    implicitWidth: row.implicitWidth + 2
    implicitHeight: Theme.ctlHeight

    Accessible.role: Accessible.PageTabList

    // The frame is this rectangle's FILL: the segments leave 1 px of it
    // showing around them and between them (the divider), so there is no
    // second border to line up with their corners.
    Rectangle {
        objectName: "segFrame"
        anchors.fill: parent
        radius: Theme.radius
        color: control.enabled ? Theme.ctlBorder : Theme.border
    }

    Row {
        id: row
        x: 1
        y: 1
        spacing: 1

        Repeater {
            id: segments
            model: control.model

            delegate: T.AbstractButton {
                id: segment

                required property int index
                required property var modelData

                readonly property bool current: segment.index === control.currentIndex
                readonly property bool first: segment.index === 0
                readonly property bool last: segment.index === control.count - 1
                readonly property string tip: segment.modelData.toolTip ?? ""

                objectName: "segment" + segment.index
                // Whole pixels: the square cover below must not land on a
                // half pixel (it swallowed the divider on the software
                // backend when it did).
                width: Math.ceil(boldText.implicitWidth) + 28
                height: control.height - 2
                z: segment.visualFocus ? 1 : 0

                focusPolicy: Qt.StrongFocus
                hoverEnabled: true
                padding: 0
                text: segment.modelData.text ?? ""
                font.family: Theme.uiFamily
                font.pixelSize: Theme.uiPx
                font.bold: segment.current

                onClicked: control.request(segment.index)
                Keys.onLeftPressed: control.step(-1, segment)
                Keys.onRightPressed: control.step(1, segment)

                Accessible.role: Accessible.PageTab
                Accessible.name: segment.text
                Accessible.description: segment.tip
                Accessible.checkable: true
                Accessible.checked: segment.current
                Accessible.selected: segment.current

                T.ToolTip.visible: segment.hovered && segment.tip !== ""
                T.ToolTip.delay: 500
                T.ToolTip.text: segment.tip

                readonly property color ink: !control.enabled ? Theme.off
                                             : segment.current ? Theme.textOnAccent
                                             : segment.hovered || segment.down ? Theme.text : Theme.dim

                // The bold width, reserved in both states.
                Text {
                    id: boldText
                    visible: false
                    text: segment.text
                    font.family: segment.font.family
                    font.pixelSize: segment.font.pixelSize
                    font.bold: true
                }

                contentItem: Text {
                    objectName: "segmentText"
                    text: segment.text
                    font: segment.font
                    color: segment.ink
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignTop
                    // The shared row baseline of the 28 px controls beside
                    // it (the segment sits 1 px below the switch's top).
                    topPadding: Theme.ctlBaseline(control.height) - metrics.ascent - 1

                    FontMetrics {
                        id: metrics
                        font: segment.font
                    }
                }

                background: Rectangle {
                    objectName: "segmentGround"
                    // Outer corners follow the frame (its radius less the
                    // frame); inner corners are square: a rounded cell plus
                    // a square cover over all but its outer end. (`clip` does
                    // not clip to a radius, and per-corner radii draw dark
                    // corner pixels on Qt 6.8.3's software backend.)
                    readonly property bool roundLeft: segment.first
                    readonly property bool roundRight: segment.last
                    radius: roundLeft || roundRight ? Theme.radius - 1 : 0
                    color: !control.enabled ? Theme.bg
                           : segment.current ? (segment.down ? Theme.accentPressed
                                                : segment.hovered ? Theme.accentHover : Theme.accent)
                           : segment.down ? Theme.ctlPressed
                           : segment.hovered ? Theme.ctlHover : Theme.ctl

                    Rectangle {
                        visible: parent.roundLeft !== parent.roundRight
                        x: parent.roundLeft ? parent.radius : 0
                        width: parent.width - parent.radius
                        height: parent.height
                        color: parent.color
                    }

                    // Keyboard focus: an accent frame on the segment and the
                    // translucent halo just outside it. On the CURRENT
                    // segment the ground is the accent itself, so the frame
                    // moves two pixels inside and takes the on-accent colour
                    // (an accent frame there would be 1.00:1: the segment
                    // would look unfocused, which the TabBar never did).
                    Rectangle {
                        objectName: "segmentFocusFrame"
                        anchors.fill: parent
                        anchors.margins: segment.current ? 2 : 0
                        radius: Math.max(0, parent.radius - anchors.margins)
                        color: "transparent"
                        border.width: 1
                        border.color: segment.current ? Theme.textOnAccent : Theme.accent
                        visible: segment.visualFocus
                    }
                    FocusRing {
                        shown: segment.visualFocus
                        baseRadius: parent.radius
                    }
                }
            }
        }
    }
}
