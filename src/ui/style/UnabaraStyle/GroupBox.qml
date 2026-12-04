import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// GroupBox: Basic's geometry (title above a 1 px border frame, 12 px
// padding), the title in the heading type role — Orbitron uppercase in the
// Unabara look — dimmed when the box is disabled.
//
// The heading font is set on the TITLE only, never on control.font: a
// GroupBox's font is inherited by every control inside it, and would turn
// the whole box into uppercase Orbitron.
//
// The title row has a FIXED height (the body face's line height), not the
// title's own: the heading faces differ in line height between looks, and
// a look switch must not move every box on the page.
//
// contentItem stays the template's plain Item: app sites anchor a single
// layout into it (anchors.fill: parent).
T.GroupBox {
    id: control

    readonly property bool unabaraStyled: true

    readonly property real titleHeight: Math.ceil(Theme.uiMetrics.height)

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding,
                            implicitLabelWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    spacing: 6
    padding: 12
    topPadding: padding + (implicitLabelWidth > 0 ? control.titleHeight + spacing : 0)

    label: Text {
        x: control.leftPadding
        width: control.availableWidth
        height: control.titleHeight
        text: control.title
        font.family: Theme.headFamily
        font.pixelSize: Theme.headPx
        font.weight: Theme.headWeightOn
        font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
        font.letterSpacing: Theme.headSpacing
        color: control.enabled ? Theme.text : Theme.off
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        y: control.topPadding - control.bottomPadding
        width: parent.width
        height: parent.height - control.topPadding + control.bottomPadding
        color: "transparent"
        border.width: 1
        border.color: Theme.border
        radius: Theme.radius
    }
}
