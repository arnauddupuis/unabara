import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// CheckBox (approved mockups): 16 px box, radius 3, sunken fill; checked =
// accent fill + our `check` glyph; partially checked = a dash.
//
// Geometry kept as Basic's: the indicator sits at leftPadding and the text
// starts at indicator.width + spacing — main.qml's radioTextIndent()
// computes leftPadding + indicator.width + spacing to align hint labels
// under the text.
T.CheckBox {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Click focus on every platform (Qt defaults to TabFocus on macOS only):
    // clicking this control then takes focus from a SpinBox / field being
    // typed into, which commits the typed value first. See Button.qml.
    focusPolicy: Qt.StrongFocus
    padding: 4
    horizontalPadding: 0
    spacing: 8

    readonly property bool ticked: control.checkState !== Qt.Unchecked

    indicator: Rectangle {
        implicitWidth: 16
        implicitHeight: 16
        x: control.text ? (control.mirrored ? control.width - width - control.rightPadding : control.leftPadding)
                        : control.leftPadding + (control.availableWidth - width) / 2
        y: control.topPadding + Math.round((control.availableHeight - height) / 2)
        radius: 3
        color: !control.enabled ? (control.ticked ? Theme.off : "transparent")
               : control.ticked ? (control.down ? Theme.accentPressed
                                   : control.hovered ? Theme.accentHover : Theme.accent)
               : control.down ? Theme.ctlPressed : Theme.sunken
        border.width: 1
        border.color: !control.enabled ? (control.ticked ? Theme.off : Theme.border)
                      : control.ticked || control.visualFocus || control.hovered ? Theme.accent
                      : Theme.ctlBorder

        UIcon {
            anchors.centerIn: parent
            visible: control.checkState === Qt.Checked
            name: "check"
            size: 14
            color: control.enabled ? Theme.textOnAccent : Theme.panel
        }
        Rectangle {
            anchors.centerIn: parent
            visible: control.checkState === Qt.PartiallyChecked
            width: 8
            height: 2
            radius: 1
            color: control.enabled ? Theme.textOnAccent : Theme.panel
        }

        FocusRing { shown: control.visualFocus; baseRadius: 3 }
        // Keyboard focus on a ticked box: a 1 px on-accent frame 2 px
        // inside the accent fill (the accent edge cannot be seen on it).
        Rectangle {
            objectName: "accentFocusFrame"
            anchors.fill: parent
            anchors.margins: 2
            radius: 1
            color: "transparent"
            border.width: 1
            border.color: Theme.textOnAccent
            visible: control.visualFocus && control.ticked && control.enabled
        }
    }

    contentItem: Text {
        leftPadding: control.indicator && !control.mirrored ? control.indicator.width + control.spacing : 0
        rightPadding: control.indicator && control.mirrored ? control.indicator.width + control.spacing : 0
        text: control.text
        font: control.font
        color: control.enabled ? Theme.text : Theme.off
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
}
