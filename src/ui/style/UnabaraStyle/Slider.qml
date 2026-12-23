import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Slider (approved mockups): 4 px track, accent fill up to the knob, 14 px
// accent knob with a 2 px panel ring; keyboard focus = tint halo around the
// knob. Snaps on release, as the KDE desktop style. The mouse wheel does NOT
// move the knob (the KDE style's did): a notch over a slider is left to
// whatever contains it — a panel scrolls, in a toolbar nothing happens. A
// site may set `wheelEnabled: true` (one 120-unit notch = one step:
// stepSize, or 0.1 when stepSize is 0); an app file that does must be listed
// in ui_style_test's appSitesLeaveTheWheelOff.
T.Slider {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitHandleWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitHandleHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Click focus on every platform (Qt defaults to TabFocus on macOS only):
    // clicking this control then takes focus from a SpinBox / field being
    // typed into, which commits the typed value first. See Button.qml.
    focusPolicy: Qt.StrongFocus
    wheelEnabled: false
    snapMode: T.Slider.SnapOnRelease
    // Room for the focus halo around the knob at either end.
    padding: 4

    handle: Rectangle {
        x: control.leftPadding + (control.horizontal
                                  ? control.visualPosition * (control.availableWidth - width)
                                  : (control.availableWidth - width) / 2)
        y: control.topPadding + (control.horizontal
                                 ? (control.availableHeight - height) / 2
                                 : control.visualPosition * (control.availableHeight - height))
        implicitWidth: 14
        implicitHeight: 14
        radius: 7
        color: !control.enabled ? Theme.off
               : control.pressed ? Theme.accentPressed
               : control.hovered ? Theme.accentHover : Theme.accent
        border.width: 2
        border.color: Theme.panel

        FocusRing { shown: control.visualFocus; baseRadius: 7 }
        // Keyboard focus: a 1 px on-accent ring 1 px inside the knob's
        // accent (inside its 2 px panel ring), as on the other accent fills.
        Rectangle {
            objectName: "accentFocusFrame"
            anchors.fill: parent
            anchors.margins: 3
            radius: width / 2
            color: "transparent"
            border.width: 1
            border.color: Theme.textOnAccent
            visible: control.visualFocus && control.enabled
        }
    }

    background: Item {
        implicitWidth: control.horizontal ? 200 : Theme.ctlHeight
        implicitHeight: control.horizontal ? Theme.ctlHeight : 200

        Rectangle {
            id: track
            x: control.leftPadding + (control.horizontal ? 0 : (control.availableWidth - width) / 2)
            y: control.topPadding + (control.horizontal ? (control.availableHeight - height) / 2 : 0)
            width: control.horizontal ? control.availableWidth : 4
            height: control.horizontal ? 4 : control.availableHeight
            radius: 2
            color: control.enabled ? Theme.ctlBorder : Theme.border
            scale: control.horizontal && control.mirrored ? -1 : 1

            Rectangle {
                y: control.horizontal ? 0 : control.visualPosition * parent.height
                width: control.horizontal ? control.position * parent.width : 4
                height: control.horizontal ? 4 : control.position * parent.height
                radius: 2
                color: control.enabled ? Theme.accent : Theme.off
            }
        }
    }
}
