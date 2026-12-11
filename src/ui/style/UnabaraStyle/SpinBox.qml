import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// SpinBox (approved mockups): text at left in the number face, stacked
// up/down chevrons in a 20 px column at right.
//
// Contract (asserted by ui_style_test; src/ui/qml/TimelineView.qml's Video
// Offset box relies on it):
//  - contentItem IS a TextInput that only DISPLAYS control.displayText and
//    hands typed text to the template. The template commits it through
//    valueFromText on Enter or focus loss — once, never per keystroke.
//  - Nothing in this file assigns control.value from JavaScript. The KDE
//    desktop style did (on every keystroke), which broke plain `value:`
//    bindings at the app's sites.
//  - Style defaults a site value overrides: editable (true — every app
//    SpinBox was typeable under the KDE style, most without saying so),
//    textFromValue without group separators ("1920", not "1,920").
//  - The mouse wheel does not step the value (the KDE style's did): a notch
//    over a SpinBox is left to whatever contains it — a panel scrolls, in a
//    toolbar nothing happens. A site may set `wheelEnabled: true` (an app
//    file that does must be listed in ui_style_test's
//    appSitesLeaveTheWheelOff).
//  - `live` stays false: no commit while typing.
//  - The validator does not bound the typed number by from / to (see it
//    below): the commit clamps. A site with its own validator (a
//    non-identity box) keeps it.
T.SpinBox {
    id: control

    readonly property bool unabaraStyled: true

    readonly property int arrowsWidth: 20

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            Math.max(widest.width + 2, contentItem.implicitWidth)
                            + leftPadding + rightPadding)
    // Not derived from the content's implicit height, which includes the
    // baseline padding computed from `height`: no binding loop.
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             widest.height + 8)

    editable: true
    wheelEnabled: false
    hoverEnabled: true
    inputMethodHints: Qt.ImhFormattedNumbersOnly
    font.family: Theme.numFamily
    // The number size of the look (Share Tech Mono runs small: 14 px in the
    // Unabara look, 13 elsewhere). A site's own font.* still wins.
    font.pixelSize: Theme.numPx

    verticalPadding: 0
    leftPadding: control.mirrored ? control.arrowsWidth + 6 : 8
    rightPadding: control.mirrored ? 8 : control.arrowsWidth + 6

    // Any whole number of up to nine digits may be typed (a longer one
    // stops at nine, far beyond any range); the template's commit clamps it
    // to from..to and the field then shows what is stored. Bounded by
    // from / to, Qt's IntValidator REFUSED the keystroke that made a number
    // longer than the limit: "100" in a 1-60 box stopped at "10" and was
    // committed as such. The sign follows the range: a box without negative
    // values takes no minus sign (a lone "-" would commit as 0).
    validator: IntValidator {
        locale: control.locale.name
        bottom: Math.min(control.from, control.to) < 0 ? -999999999 : 0
        top: Math.max(control.from, control.to) > 0 ? 999999999 : 0
    }

    textFromValue: function(value, locale) {
        return Number(value).toLocaleString(locale, 'f', 0).split(locale.groupSeparator).join("")
    }

    contentItem: TextInput {
        z: 2
        text: control.displayText
        clip: width < implicitWidth
        font: control.font
        color: control.enabled ? Theme.text : Theme.off
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        selectByMouse: true
        horizontalAlignment: Qt.AlignLeft
        verticalAlignment: Qt.AlignTop
        // The shared row baseline, whatever the number face's metrics.
        topPadding: Theme.ctlBaseline(control.height) - metrics.ascent
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: control.inputMethodHints

        FontMetrics {
            id: metrics
            font: control.font
        }
    }

    // As wide as the widest value the box can show (as in the KDE style),
    // so a box sized by its implicit width never clips its own range.
    TextMetrics {
        id: widest
        font: control.font
        text: {
            // textFromValue is a JS function value (a site may replace
            // it), called through a local like any JS function.
            const format = control.textFromValue
            const a = format(control.from, control.locale)
            const b = format(control.to, control.locale)
            return a.length > b.length ? a : b
        }
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 1 : control.width - width - 1
        y: 1
        implicitWidth: control.arrowsWidth
        implicitHeight: Theme.ctlHeight / 2 - 1
        width: control.arrowsWidth
        height: Math.floor(control.height / 2) - 1
        color: !control.enabled ? "transparent"
               : control.up.pressed ? Theme.ctlPressed
               : control.up.hovered ? Theme.ctlHover : "transparent"
        UIcon {
            anchors.centerIn: parent
            name: "chevron-up"
            size: 12
            color: control.enabled && control.value !== Math.max(control.from, control.to)
                   ? Theme.dim : Theme.off
        }
    }

    down.indicator: Rectangle {
        x: control.mirrored ? 1 : control.width - width - 1
        y: Math.floor(control.height / 2) + 1
        implicitWidth: control.arrowsWidth
        implicitHeight: Theme.ctlHeight / 2 - 1
        width: control.arrowsWidth
        height: control.height - Math.floor(control.height / 2) - 2
        color: !control.enabled ? "transparent"
               : control.down.pressed ? Theme.ctlPressed
               : control.down.hovered ? Theme.ctlHover : "transparent"
        UIcon {
            anchors.centerIn: parent
            name: "chevron-down"
            size: 12
            color: control.enabled && control.value !== Math.min(control.from, control.to)
                   ? Theme.dim : Theme.off
        }
    }

    background: Rectangle {
        implicitWidth: 72
        implicitHeight: Theme.ctlHeight
        radius: Theme.radius
        color: control.enabled ? Theme.sunken : "transparent"
        // Focus: 2 px of accent (with ctlBorder at 3:1 a 1 px accent edge
        // was too close to the resting one), drawn inside; the arrow
        // column's grounds and dividers would cover its inner pixel there,
        // so `focusEdge` below repeats it on top of them.
        border.width: control.enabled && control.activeFocus ? 2 : 1
        border.color: !control.enabled ? Theme.border
                      : control.activeFocus ? Theme.accent
                      : control.hovered ? Theme.dim : Theme.ctlBorder

        // The arrow column: a divider on its inner edge, one between the
        // two arrows.
        Rectangle {
            x: control.mirrored ? control.arrowsWidth + 1 : parent.width - control.arrowsWidth - 2
            y: 1
            width: 1
            height: parent.height - 2
            color: control.enabled ? Theme.ctlBorder : Theme.border
        }
        Rectangle {
            x: control.mirrored ? 1 : parent.width - control.arrowsWidth - 1
            y: Math.floor(parent.height / 2)
            width: control.arrowsWidth
            height: 1
            color: control.enabled ? Theme.ctlBorder : Theme.border
        }

        FocusRing { shown: control.enabled && control.activeFocus }
    }

    // The 2 px focus edge again, ABOVE the arrow grounds (hovered or
    // pressed, they lie over the background's inner pixel) and the
    // dividers, so it stays whole all the way round. Drawn only: no input,
    // and it moves nothing.
    Rectangle {
        objectName: "focusEdge"
        parent: control
        x: control.background ? control.background.x : 0
        y: control.background ? control.background.y : 0
        width: control.background ? control.background.width : control.width
        height: control.background ? control.background.height : control.height
        z: 3
        radius: Theme.radius
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
        visible: control.enabled && control.activeFocus
    }
}
