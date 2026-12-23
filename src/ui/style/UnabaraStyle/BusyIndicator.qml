pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// BusyIndicator: a ring of eight dots in the border colour, the leading
// three in accent, turning — drawn from plain items (Basic's
// BusyIndicatorImpl lives in a private module). It fills the control: no
// padding, so the clip card's 16 x 16 site (ClipStrip.qml) gets a 16 px
// spinner, not Basic's 4 px one.
//
// Not running: draws nothing and animates nothing (Qt's semantics: the
// control stays in the layout, empty). The rotation is the one animation
// this control needs; it also stops while the indicator is hidden.
T.BusyIndicator {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 0

    contentItem: Item {
        implicitWidth: Theme.ctlHeight
        implicitHeight: Theme.ctlHeight
        visible: control.running

        Item {
            id: spinner
            objectName: "spinner"

            readonly property real side: Math.min(parent.width, parent.height)
            readonly property real dot: Math.max(2, spinner.side / 5)

            width: spinner.side
            height: spinner.side
            anchors.centerIn: parent

            Repeater {
                model: 8
                delegate: Rectangle {
                    required property int index
                    readonly property real angle: index * Math.PI / 4
                    readonly property real reach: (spinner.side - spinner.dot) / 2

                    width: spinner.dot
                    height: spinner.dot
                    radius: spinner.dot / 2
                    x: reach + reach * Math.sin(angle)
                    y: reach - reach * Math.cos(angle)
                    color: index >= 3 ? Theme.border
                           : control.enabled ? Theme.accent : Theme.off
                }
            }

            RotationAnimation on rotation {
                from: 0
                to: 360
                duration: 1000
                loops: Animation.Infinite
                running: control.running && control.visible
            }
        }
    }
}
