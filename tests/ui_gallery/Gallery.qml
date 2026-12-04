pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

// Control gallery for Unabara's own Qt Quick Controls style.
//
// Written the way the app's QML is written — stock control names, plain
// unqualified `palette.*` reads, `import UnabaraTheme` only (NEVER `import
// UnabaraStyle`: that would bypass the style selection and make this page
// prove nothing). It shows every control type the app uses, in its states,
// plus the icon set and the theme's colour tokens, and has its own Style /
// Theme switch (no Config here: it writes the Theme singleton directly).
//
// ui_style_test drives this page. Items it inspects carry an objectName:
//   ratchet_<Type>   one instance of each control type (style-marker ratchet)
//   role_<name>      plain Rectangle filled with palette.<name>
//   probe_*          font-role, disabled-state, icon, SpinBox-contract and
//                    row-alignment probes (each one is read by a test slot)
//   icon_<name>      one UIcon per entry of Icons.paths
//   token_<name>     one swatch per Theme colour token
// Rename them only together with tests/ui_style_test.cpp.
ApplicationWindow {
    id: win
    objectName: "ratchet_ApplicationWindow"
    width: 1680
    height: 1080
    visible: true
    title: "Unabara control gallery"

    readonly property var lookIds: ["unabara", "deepblue", "neutral"]
    readonly property var lookNames: ["Unabara", "Deep Blue", "Neutral"]
    readonly property var schemeIds: ["system", "light", "dark"]
    readonly property var schemeNames: ["System", "Light", "Dark"]

    // Model value behind probe_spinMapped, in tenths (the box shows 20.0):
    // ui_style_test checks that this plain `value:` binding survives typing
    // and arrow steps.
    property int mappedBacking: 200
    // A long combo list, like the app's font combo (Qt.fontFamilies()).
    readonly property var longList: {
        const families = []
        for (let i = 0; i < 300; ++i)
            families.push("Font family " + i)
        return families
    }

    // Opens every popup type at once (screenshots and the open-popup
    // live-switch test). Each lands in its own part of the popup stage
    // (bottom right); the combo's list drops into the free space below it.
    function openPopups() {
        menu.popup(popupStage, 12, 12)
        plainPopup.open()
        dlg.open()
        explicitTip.open()
        comboNormal.popup.open()
    }
    function closePopups() {
        comboNormal.popup.close()
        explicitTip.close()
        dlg.close()
        plainPopup.close()
        menu.close()
    }

    header: ToolBar {
        objectName: "ratchet_ToolBar"
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            spacing: 8

            Label {
                text: "UNABARA"
                font.family: Theme.brandFamily
                font.pixelSize: 15
                font.weight: 700
                font.letterSpacing: 2
                color: Theme.brand
            }
            Label { text: "control gallery" }
            ToolSeparator { objectName: "ratchet_ToolSeparator" }
            Label { text: "Style" }
            ComboBox {
                model: win.lookNames
                currentIndex: win.lookIds.indexOf(Theme.lookId)
                onActivated: Theme.look = win.lookIds[currentIndex]
            }
            Label { text: "Theme" }
            ComboBox {
                model: win.schemeNames
                currentIndex: win.schemeIds.indexOf(Theme.schemeId)
                onActivated: Theme.scheme = win.schemeIds[currentIndex]
            }
            ToolSeparator {}
            ToolButton { text: "Open all popups"; onClicked: win.openPopups() }
            ToolButton { text: "Close popups"; onClicked: win.closePopups() }
            Item { Layout.fillWidth: true }
            Label {
                text: Theme.lookId + " / " + Theme.schemeId + (Theme.dark ? " (dark)" : " (light)")
                color: Theme.dim
            }
        }
    }

    // A titled box per control family.
    component Section: GroupBox {
        Layout.fillWidth: true
    }

    SplitView {
        objectName: "ratchet_SplitView"
        anchors.fill: parent

        // ── controls, three columns ──────────────────────────────────────
        ScrollView {
            // Named for ui_style_test: a wheel notch a control ignores
            // goes to the view the control sits in — this one, should the
            // page ever outgrow the window (it does not at 1680 x 1080) —
            // so the test puts it back to the top after its wheel checks.
            objectName: "probe_pageScroll"
            SplitView.fillWidth: true
            contentWidth: availableWidth

            RowLayout {
                width: parent.width
                spacing: 10

                // Column 1
                ColumnLayout {
                    Layout.preferredWidth: 1
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    Layout.margins: 8
                    spacing: 10

                    Section {
                        title: "Button"
                        objectName: "ratchet_GroupBox"
                        Flow {
                            anchors.fill: parent
                            spacing: 6
                            Button { objectName: "ratchet_Button"; text: "Normal" }
                            Button { objectName: "probe_disabledButton"; text: "Disabled"; enabled: false }
                            Button { text: "Highlighted"; highlighted: true }
                            Button { text: "Checked"; checkable: true; checked: true }
                            Button { text: "Flat"; flat: true }
                            Button {
                                text: "Focused"
                                Component.onCompleted: forceActiveFocus(Qt.TabFocusReason)
                            }
                            Button {
                                text: "With tooltip"
                                ToolTip.text: "Attached ToolTip (the form the app uses)"
                                ToolTip.visible: hovered
                                ToolTip.delay: 300
                            }
                            // icon.name drawn by OUR icon set, never the
                            // desktop icon theme.
                            Button { objectName: "probe_iconButton"; text: "Open"; icon.name: "document-open" }
                            Button {
                                objectName: "probe_iconOnlyButton"
                                text: "Save"
                                icon.name: "document-save"
                                display: AbstractButton.IconOnly
                            }
                            Button {
                                objectName: "probe_iconHighlighted"
                                text: "Save Template…"
                                icon.name: "document-save"
                                highlighted: true
                            }
                            Button { text: "Disabled"; icon.name: "document-open"; enabled: false }
                            Button { objectName: "probe_iconColorButton"; text: "Site colour"; icon.name: "warning"; icon.color: Theme.warn }
                            Button { objectName: "probe_unknownIconButton"; text: "Unknown icon"; icon.name: "no-such-icon-name" }
                            Button { text: "Under"; icon.name: "edit-undo"; display: AbstractButton.TextUnderIcon }
                        }
                    }

                    Section {
                        title: "CheckBox"
                        Flow {
                            anchors.fill: parent
                            spacing: 6
                            CheckBox { objectName: "ratchet_CheckBox"; text: "Unchecked" }
                            CheckBox { text: "Checked"; checked: true }
                            CheckBox { text: "Partial"; tristate: true; checkState: Qt.PartiallyChecked }
                            CheckBox { objectName: "probe_disabledCheckBox"; text: "Disabled"; enabled: false }
                            CheckBox {
                                objectName: "probe_disabledCheckedCheckBox"
                                text: "Disabled, checked"
                                enabled: false
                                checked: true
                            }
                        }
                    }

                    Section {
                        title: "RadioButton"
                        Flow {
                            anchors.fill: parent
                            spacing: 6
                            RadioButton { objectName: "ratchet_RadioButton"; text: "Checked"; checked: true }
                            RadioButton { text: "Unchecked" }
                            RadioButton { objectName: "probe_disabledRadio"; text: "Disabled"; enabled: false }
                            RadioButton { text: "Disabled, checked"; enabled: false; checked: true; autoExclusive: false }
                        }
                    }

                    Section {
                        title: "TextField"
                        ColumnLayout {
                            anchors.fill: parent
                            TextField {
                                objectName: "ratchet_TextField"
                                Layout.fillWidth: true
                                text: "Edited text"
                            }
                            TextField { Layout.fillWidth: true; placeholderText: "#RRGGBB (placeholder)" }
                            TextField { objectName: "probe_disabledTextField"; Layout.fillWidth: true; text: "Disabled"; enabled: false }
                            TextField { Layout.fillWidth: true; text: "Read-only"; readOnly: true }
                        }
                    }

                    // Last in its column: the open list drops into free space.
                    Section {
                        title: "ComboBox"
                        ColumnLayout {
                            anchors.fill: parent
                            // The model shapes the app uses: a JS string list
                            // (above), objects with textRole, a long list.
                            ComboBox {
                                objectName: "probe_comboObjects"
                                Layout.fillWidth: true
                                textRole: "name"
                                // Reads the mapped SpinBox when the entry changes
                                // (the app's Template and Editing combos act on
                                // the editor's scope): picking an entry by click
                                // must first commit text half-typed there, and a
                                // wheel notch over this combo must change nothing.
                                property int seenOnActivate: -1
                                onActivated: seenOnActivate = spinMapped.value
                                model: [{ name: "Unabara", id: "unabara" }, { name: "Deep Blue", id: "deepblue" },
                                        { name: "Neutral", id: "neutral" }]
                            }
                            ComboBox {
                                objectName: "probe_comboLong"
                                Layout.fillWidth: true
                                model: win.longList
                                currentIndex: 150
                            }
                            ComboBox { objectName: "probe_disabledCombo"; Layout.fillWidth: true; model: ["Disabled"]; enabled: false }
                            ComboBox { Layout.fillWidth: true; editable: true; model: ["Editable", "Second"] }
                            // Last: openPopups() opens this one, and its list
                            // drops into the free space below.
                            ComboBox {
                                id: comboNormal
                                objectName: "ratchet_ComboBox"
                                Layout.fillWidth: true
                                model: ["CCR Tek Rugged", "HUD Sonar Reticle Green", "Social Glass Dark"]
                            }
                        }
                    }
                }

                // Column 2
                ColumnLayout {
                    Layout.preferredWidth: 1
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    Layout.margins: 8
                    spacing: 10

                    Section {
                        title: "ToolBar, ToolButton, ToolSeparator"
                        ToolBar {
                            anchors.fill: parent
                            RowLayout {
                                ToolButton { objectName: "ratchet_ToolButton"; text: "Tool" }
                                ToolButton { text: "Import"; icon.name: "document-open" }
                                ToolButton { text: "Checked"; checkable: true; checked: true }
                                ToolSeparator {}
                                // The timeline's TimelineButton shape.
                                ToolButton {
                                    objectName: "probe_toolIconOnly"
                                    padding: 4
                                    icon.width: 16
                                    icon.height: 16
                                    icon.name: "zoom-in"
                                }
                                ToolButton { objectName: "probe_disabledToolButton"; text: "Disabled"; enabled: false }
                            }
                        }
                    }

                    Section {
                        title: "SpinBox"
                        GridLayout {
                            anchors.fill: parent
                            columns: 3
                            // No `editable:` here: typeable by the style's default.
                            SpinBox { objectName: "ratchet_SpinBox"; from: 0; to: 100; value: 42 }
                            SpinBox { objectName: "probe_disabledSpinBox"; from: 0; to: 100; value: 7; enabled: false }
                            // >= 1000: no group separator by default.
                            // Locale pinned to one WITH a group separator, so
                            // the check means something on any machine.
                            SpinBox {
                                objectName: "probe_spinThousands"
                                locale: Qt.locale("en_US")
                                from: 0
                                to: 5000
                                value: 1920
                            }
                            // Non-identity mapping (tenths), plain value binding.
                            SpinBox {
                                id: spinMapped
                                objectName: "probe_spinMapped"
                                from: 0
                                to: 1000
                                value: win.mappedBacking
                                validator: DoubleValidator { bottom: 0; top: 100; decimals: 1 }
                                textFromValue: function(value, locale) {
                                    return Number(value / 10).toLocaleString(locale, 'f', 1)
                                }
                                valueFromText: function(text, locale) {
                                    return Math.round(Number.fromLocaleString(locale, text) * 10)
                                }
                            }
                            // Site values beat the style defaults.
                            SpinBox { objectName: "probe_spinNotEditable"; editable: false; from: 0; to: 100; value: 3 }
                            SpinBox {
                                objectName: "probe_spinSiteText"
                                from: 0
                                to: 5000
                                value: 1920
                                textFromValue: function(value) { return value + " px" }
                            }
                            // Reads the mapped box in onClicked: a typed value
                            // must be committed before this runs.
                            Button {
                                objectName: "probe_readButton"
                                property int seen: -1
                                text: "Read value"
                                onClicked: seen = spinMapped.value
                            }
                            // A click target that never takes focus by itself
                            // (a bare MouseArea, like the overlay canvas cells).
                            // forceActiveFocus() FIRST is the app's idiom: it
                            // must commit a half-typed SpinBox before the rest
                            // of the handler runs.
                            Rectangle {
                                id: focusTaker
                                objectName: "probe_focusTaker"
                                property int seen: -1
                                implicitWidth: 96
                                implicitHeight: Theme.ctlHeight
                                radius: Theme.radius
                                color: "transparent"
                                border.color: Theme.border
                                Label { anchors.centerIn: parent; text: "MouseArea"; color: Theme.dim }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        focusTaker.forceActiveFocus()
                                        focusTaker.seen = spinMapped.value
                                    }
                                }
                            }
                        }
                    }

                    Section {
                        title: "Slider"
                        ColumnLayout {
                            anchors.fill: parent
                            Slider { objectName: "ratchet_Slider"; Layout.fillWidth: true; value: 0.6 }
                            Slider { objectName: "probe_disabledSlider"; Layout.fillWidth: true; value: 0.3; enabled: false }
                        }
                    }

                    Section {
                        title: "ProgressBar, BusyIndicator"
                        RowLayout {
                            anchors.fill: parent
                            ColumnLayout {
                                Layout.fillWidth: true
                                ProgressBar { objectName: "ratchet_ProgressBar"; Layout.fillWidth: true; value: 0.4 }
                                ProgressBar { Layout.fillWidth: true; indeterminate: true }
                                ProgressBar { Layout.fillWidth: true; value: 0.7; enabled: false }
                            }
                            // Not running: keeps screenshots deterministic;
                            // the shape is what is being shown.
                            BusyIndicator { objectName: "ratchet_BusyIndicator"; running: false; visible: true }
                        }
                    }

                    Section {
                        title: "TabBar, TabButton"
                        TabBar {
                            objectName: "ratchet_TabBar"
                            anchors.fill: parent
                            TabButton { objectName: "ratchet_TabButton"; text: "Dive Computer"; width: implicitWidth }
                            TabButton { text: "Profile"; width: implicitWidth }
                            TabButton { text: "Disabled"; enabled: false; width: implicitWidth }
                        }
                    }

                    Section {
                        title: "Frame, Label, ItemDelegate"
                        Frame {
                            objectName: "ratchet_Frame"
                            anchors.fill: parent
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 0
                                Label { objectName: "ratchet_Label"; text: "Label" }
                                Label { objectName: "probe_disabledLabel"; text: "Disabled label"; enabled: false }
                                // A site colour beats the style default.
                                Label { objectName: "probe_labelColored"; text: "Label, site colour"; color: Theme.bad }
                                // An icon OUTSIDE any layout, centred the way a control
                                // indicator centres its glyph: it must be size x size.
                                Item {
                                    objectName: "probe_iconBox"
                                    implicitWidth: 40
                                    implicitHeight: 24
                                    UIcon { objectName: "probe_iconPlain"; name: "chevron-down"; anchors.centerIn: parent }
                                }
                                ItemDelegate { objectName: "ratchet_ItemDelegate"; text: "ItemDelegate"; Layout.fillWidth: true }
                                ItemDelegate { text: "Highlighted"; highlighted: true; Layout.fillWidth: true }
                                ItemDelegate { objectName: "probe_disabledItemDelegate"; text: "Disabled"; enabled: false; Layout.fillWidth: true }
                            }
                        }
                    }
                }

                // Column 3
                ColumnLayout {
                    Layout.preferredWidth: 1
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    Layout.margins: 8
                    spacing: 10

                    Section {
                        title: "ScrollView, ScrollBar"
                        RowLayout {
                            anchors.fill: parent
                            ScrollView {
                                objectName: "ratchet_ScrollView"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 80
                                clip: true
                                Label {
                                    text: "A ScrollView with more\ncontent than fits,\nso it can scroll.\nLine four\nLine five\nLine six\nLine seven"
                                }
                            }
                            ScrollBar {
                                objectName: "ratchet_ScrollBar"
                                Layout.preferredHeight: 80
                                orientation: Qt.Vertical
                                size: 0.3
                                position: 0.2
                                active: true
                                policy: ScrollBar.AlwaysOn
                            }
                        }
                    }

                    Section {
                        title: "Popup, Menu, Dialog, ToolTip"
                        Flow {
                            anchors.fill: parent
                            spacing: 6
                            Button { text: "Popup"; onClicked: plainPopup.open() }
                            Button { text: "Menu"; onClicked: menu.popup() }
                            Button { text: "Dialog"; onClicked: dlg.open() }
                            Button {
                                text: "ToolTip"
                                onClicked: explicitTip.visible ? explicitTip.close() : explicitTip.open()
                            }
                        }
                    }

                    Section {
                        title: "palette.* roles on plain items"
                        // The eight roles the app's QML reads, read the way
                        // the app reads them: unqualified `palette.<role>`
                        // on a plain item (its inherited palette).
                        GridLayout {
                            anchors.fill: parent
                            columns: 4
                            Rectangle { objectName: "role_placeholderText"; implicitWidth: 28; implicitHeight: 16; color: palette.placeholderText; border.color: Theme.border }
                            Label { text: "placeholderText" }
                            Rectangle { objectName: "role_mid"; implicitWidth: 28; implicitHeight: 16; color: palette.mid; border.color: Theme.border }
                            Label { text: "mid" }
                            Rectangle { objectName: "role_windowText"; implicitWidth: 28; implicitHeight: 16; color: palette.windowText; border.color: Theme.border }
                            Label { text: "windowText" }
                            Rectangle { objectName: "role_window"; implicitWidth: 28; implicitHeight: 16; color: palette.window; border.color: Theme.border }
                            Label { text: "window" }
                            Rectangle { objectName: "role_text"; implicitWidth: 28; implicitHeight: 16; color: palette.text; border.color: Theme.border }
                            Label { text: "text" }
                            Rectangle { objectName: "role_midlight"; implicitWidth: 28; implicitHeight: 16; color: palette.midlight; border.color: Theme.border }
                            Label { text: "midlight" }
                            Rectangle { objectName: "role_base"; implicitWidth: 28; implicitHeight: 16; color: palette.base; border.color: Theme.border }
                            Label { text: "base" }
                            Rectangle { objectName: "role_dark"; implicitWidth: 28; implicitHeight: 16; color: palette.dark; border.color: Theme.border }
                            Label { text: "dark" }
                            Rectangle { objectName: "probe_paletteHighlight"; implicitWidth: 28; implicitHeight: 16; color: palette.highlight; border.color: Theme.border }
                            Label { text: "highlight (accent)" }
                            Rectangle { objectName: "probe_highlightedText"; implicitWidth: 28; implicitHeight: 16; color: palette.highlightedText; border.color: Theme.border }
                            Label { text: "highlightedText" }
                        }
                    }

                    Section {
                        title: "Font roles"
                        ColumnLayout {
                            anchors.fill: parent
                            Text {
                                objectName: "probe_headFont"
                                text: "Overlay Editor"
                                color: Theme.text
                                font.family: Theme.headFamily
                                font.pixelSize: Theme.headPx
                                font.weight: Theme.headWeightOn
                                font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
                                font.letterSpacing: Theme.headSpacing
                            }
                            Text {
                                objectName: "probe_numFont"
                                text: "01:23:45  42.5 m  3.14"
                                color: Theme.text
                                font.family: Theme.numFamily
                                font.pixelSize: Theme.uiPx
                            }
                            Label { objectName: "probe_bodyFont"; text: "Body text, window font" }
                        }
                    }

                    Section {
                        title: "One row: equal height and text baseline"
                        RowLayout {
                            anchors.fill: parent
                            Button { objectName: "probe_rowButton"; text: "Apply" }
                            TextField { objectName: "probe_rowField"; Layout.preferredWidth: 72; text: "#3498" }
                            ComboBox { objectName: "probe_rowCombo"; model: ["Offset", "Outline"] }
                            SpinBox { objectName: "probe_rowSpin"; from: 1; to: 96; value: 24 }
                        }
                    }

                    // The wheel never changes a ComboBox, SpinBox or Slider
                    // (style default): over one of them it scrolls the view
                    // they sit in, like the app's editor panels. A site that
                    // asks for it (wheelEnabled: true) still gets it.
                    Section {
                        title: "Mouse wheel: scrolls the view (left); site opt-in (right)"
                        RowLayout {
                            anchors.fill: parent
                            spacing: 12
                            ScrollView {
                                objectName: "probe_wheelScroll"
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                // The three controls are in view at the top;
                                // the lines below them are what scrolls in.
                                Layout.preferredHeight: 3 * Theme.ctlHeight + 24
                                clip: true
                                contentWidth: availableWidth
                                ColumnLayout {
                                    width: parent.width
                                    spacing: 6
                                    ComboBox {
                                        objectName: "probe_wheelCombo"
                                        Layout.fillWidth: true
                                        property int activations: 0
                                        onActivated: activations += 1
                                        model: ["Wheel: no change", "Second", "Third"]
                                    }
                                    SpinBox { objectName: "probe_wheelSpin"; from: 0; to: 100; value: 10 }
                                    Slider { objectName: "probe_wheelSlider"; Layout.fillWidth: true; value: 0.5 }
                                    Label { text: "More content than fits,\nso the view can scroll.\nLine three\nLine four\nLine five\nLine six" }
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 6
                                // The full opt-in recipe for a combo (see the
                                // style's ComboBox.qml): the wheel AND wheel
                                // focus, so a notch first commits a value
                                // half-typed in a SpinBox, then runs onActivated.
                                ComboBox {
                                    objectName: "probe_wheelComboSite"
                                    Layout.fillWidth: true
                                    wheelEnabled: true
                                    focusPolicy: Qt.WheelFocus
                                    property int seenOnActivate: -1
                                    onActivated: seenOnActivate = spinMapped.value
                                    model: ["Wheel: cycles", "Second", "Third"]
                                }
                                SpinBox { objectName: "probe_wheelSpinSite"; wheelEnabled: true; from: 0; to: 100; value: 10 }
                                Slider { objectName: "probe_wheelSliderSite"; Layout.fillWidth: true; wheelEnabled: true; value: 0.5 }
                            }
                        }
                    }
                }
            }
        }

        // ── icons, colour tokens, popup stage ────────────────────────────
        ColumnLayout {
            SplitView.preferredWidth: 470
            spacing: 10

            Section {
                title: "Icons (UIcon: 16 px Theme.text, 24 px Theme.accent)"
                Layout.margins: 8
                Layout.bottomMargin: 0
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 4
                    Repeater {
                        model: Object.keys(Icons.paths)
                        delegate: RowLayout {
                            id: iconRow
                            required property string modelData
                            spacing: 6
                            UIcon {
                                objectName: "icon_" + iconRow.modelData
                                name: iconRow.modelData
                            }
                            UIcon { name: iconRow.modelData; size: 24; color: Theme.accent }
                            Label { text: iconRow.modelData; color: Theme.dim }
                        }
                    }
                }
            }

            Section {
                title: "Colour tokens"
                Layout.margins: 8
                Layout.topMargin: 0
                Layout.bottomMargin: 0
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 3
                    Repeater {
                        model: ["bg", "panel", "sunken", "canvas", "ctl", "ctlBorder", "border",
                                "text", "dim", "off", "accent", "textOnAccent", "tabOn",
                                "ctlHover", "ctlPressed", "accentHover", "accentPressed", "tint",
                                "video", "warn", "warnText", "ok", "okText", "bad", "badText", "brand"]
                        delegate: RowLayout {
                            id: tokenRow
                            required property string modelData
                            readonly property color tokenColor: Theme[modelData]
                            spacing: 6
                            Rectangle {
                                objectName: "token_" + tokenRow.modelData
                                implicitWidth: 28
                                implicitHeight: 16
                                color: tokenRow.tokenColor
                                border.color: Theme.border
                            }
                            Label {
                                text: tokenRow.modelData + "  " + tokenRow.tokenColor
                                font.family: Theme.numFamily
                            }
                        }
                    }
                }
            }

            // Where openPopups() places the popups, clear of every control.
            Item {
                id: popupStage
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 8
            }
        }
    }

    // ── popups (parented to the stage) ───────────────────────────────────
    Menu {
        id: menu
        objectName: "ratchet_Menu"
        MenuItem { objectName: "ratchet_MenuItem"; text: "Load Template…" }
        MenuItem { text: "Checkable"; checkable: true; checked: true }
        MenuSeparator { objectName: "ratchet_MenuSeparator" }
        MenuItem { text: "Disabled"; enabled: false }
    }

    Popup {
        id: plainPopup
        objectName: "ratchet_Popup"
        parent: popupStage
        x: 230
        y: 12
        width: 210
        height: 64
        closePolicy: Popup.CloseOnEscape
        Label { anchors.centerIn: parent; text: "A plain Popup" }
    }

    ToolTip {
        id: explicitTip
        objectName: "ratchet_ToolTip"
        parent: popupStage
        x: 230
        y: 96
        text: "An explicit ToolTip"
        timeout: -1
    }

    Dialog {
        id: dlg
        objectName: "ratchet_Dialog"
        parent: popupStage
        x: 12
        y: popupStage.height - height - 4
        title: "A Dialog"
        modal: false
        closePolicy: Popup.NoAutoClose
        Label { objectName: "probe_dialogLabel"; text: "Opened before the theme switch." }
        footer: DialogButtonBox {
            objectName: "ratchet_DialogButtonBox"
            standardButtons: DialogButtonBox.Ok | DialogButtonBox.Cancel
        }
    }
}
