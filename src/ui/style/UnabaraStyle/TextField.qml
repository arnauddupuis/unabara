import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// TextField (approved mockups): 28 px, sunken fill, control border; focused
// = accent border + tint halo (shown on ANY focus, mouse included: it marks
// where typing goes). Read-only = panel fill, quiet border; disabled = no
// fill, Theme.off text. The text sits on the shared row baseline.
//
// A read-only field is for reading: a text that does not fit shows its
// START (Qt leaves the cursor after a text set from outside and scrolls to
// it: the app's directory fields were cut at the front). The rest stays
// reachable with the keyboard or a drag. An editable field is Qt's.
T.TextField {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: implicitBackgroundWidth + leftInset + rightInset
                   || Math.max(contentWidth, placeholder.implicitWidth) + leftPadding + rightPadding
    // Not derived from topPadding (which is derived from height): no loop.
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + 8,
                             placeholder.implicitHeight + 8)

    hoverEnabled: true
    selectByMouse: true

    function showStartWhenReadOnly() {
        if (control.readOnly)
            control.cursorPosition = 0
    }
    onTextChanged: control.showStartWhenReadOnly()
    onReadOnlyChanged: control.showStartWhenReadOnly()
    Component.onCompleted: control.showStartWhenReadOnly()

    leftPadding: 8
    rightPadding: 8
    topPadding: Theme.ctlBaseline(control.height) - metrics.ascent
    bottomPadding: 0
    verticalAlignment: TextInput.AlignTop

    color: control.enabled ? Theme.text : Theme.off
    selectionColor: Theme.accent
    selectedTextColor: Theme.textOnAccent
    placeholderTextColor: control.enabled ? Theme.dim : Theme.off

    FontMetrics {
        id: metrics
        font: control.font
    }

    Text {
        id: placeholder
        x: control.leftPadding
        y: control.topPadding
        width: control.width - (control.leftPadding + control.rightPadding)
        height: control.height - (control.topPadding + control.bottomPadding)
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        verticalAlignment: Text.AlignTop
        horizontalAlignment: control.effectiveHorizontalAlignment
        visible: !control.length && !control.preeditText
                 && (!control.activeFocus || control.horizontalAlignment !== Qt.AlignHCenter)
        elide: Text.ElideRight
        renderType: control.renderType
    }

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: Theme.ctlHeight
        radius: Theme.radius
        color: !control.enabled ? "transparent"
               : control.readOnly ? Theme.panel : Theme.sunken
        // Focus: 2 px of accent (with ctlBorder at 3:1 a 1 px accent edge
        // was too close to the resting one); drawn inside, nothing moves.
        border.width: control.activeFocus && control.enabled && !control.readOnly ? 2 : 1
        border.color: !control.enabled || control.readOnly ? Theme.border
                      : control.activeFocus ? Theme.accent
                      : control.hovered ? Theme.dim : Theme.ctlBorder

        FocusRing { shown: control.activeFocus && control.enabled && !control.readOnly }
    }
}
