import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// Label: the default text and link colours ONLY. Dozens of app sites set
// their own color / font.* — a site value always wins over these defaults,
// so nothing else is set here (the font comes from the window).
T.Label {
    id: control

    readonly property bool unabaraStyled: true

    color: control.enabled ? Theme.text : Theme.off
    linkColor: Theme.accent
}
