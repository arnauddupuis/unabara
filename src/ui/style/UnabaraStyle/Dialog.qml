import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Dialog: the popup-family surface (panel, control edge, radius), 12 px
// padding, a title strip and OUR button row.
//
// CENTRED IN THE WINDOW by default (the app's dialogs set no position):
// parented to the window's overlay, with x / y bindings. NOT anchors.centerIn
// (the KDE style's form): that silently overrides a site's own x / y. With
// bindings, a site's x / y, `parent:` or `anchors.centerIn` simply wins,
// without a warning. (A site x / y is window-relative, as the overlay is
// the parent.) Whole pixels, so the edge and the text stay sharp.
//
// Title strip: a FIXED 42 px (its 1 px rule included), so a look switch —
// Orbitron and DejaVu have different line heights — never moves the
// content; the title in the heading type role, set on the title label ONLY
// (Dialog.font is inherited by everything inside the dialog). No strip at
// all for an empty title, and no empty button band for a dialog without
// standard buttons.
//
// Size: the Qt 6.8 formula (contentWidth / contentHeight). The Qt 6.10 one
// (implicitContentWidth / Height) ignores an explicit contentHeight on
// 6.8 — the export dialog sets one — and collapsed that dialog to its
// header and footer on the Qt floor.
//
// Return / keypad Enter = a click on the accept button (the highlighted
// Accept / Yes one of the footer box), when it is enabled. One mechanism
// for every dialog, in two parts. The footer box takes the key from its own
// focused button (DialogButtonBox.qml). Everywhere else in the dialog — the
// content, or the popup itself at the opening — the Shortcut below does,
// ENABLED only while the dialog is open, its accept button enabled and the
// keyboard focus inside the dialog on a control that does not use Return
// itself: not a text field or a SpinBox (their Return commits the typed
// text; a field whose onAccepted accepts has accepted already), not a
// ComboBox (its list takes Return), not a button other than the accept one
// (Return on a focused Cancel must not accept). So it never fires while the
// dialog is closed, and never takes Return from the main window. A held key
// (auto-repeat) presses nothing: it would accept the NEXT dialog too. Why
// not a Keys handler on a parent of the content: the popup's own item takes
// none, and replacing the content item to have one made Qt 6.8 report a
// binding loop on the dialog's implicit width under the GTK platform theme
// (a dialog with no width of its own: Save preset). A site with its own
// footer (What's New) has no accept button, so no Return. A dialog with
// `keyboardDefault: false` (below) has no Return shortcut either: there the
// key presses the accept button only once the user has moved onto it.
T.Dialog {
    id: control

    readonly property bool unabaraStyled: true

    parent: T.Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding,
                            implicitHeaderWidth,
                            implicitFooterWidth)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding
                             + (implicitHeaderHeight > 0 ? implicitHeaderHeight + spacing : 0)
                             + (implicitFooterHeight > 0 ? implicitFooterHeight + spacing : 0))

    padding: 12
    popupType: T.Popup.Item

    // false for a dialog that opens BY ITSELF (the update notice, a moment
    // after start-up): a Return or a Space typed for something else must
    // press nothing. The opening then gives the focus to no button (it
    // stays on the content item, as without an accept button) and the
    // Return shortcut is off. A button the user has moved onto himself
    // (Tab) takes Return and Space as everywhere.
    property bool keyboardDefault: true

    // The Return shortcut (see the top of this file).
    readonly property Item focusedItem: contentItem ? contentItem.Window.activeFocusItem : null
    readonly property bool acceptEnabled: {
        const box = control.footer as DialogButtonBox
        const button = box ? box.acceptButton() : null
        return button !== null && button.enabled
    }
    // Is a Return with the keyboard on `item` the dialog's? The popup's own
    // item (the focus at the opening) or a control of the content that does
    // not use the key itself.
    function returnIsTheDialogs(item) {
        if (!item || !control.contentItem)
            return false
        if (item === control.contentItem.parent)
            return true
        if (item instanceof TextInput || item instanceof TextEdit
                || item instanceof T.ComboBox || item instanceof T.Button)
            return false
        for (let p = item; p; p = p.parent)
            if (p === control.contentItem)
                return true
        return false
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        autoRepeat: false
        enabled: control.opened && control.keyboardDefault && control.acceptEnabled
                 && control.returnIsTheDialogs(control.focusedItem)
        onActivated: (control.footer as DialogButtonBox).clickAcceptButton()
    }

    // At EVERY opening (not only the first: the popup's focus scope would
    // hand the keyboard back to whatever had it when the dialog last
    // closed), the focus goes to the accept button with the focus ring
    // showing (a keyboard focus reason). Without an enabled accept button,
    // or without a keyboard default (above), it stays on the content item,
    // off every button: the Cancel of a progress dialog must never take an
    // accidental Space or Return. A site
    // whose user acts elsewhere first (a name field to fill, its own footer)
    // moves the focus in its own onOpened, which runs after this one.
    onOpened: {
        control.focusArrivalPending = true
        const box = control.footer as DialogButtonBox
        const button = box ? box.acceptButton() : null
        if (button && button.enabled && control.keyboardDefault) {
            // A button the mouse clicked last time gets the focus back with
            // that click's reason (no ring), and a focus request on the item
            // that has it changes nothing: take it off the button first.
            if (button.activeFocus && control.contentItem)
                control.contentItem.forceActiveFocus()
            button.forceActiveFocus(Qt.TabFocusReason)
        } else if (control.contentItem) {
            control.contentItem.forceActiveFocus()
        }
    }

    // The focus given at the opening SHOWS, also when the dialog opens while
    // another window has the keyboard: in the app, a file dialog, closing —
    // the import then raises the error box or the dive list before the main
    // window is active again. The window's activation hands the focus back
    // with its OWN reason, which draws no ring: ActiveWindowFocusReason on
    // X11 (and offscreen), OtherFocusReason on Wayland. So the first time
    // the focus arrives in the dialog after an opening, an arrival with one
    // of those two reasons is given the keyboard reason the opening gave
    // (taken off the item first: a focus request on the item that has it
    // changes nothing). An arrival by the user's own click or key keeps its
    // reason, and so does the focus the opening itself gives. Armed at
    // EVERY opening, not only when the window is inactive then: in the app
    // the main window already reports itself active when the import raises
    // the dialog, and the focus still comes back afterwards. Later
    // activations (the user switching windows) are Qt's.
    property bool focusArrivalPending: false
    onClosed: focusArrivalPending = false
    Connections {
        target: control.contentItem ? control.contentItem.Window.window : null
        enabled: control.focusArrivalPending
        function onActiveFocusItemChanged() {
            const item = control.contentItem.Window.window.activeFocusItem
            const popupItem = control.contentItem.parent
            let inside = false
            for (let p = item; p && !inside; p = p.parent)
                inside = p === popupItem
            if (!inside)
                return
            control.focusArrivalPending = false
            const focused = item as T.Control
            if (focused && (focused.focusReason === Qt.ActiveWindowFocusReason
                            || focused.focusReason === Qt.OtherFocusReason)) {
                control.contentItem.forceActiveFocus()
                focused.forceActiveFocus(Qt.TabFocusReason)
            }
        }
    }

    background: Rectangle {
        // Read by the app's toast (ToastNotification.qml), which never
        // covers an open modal dialog.
        readonly property bool unabaraModalDialog: control.modal
        color: Theme.panel
        border.width: 1
        border.color: Theme.ctlBorder
        radius: Theme.radius
    }

    header: Item {
        readonly property bool titled: control.title.length > 0
        visible: titled
        implicitWidth: titled ? titleLabel.implicitWidth + 24 : 0
        implicitHeight: titled ? 42 : 0

        Label {
            id: titleLabel
            x: 12
            width: parent.width - 24
            height: 41
            verticalAlignment: Text.AlignVCenter
            text: control.title
            elide: Text.ElideRight
            color: Theme.text
            font.family: Theme.headFamily
            font.pixelSize: Theme.headPx
            font.weight: Theme.headWeightOn
            font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
            font.letterSpacing: Theme.headSpacing
        }
        // The rule under the title, stopping at the dialog's edge.
        Rectangle {
            objectName: "rule"
            x: 1
            y: 41
            width: parent.width - 2
            height: 1
            color: Theme.border
        }
    }

    footer: DialogButtonBox {
        visible: count > 0
    }

    T.Overlay.modal: Rectangle {
        color: Theme.scrim
    }
    T.Overlay.modeless: Rectangle {
        color: Theme.scrimModeless
    }
}
