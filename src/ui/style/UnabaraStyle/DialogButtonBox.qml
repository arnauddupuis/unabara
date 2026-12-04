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
