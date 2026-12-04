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

    background: Rectangle {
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
