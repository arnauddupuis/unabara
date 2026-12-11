pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import UnabaraTheme

// ComboBox (approved mockups): 28 px, control fill, `chevron-down` glyph,
// keyboard-focus ring. The open list is our Popup look (panel, control
// border) holding our ItemDelegate rows: the highlighted row is accent +
// textOnAccent (readable — Basic's was not, against this palette), the
// current row is bold, and a long list (the app's font combo lists every
// installed family) scrolls inside the window with a scroll indicator.
//
// The implicit width fits the widest entry (as the KDE desktop style).
// The mouse wheel does NOT cycle the entries (the KDE style's did): a notch
// over a closed combo is left to whatever contains it — a panel scrolls, in a
// toolbar nothing happens. The open list scrolls with the wheel as any list
// does. `editable: true` gets a sunken text field (the app has no editable
// combo; basic support only).
T.ComboBox {
    id: control

    readonly property bool unabaraStyled: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    hoverEnabled: true
    // Click focus (Qt's own default for a ComboBox, stated because the app
    // depends on it): a typed SpinBox value commits on focus loss, and a
    // combo's handlers can change what the editor applies to (the Template
    // and Editing combos), so the click must take focus first. See Button.qml.
    focusPolicy: Qt.StrongFocus
    // The wheel is ignored (Qt's own default, stated here because it is a
    // decision): one notch over the Template combo used to load another
    // template and reset undo while the user only meant to scroll the panel.
    // A site may set `wheelEnabled: true`; it must then also set
    // `focusPolicy: Qt.WheelFocus`, or a value half-typed in a SpinBox is
    // committed AFTER the combo's onActivated ran — onto the new target.
    // (An app file that does so must be listed in ui_style_test's
    // appSitesLeaveTheWheelOff, which otherwise fails.)
    wheelEnabled: false
    implicitContentWidthPolicy: T.ComboBox.WidestText
    verticalPadding: 0
    leftPadding: control.mirrored ? 8 + 16 + 8 : 10
    rightPadding: control.mirrored ? 10 : 8 + 16 + 8

    delegate: ItemDelegate {
        required property var model
        required property int index

        width: ListView.view ? ListView.view.width : implicitWidth
        text: model[control.textRole]
        font.weight: control.currentIndex === index ? Font.DemiBold : Font.Normal
        highlighted: control.highlightedIndex === index
        hoverEnabled: control.hoverEnabled
    }

    indicator: UIcon {
        x: control.mirrored ? 8 : control.width - width - 8
        y: Math.round((control.height - height) / 2)
        name: "chevron-down"
        size: 16
        color: control.enabled ? Theme.dim : Theme.off
    }

    contentItem: T.TextField {
        leftPadding: 0
        rightPadding: 0
        topPadding: Theme.ctlBaseline(control.height) - metrics.ascent
        bottomPadding: 0
        verticalAlignment: TextInput.AlignTop

        // Not editable: the field stays empty and the elided label below
        // shows the current entry — a TextInput cannot elide, so a long
        // entry in a narrow combo was cut mid-letter.
        text: control.editable ? control.editText : ""
        enabled: control.editable
        autoScroll: control.editable
        readOnly: control.down
        inputMethodHints: control.inputMethodHints
        validator: control.validator
        selectByMouse: control.selectTextByMouse
        font: control.font
        color: control.enabled ? Theme.text : Theme.off
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent

        FontMetrics {
            id: metrics
            font: control.font
        }

        Text {
            visible: !control.editable
            width: parent.width
            y: parent.topPadding
            text: control.displayText
            font: control.font
            color: parent.color
            elide: Text.ElideRight
        }
    }

    background: Rectangle {
        // Sized by its widest entry (implicitContentWidthPolicy), as the
        // KDE style did; this is only a floor for very short lists.
        implicitWidth: 80
        implicitHeight: Theme.ctlHeight
        radius: Theme.radius
        color: !control.enabled ? "transparent"
               : control.editable ? Theme.sunken
               : control.down || control.popup.visible ? Theme.ctlPressed
               : control.hovered ? Theme.ctlHover : Theme.ctl
        // Focus (the FocusRing's condition): 2 px of accent, drawn inside —
        // with ctlBorder at 3:1 a 1 px accent edge was too close to the
        // resting one. An open list keeps its 1 px accent edge.
        border.width: control.enabled && (control.visualFocus || (control.editable && control.activeFocus)) ? 2 : 1
        border.color: !control.enabled ? Theme.border
                      : control.visualFocus || control.popup.visible
                        || (control.editable && control.activeFocus) ? Theme.accent
                      : Theme.ctlBorder

        FocusRing {
            shown: control.enabled && (control.visualFocus || (control.editable && control.activeFocus))
        }
    }

    popup: Popup {
        y: control.height + 2
        width: control.width
        // Never taller than the window: a long list scrolls inside it.
        height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding,
                         (T.Overlay.overlay ? T.Overlay.overlay.height : implicitHeight)
                         - topMargin - bottomMargin)
        topMargin: 6
        bottomMargin: 6
        padding: 1

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0

            T.ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
