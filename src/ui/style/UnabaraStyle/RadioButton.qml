import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// RadioButton (approved mockups): 16 px circle, sunken fill; checked =
// accent border + 8 px accent dot. Same geometry contract as CheckBox
// (main.qml's radioTextIndent(): leftPadding + indicator.width + spacing).
T.RadioButton {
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

    indicator: Rectangle {
        implicitWidth: 16
        implicitHeight: 16
        x: control.text ? (control.mirrored ? control.width - width - control.rightPadding : control.leftPadding)
                        : control.leftPadding + (control.availableWidth - width) / 2
        y: control.topPadding + Math.round((control.availableHeight - height) / 2)
        radius: width / 2
        color: !control.enabled ? "transparent"
               : control.down ? Theme.ctlPressed : Theme.sunken
        border.width: 1
        border.color: !control.enabled ? (control.checked ? Theme.off : Theme.border)
                      : control.checked || control.visualFocus || control.hovered ? Theme.accent
                      : Theme.ctlBorder

        Rectangle {
            anchors.centerIn: parent
            visible: control.checked
            width: 8
            height: 8
            radius: 4
            color: !control.enabled ? Theme.off
                   : control.down ? Theme.accentPressed
                   : control.hovered ? Theme.accentHover : Theme.accent

            // Keyboard focus on a checked button: a 1 px on-accent ring 1 px
            // inside the dot (the circle's edge is already the accent).
            Rectangle {
                objectName: "accentFocusFrame"
                anchors.fill: parent
                anchors.margins: 1
                radius: width / 2
                color: "transparent"
                border.width: 1
                border.color: Theme.textOnAccent
                visible: control.visualFocus && control.enabled
            }
        }

        FocusRing { shown: control.visualFocus; baseRadius: 8 }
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
