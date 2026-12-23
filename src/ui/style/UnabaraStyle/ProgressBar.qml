import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ProgressBar: a 6 px bar, accent fill on a border-coloured track (not the
// slider's ctlBorder track: accent on ctlBorder is 2.17:1 in the default
// look, accent on border passes 3:1 in all six). Disabled: an `off` fill.
// The bar stays 6 px and vertically centred whatever height a site gives
// the control (the video-export dialog gives it 24 px and draws its own
// pulse centred on it).
//
// Indeterminate: an accent block sliding through the track, the one
// animation this control needs to work at all. It runs only while the bar
// is indeterminate AND shown — a closed dialog's bar costs nothing.
//
// Plain items only: Basic's ProgressBarImpl lives in a private module.
T.ProgressBar {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    readonly property int thickness: 6

    contentItem: Item {
        implicitWidth: 116
        implicitHeight: control.thickness

        Item {
            id: bar
            y: Math.round((parent.height - height) / 2)
            width: parent.width
            height: control.thickness
            clip: true

            Rectangle {
                objectName: "fill"
                visible: !control.indeterminate
                x: control.mirrored ? bar.width - width : 0
                width: control.position * bar.width
                height: bar.height
                radius: height / 2
                color: control.enabled ? Theme.accent : Theme.off
            }

            Rectangle {
                objectName: "block"
                // No initial value: qmllint 6.8 rejects a value plus the
                // animation below as a duplicate binding.
                property real phase
                visible: control.indeterminate
                width: Math.round(bar.width * 0.3)
                height: bar.height
                radius: height / 2
                x: -width + phase * (bar.width + width)
                color: control.enabled ? Theme.accent : Theme.off

                NumberAnimation on phase {
                    from: 0
                    to: 1
                    duration: 1400
                    loops: Animation.Infinite
                    running: control.indeterminate && control.visible
                }
            }
        }
    }

    background: Item {
        implicitWidth: 200
        implicitHeight: control.thickness

        Rectangle {
            objectName: "track"
            y: Math.round((parent.height - height) / 2)
            width: parent.width
            height: control.thickness
            radius: height / 2
            color: Theme.border
        }
    }
}
