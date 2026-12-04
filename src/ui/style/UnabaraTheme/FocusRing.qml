import QtQuick

// The 2 px translucent halo of the keyboard-focus ring (approved
// mockups: accent border plus a 2 px translucent-accent outline).
// Drop it into a control's background (or indicator) shape and bind
// `shown`; the shape itself switches its border to Theme.accent. It is
// drawn just OUTSIDE its parent, so the control keeps its size and layout
// whether focused or not.
//
//   FocusRing { shown: control.visualFocus; radius: Theme.radius }
Rectangle {
    property bool shown: false
    // Corner radius of the parent shape; the halo follows it, 2 px out.
    property real baseRadius: Theme.radius

    anchors.fill: parent
    anchors.margins: -2
    radius: baseRadius + 2
    color: "transparent"
    border.width: 2
    border.color: Theme.tint
    visible: shown
}
