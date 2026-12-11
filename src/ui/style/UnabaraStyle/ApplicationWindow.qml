import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// The window is where the theme meets everything that is NOT one of our
// control files: plain items that read `palette.*`, and anything still drawn
// by Qt's own controls (the non-native QtQuick.Dialogs fallbacks, which
// import the Basic style themselves and draw from the palette). Every
// control type the app uses has its own file here since chunk 3. One
// mapping, here.
//
// Style rules (every file in this directory): root is a QtQuick.Templates
// type, QtQuick.Controls is never imported, and nothing tests Theme.look —
// differences between looks are tokens in Theme.qml.
T.ApplicationWindow {
    id: window

    // Marker read by ui_style_test: tells our control file from a fallback
    // one that merely looks themed through the palette.
    readonly property bool unabaraStyled: true

    color: Theme.bg

    // Window font only — never QApplication::setFont(): the overlay and
    // profile renderers paint with the application default font, so an
    // app-wide font would change exports.
    font.family: Theme.uiFamily
    font.pixelSize: Theme.uiPx

    // The three text roles are set per colour group, never through the
    // all-group form (palette.text: ...): that form also writes the
    // disabled group and, at initial evaluation, lands after the
    // palette.disabled.* bindings below — every disabled control then
    // starts in the enabled text colour.
    palette.window: Theme.bg
    palette.active.windowText: Theme.text
    palette.inactive.windowText: Theme.text
    palette.base: Theme.sunken
    palette.alternateBase: Theme.panel
    palette.active.text: Theme.text
    palette.inactive.text: Theme.text
    palette.button: Theme.ctl
    palette.active.buttonText: Theme.text
    palette.inactive.buttonText: Theme.text
    palette.brightText: Theme.textOnAccent
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.textOnAccent
    palette.placeholderText: Theme.dim
    palette.light: Theme.panel
    palette.midlight: Theme.panel
    palette.mid: Theme.border
    palette.dark: Theme.ctlBorder
    palette.shadow: "#000000"
    palette.link: Theme.accent
    palette.toolTipBase: Theme.panel
    palette.toolTipText: Theme.text

    palette.disabled.windowText: Theme.off
    palette.disabled.text: Theme.off
    palette.disabled.buttonText: Theme.off
}
