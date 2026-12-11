import QtQuick
import UnabaraTheme

// A colour swatch (approved mock, mock.css .swatch): the face of a colour
// button. It FILLS the Button it is declared in, so the button keeps the
// click, the tooltip and the keyboard-focus halo (drawn just outside it);
// size the button, not the swatch:
//
//     Button {
//         id: curveColorButton
//         Layout.preferredWidth: 44
//         Layout.preferredHeight: Theme.ctlHeight
//         Swatch {
//             fill: root.generator ? root.generator.curveColor : "purple"
//             keyboardFocus: curveColorButton.visualFocus
//         }
//         onClicked: ...
//     }
//
// Look: the colour as fill, a 1 px Theme.ctlBorder outline WHATEVER the
// colour (white on a light panel, the panel colour itself, a dimmed fill
// all stay visible), Theme.radius corners. `unset` shows Theme.sunken for
// "no colour" (pair it with a "not set" hint beside the button);
// `fillOpacity` dims the colour alone (a disabled row), never the outline;
// `keyboardFocus` turns the outline to the accent, as the style's own
// focused button border, which the swatch covers. It covers the style's
// hover and pressed grounds as well, so the outline answers for those too:
// pass the button's `hovered` and `down` (Theme.dim under the mouse,
// Theme.text while pressed) — a site that forgets them gives a colour
// button with no pointer feedback at all.
//
// objectNames "swatch", "swatchFill", "swatchOutline" are what
// app_chrome_test looks the parts up by.
Item {
    id: swatch
    objectName: "swatch"
    property color fill
    property bool unset: false
    property real fillOpacity: 1.0
    property bool keyboardFocus: false
    property bool hovered: false
    property bool down: false
    anchors.fill: parent

    Rectangle {
        objectName: "swatchFill"
        anchors.fill: parent
        radius: Theme.radius
        color: swatch.unset ? Theme.sunken : swatch.fill
        opacity: swatch.fillOpacity
    }
    Rectangle {
        objectName: "swatchOutline"
        anchors.fill: parent
        radius: Theme.radius
        color: "transparent"
        border.width: 1
        border.color: swatch.keyboardFocus ? Theme.accent
                      : swatch.down ? Theme.text
                      : swatch.hovered ? Theme.dim : Theme.ctlBorder
    }
}
