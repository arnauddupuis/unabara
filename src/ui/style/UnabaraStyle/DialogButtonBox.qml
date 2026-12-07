import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// DialogButtonBox: a row of OUR buttons (the `Button {}` below resolves to
// this style's Button.qml), at their natural width, right-aligned, 8 px
// apart; the accept / yes button is the primary (highlighted) one. No
// ground of its own: it sits on the dialog's panel surface. In a dialog too
// narrow for the row, the buttons share its width instead (Qt's own
// layout), so none is drawn — and clickable — outside the dialog.
//
// OUR Button is the point of this file: it takes focus on click on every
// platform (Qt's own default is tab-only on macOS), so a click on OK
// commits a value half-typed in a SpinBox BEFORE the dialog's onAccepted
// reads it.
//
// The button ORDER is the platform's (buttonLayout is not pinned): the
// restyle changes the look, not where a user expects OK.
T.DialogButtonBox {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    contentWidth: (contentItem as ListView)?.contentWidth ?? 0

    spacing: 8
    padding: 12
    // What the row needs at natural button widths. Computed from the
    // buttons themselves, not from contentWidth: that one follows the
    // layout this very value selects.
    readonly property real naturalRowWidth: {
        let total = 0
        for (let i = 0; i < count; ++i) {
            const button = itemAt(i)
            if (button)
                total += button.implicitWidth
        }
        return total + Math.max(0, count - 1) * spacing
    }
    // (Half a pixel of slack: in a dialog sized by this very row the two
    // sides are the same sum, taken twice.)
    alignment: naturalRowWidth <= availableWidth + 0.5 ? Qt.AlignRight : 0

    // The accept / yes button (the primary one), or null.
    function acceptButton() {
        for (let i = 0; i < count; ++i) {
            const button = itemAt(i)
            if (button && button.visible
                    && (button.T.DialogButtonBox.buttonRole === T.DialogButtonBox.AcceptRole
                        || button.T.DialogButtonBox.buttonRole === T.DialogButtonBox.YesRole))
                return button
        }
        return null
    }

    // A click on the accept button when it is enabled (false otherwise). A
    // click, not accept(): a site's footer onAccepted (the export dialog's)
    // runs as for a mouse click.
    function clickAcceptButton() {
        const button = acceptButton()
        if (!button || !button.enabled)
            return false
        button.click()
        return true
    }

    // Return / keypad Enter on a button of this row (the rest of a dialog:
    // Dialog.qml's shortcut): the accept button's click — not from another
    // focused button (Return on a focused Cancel must not accept), not for a
    // held key (auto-repeat: it would accept the NEXT dialog too). In those
    // two cases the key is used up here all the same (a Keys handler takes
    // the event unless it says otherwise): nothing above a dialog's footer
    // wants Return. Where the platform presses a focused button with Return
    // (GTK), the button takes the key first and this never runs: one click
    // either way.
    function pressAcceptButton(event) {
        if (event.isAutoRepeat)
            return
        const focused = Window.activeFocusItem
        if (focused instanceof T.Button && focused !== acceptButton())
            return
        if (clickAcceptButton())
            event.accepted = true
    }
    Keys.onReturnPressed: (event) => control.pressAcceptButton(event)
    Keys.onEnterPressed: (event) => control.pressAcceptButton(event)

    delegate: Button {
        highlighted: T.DialogButtonBox.buttonRole === T.DialogButtonBox.AcceptRole
                     || T.DialogButtonBox.buttonRole === T.DialogButtonBox.YesRole
    }

    contentItem: ListView {
        implicitWidth: contentWidth
        implicitHeight: Theme.ctlHeight
        model: control.contentModel
        spacing: control.spacing
        orientation: ListView.Horizontal
        boundsBehavior: Flickable.StopAtBounds
        snapMode: ListView.SnapToItem
    }

    background: Item {
        implicitHeight: Theme.ctlHeight
    }
}
