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
    // Runs the animated probes (indeterminate ProgressBar, BusyIndicator).
    // Off by default so the --shots sheets are byte-identical from run to
    // run; ui_style_test switches it on, and back off, around its checks.
    property bool animate: false
    // The value the gallery's SegmentedSwitch shows (0 = Edit, 1 = Render).
    property int segmentedMode: 0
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
    // Never the modal / window-centred probe dialogs (they would dim and
    // cover the sheets): ui_style_test opens those one at a time.
    function openPopups() {
        openMenu()
        plainPopup.open()
        dlg.open()
        explicitTip.open()
        comboNormal.popup.open()
    }
    // The gallery menu, always at a fixed place (a bare popup() opens at
    // the mouse, which means nothing offscreen).
    function openMenu() {
        menu.popup(popupStage, 12, 12)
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
        // No side margins: the style's ToolBar has its own 12 px padding.
        RowLayout {
            anchors.fill: parent
            spacing: 8

            // The app's toolbar wordmark (UnabaraTheme/Wordmark.qml).
            Wordmark { objectName: "probe_wordmark" }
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
            ToolButton {
                text: "Animate"
                checkable: true
                checked: win.animate
                onToggled: win.animate = checked
            }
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
                id: pageRow
                width: parent.width
                spacing: 10
                // Three equal columns (8 px margins each side), columns 2
                // and 3 nested with a full-width row under them.
                readonly property real columnWidth: (width - 2 * spacing - 3 * 16) / 3

                // Column 1
                ColumnLayout {
                    Layout.preferredWidth: pageRow.columnWidth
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
                            Button { objectName: "probe_highlightedButton"; text: "Highlighted"; highlighted: true }
                            Button { objectName: "probe_checkedButton"; text: "Checked"; checkable: true; checked: true }
                            Button { text: "Flat"; flat: true }
                            Button {
                                text: "Focused"
                                Component.onCompleted: forceActiveFocus(Qt.TabFocusReason)
                            }
                            Button {
                                objectName: "probe_tipButton"
                                text: "With tooltip"
                                ToolTip.text: "Attached ToolTip (the form the app uses)"
                                ToolTip.visible: hovered
                                ToolTip.delay: 300
                                // The ONE shared instance behind every attached
                                // ToolTip.* use: ui_style_test checks it is ours.
                                readonly property ToolTip sharedTip: ToolTip.toolTip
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
                            CheckBox { objectName: "probe_checkedCheckBox"; text: "Checked"; checked: true }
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

                // Columns 2 and 3, and under them one row as wide as both
                // (the main-window tab bar probe needs ~700 px).
                ColumnLayout {
                    Layout.preferredWidth: 2 * pageRow.columnWidth + 2 * 16 + pageRow.spacing
                    Layout.alignment: Qt.AlignTop
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        // Column 2
                        ColumnLayout {
                            Layout.preferredWidth: pageRow.columnWidth
                            Layout.alignment: Qt.AlignTop
                            Layout.margins: 8
                            spacing: 10

                            Section {
                                title: "ToolBar, ToolButton, ToolSeparator"
                                ToolBar {
                                    objectName: "probe_innerToolBar"
                                    anchors.fill: parent
                                    RowLayout {
                                        anchors.fill: parent
                                        ToolButton { objectName: "ratchet_ToolButton"; text: "Tool" }
                                        ToolButton { text: "Import"; icon.name: "document-open" }
                                        ToolButton { text: "On"; checkable: true; checked: true }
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
                                        // Indeterminate only while win.animate (see there).
                                        ProgressBar {
                                            objectName: "probe_progressIndeterminate"
                                            Layout.fillWidth: true
                                            indeterminate: win.animate
                                        }
                                        ProgressBar { objectName: "probe_disabledProgressBar"; Layout.fillWidth: true; value: 0.7; enabled: false }
                                        // The video-export dialog's shape: a bar filling a
                                        // 24 px container (it stays 6 px, centred).
                                        Item {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 24
                                            ProgressBar { objectName: "probe_progressTall"; anchors.fill: parent; value: 0.5 }
                                        }
                                    }
                                    // Not running: draws nothing (Qt's semantics).
                                    BusyIndicator { objectName: "ratchet_BusyIndicator"; running: false; visible: true }
                                    BusyIndicator { objectName: "probe_busyRunning"; running: win.animate }
                                    // The clip card's shape (ClipStrip.qml): forced to 16 x 16.
                                    BusyIndicator {
                                        objectName: "probe_busySite"
                                        running: win.animate
                                        Layout.preferredWidth: 16
                                        Layout.preferredHeight: 16
                                    }
                                }
                            }

                            Section {
                                title: "TabBar, TabButton"
                                TabBar {
                                    objectName: "ratchet_TabBar"
                                    anchors.fill: parent
                                    TabButton { objectName: "ratchet_TabButton"; text: "Dive Computer"; width: implicitWidth }
                                    TabButton { objectName: "probe_tabOff"; text: "Profile"; width: implicitWidth }
                                    TabButton { objectName: "probe_disabledTabButton"; text: "Disabled"; enabled: false; width: implicitWidth }
                                }
                            }

                            // UnabaraTheme's SegmentedSwitch (the Edit / Render
                            // control above the overlay canvas: a controlled
                            // component, the page owns the value) and the two
                            // heading sizes of chunk 5's sidebar frame.
                            Section {
                                title: "SegmentedSwitch, sidebar / section titles"
                                RowLayout {
                                    anchors.fill: parent
                                    spacing: 16
                                    SegmentedSwitch {
                                        objectName: "probe_segmentedSwitch"
                                        model: [ { text: "Edit", toolTip: "Interactive editor" },
                                                 { text: "Render", toolTip: "Exact render" } ]
                                        currentIndex: win.segmentedMode
                                        onActivated: (index) => win.segmentedMode = index
                                    }
                                    Text {
                                        objectName: "probe_titleFont"
                                        text: "Overlay Editor"
                                        color: Theme.text
                                        font.family: Theme.headFamily
                                        font.pixelSize: Theme.titlePx
                                        font.weight: Theme.headWeightOn
                                        font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
                                        font.letterSpacing: Theme.headSpacing
                                    }
                                    Text {
                                        objectName: "probe_sectionFont"
                                        text: "Text"
                                        color: Theme.sectionHead
                                        font.family: Theme.headFamily
                                        font.pixelSize: Theme.sectionPx
                                        font.weight: Theme.headWeightOn
                                        font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
                                        font.letterSpacing: Theme.headSpacing
                                    }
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
                            Layout.preferredWidth: pageRow.columnWidth
                            Layout.alignment: Qt.AlignTop
                            Layout.margins: 8
                            spacing: 10

                            Section {
                                title: "ScrollView, ScrollBar, SplitView"
                                GridLayout {
                                    anchors.fill: parent
                                    columns: 3
                                    ScrollView {
                                        objectName: "ratchet_ScrollView"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 80
                                        clip: true
                                        Label {
                                            text: "A ScrollView with more\ncontent than fits,\nso it can scroll.\nLine four\nLine five\nLine six\nLine seven"
                                        }
                                    }
                                    // The app's ScrollView shape (editor panels,
                                    // Settings, What's New): contentWidth bound to
                                    // availableWidth. With an EXPLICIT width, any
                                    // padding bound in the style loops on
                                    // implicitWidth (the run's warning check).
                                    Item {
                                        implicitWidth: 120
                                        implicitHeight: 80
                                        ScrollView {
                                            id: scrollExplicit
                                            objectName: "probe_scrollExplicit"
                                            width: 120
                                            height: 80
                                            clip: true
                                            contentWidth: availableWidth
                                            Label {
                                                width: scrollExplicit.availableWidth
                                                wrapMode: Text.Wrap
                                                text: "Explicit width, contentWidth bound to availableWidth, text wrapping to it, long enough to scroll."
                                            }
                                        }
                                    }
                                    ScrollBar {
                                        objectName: "ratchet_ScrollBar"
                                        Layout.preferredHeight: 80
                                        orientation: Qt.Vertical
                                        size: 0.3
                                        position: 0.2
                                        policy: ScrollBar.AlwaysOn
                                    }
                                    // Content that fits: no bar, nothing reserved
                                    // but the lane.
                                    ScrollView {
                                        objectName: "probe_scrollFits"
                                        Layout.fillWidth: true
                                        Layout.columnSpan: 3
                                        Layout.preferredHeight: 24
                                        Label { text: "Fits: no scroll bar" }
                                    }
                                    // A small split to drag (the page itself is
                                    // the ratchet SplitView).
                                    SplitView {
                                        objectName: "probe_split"
                                        Layout.fillWidth: true
                                        Layout.columnSpan: 3
                                        Layout.preferredHeight: 32
                                        Rectangle {
                                            objectName: "probe_splitFirst"
                                            SplitView.preferredWidth: 120
                                            SplitView.minimumWidth: 40
                                            color: Theme.sunken
                                        }
                                        Rectangle {
                                            SplitView.fillWidth: true
                                            SplitView.minimumWidth: 40
                                            color: Theme.ctl
                                        }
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
                                    // Attached, no delay, a sentence-long text (the app
                                    // has many): wraps at the style's width cap.
                                    Button {
                                        objectName: "probe_tipLong"
                                        text: "ToolTip"
                                        onClicked: explicitTip.visible ? explicitTip.close() : explicitTip.open()
                                        ToolTip.visible: hovered
                                        ToolTip.text: "A long attached tooltip, as many of the app's are: it explains what the control does, "
                                                      + "when it is disabled and why, and so it must wrap at the style's width cap "
                                                      + "instead of running across the whole window."
                                    }
                                }
                            }

                            Section {
                                objectName: "probe_disabledGroupBox"
                                title: "Disabled GroupBox"
                                enabled: false
                                Label { text: "Title and content dimmed" }
                            }

                            Section {
                                title: "Palette roles"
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
                                title: "One row, one baseline"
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
                                title: "Wheel: view scrolls / site opt-in"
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

                    // The app's main tab bar: four content-width tabs
                    // (main.qml sets width: implicitWidth on each) in a
                    // bar narrower than any real window. Reads the mapped
                    // SpinBox when the tab changes: a click on a tab must
                    // first commit a value half-typed there.
                    Section {
                        title: "Main tab bar"
                        Layout.margins: 8
                        Layout.topMargin: 0
                        TabBar {
                            objectName: "probe_mainTabs"
                            width: 700
                            property int seenOnSwitch: -1
                            onCurrentIndexChanged: seenOnSwitch = spinMapped.value
                            TabButton { text: "Dive Computer Overlay"; width: implicitWidth }
                            TabButton { text: "Dive Profile"; width: implicitWidth }
                            TabButton { text: "Video"; width: implicitWidth }
                            TabButton { text: "Settings"; width: implicitWidth }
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
                title: "Icons: 16 px text, 24 px accent"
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
                                "text", "dim", "off", "accent", "textOnAccent", "tabOn", "clockColor", "sectionHead",
                                "ctlHover", "ctlPressed", "accentHover", "accentPressed", "tint",
                                "scrim", "scrimModeless", "chartFill", "veil",
                                "video", "videoText", "warn", "warnText", "ok", "okText", "bad", "badText",
                                "brand"]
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
        // Reads the mapped SpinBox when triggered: opening the menu must
        // first commit a value half-typed there (the clip card's menu opens
        // from a MouseArea, which takes no focus by itself).
        MenuItem {
            objectName: "ratchet_MenuItem"
            text: "Load Template…"
            property int seenOnTrigger: -1
            onTriggered: seenOnTrigger = spinMapped.value
        }
        MenuItem { objectName: "probe_menuCheckable"; text: "Checkable"; checkable: true; checked: true }
        MenuSeparator { objectName: "ratchet_MenuSeparator" }
        MenuItem { objectName: "probe_menuDisabled"; text: "Disabled"; enabled: false }
        // An Action: the row is made by the style's Menu.delegate.
        Action { text: "From an Action" }
        Menu {
            title: "Submenu"
            MenuItem { text: "Inside" }
        }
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

    // ── dialog probes: never opened by openPopups() ──────────────────────
    // The app's shape (main.qml): no position, standard buttons on the
    // Dialog (the style's own footer), an explicit contentHeight over
    // content that fills it (the export dialog). onAccepted reads the
    // SpinBox: a click on OK must commit a value half-typed there first.
    Dialog {
        id: dialogDefault
        objectName: "probe_dialogDefault"
        title: "Export"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentHeight: 120
        property int seenOnAccept: -1
        onAccepted: seenOnAccept = dialogSpin.value
        function okButton() { return standardButton(Dialog.Ok) }
        function cancelButton() { return standardButton(Dialog.Cancel) }
        Item {
            anchors.fill: parent
            SpinBox { id: dialogSpin; objectName: "probe_dialogSpin"; from: 1; to: 240; value: 30 }
        }
    }
    // A site's own position wins over the style's centring (window-relative:
    // the style parents dialogs to the overlay).
    Dialog {
        objectName: "probe_dialogSiteXY"
        x: 40
        y: 60
        title: "Site position"
        Label { text: "x 40, y 60" }
    }
    // WhatsNewDialog's form; no title, no buttons: no header strip, no
    // empty button band.
    Dialog {
        objectName: "probe_dialogCenterIn"
        anchors.centerIn: parent
        Label { text: "Centred by the site, no title, no buttons" }
    }
}
