import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Popup: background and padding only — the panel surface with a control
// border, like the combo list. Modal / modeless dimming as in Basic.
T.Popup {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    padding: 12

    background: Rectangle {
        color: Theme.panel
        border.width: 1
        border.color: Theme.ctlBorder
        radius: Theme.radius
    }

    T.Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.5)
    }
    T.Overlay.modeless: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.12)
    }
}
