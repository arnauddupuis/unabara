import QtQuick

// The 2 px translucent halo of the keyboard-focus ring (approved
// mockups: accent border plus a 2 px translucent-accent outline).
// Drop it into a control's background (or indicator) shape and bind
// `shown`; the shape itself switches its border to Theme.accent. It is
// drawn just OUTSIDE its parent, so the control keeps its size and layout
// whether focused or not.
//
//   FocusRing { shown: control.visualFocus; baseRadius: Theme.radius }
//
// `strong`: for a shape whose own edge is already the accent (an
// accent-filled button: the dialogs' accept button, a checked button), where
// the halo is lost — the ring is then the opaque accent, 2 px wide, standing
// 2 px clear of the shape so the ground shows between them.
Rectangle {
    property bool shown: false
    property bool strong: false
    // Corner radius of the parent shape; the ring follows it, outside.
    property real baseRadius: Theme.radius

    readonly property int outset: strong ? 4 : 2

    anchors.fill: parent
    anchors.margins: -outset
    radius: baseRadius + outset
    color: "transparent"
    border.width: 2
    border.color: strong ? Theme.accent : Theme.tint
    visible: shown
}
