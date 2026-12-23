pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Menu: the popup-family surface (panel, control edge, radius; Popup.qml)
// holding our MenuItem rows, as wide as its widest row. 4 px of room above
// the first row and below the last, so a highlighted end row does not
// square off the rounded corners; 1 px at the sides keeps the edge visible.
// A menu taller than the window scrolls inside it, with a scroll indicator.
//
// Opens as an item of the window on every OS (never a native menu), and
// takes focus when it opens — so a value half-typed in a SpinBox is
// committed before any row's onTriggered runs.
T.Menu {
    id: control

    readonly property bool unabaraStyled: true

    // The Qt 6.8 formula (see Dialog.qml).
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    margins: 0
    overlap: 1
    horizontalPadding: 1
    verticalPadding: 4
    popupType: T.Popup.Item

    delegate: MenuItem {}

    contentItem: ListView {
        implicitHeight: contentHeight
        // The widest VISIBLE row, on whole pixels (a fractional width smears
        // the menu's right edge over two pixel columns). A row's text or
        // visibility can change while open: the binding re-evaluates on each
        // row's implicitWidth and visible.
        implicitWidth: {
            let widest = 0
            for (let i = 0; i < count; ++i) {
                const row = control.itemAt(i)
                if (row && row.visible)
                    widest = Math.max(widest, row.implicitWidth)
            }
            return Math.ceil(widest)
        }
        model: control.contentModel
        interactive: Window.window
                     ? contentHeight + control.topPadding + control.bottomPadding > control.height
                     : false
        clip: true
        currentIndex: control.currentIndex
        // The view follows the keyboard at once (as the combo list does).
        highlightMoveDuration: 0

        T.ScrollIndicator.vertical: ScrollIndicator {}
    }

    background: Rectangle {
        implicitWidth: 160
        implicitHeight: Theme.ctlHeight
        color: Theme.panel
        border.width: 1
        border.color: Theme.ctlBorder
        radius: Theme.radius
    }

    T.Overlay.modal: Rectangle {
        color: Theme.scrim
    }
    T.Overlay.modeless: Rectangle {
        color: Theme.scrimModeless
    }
}
