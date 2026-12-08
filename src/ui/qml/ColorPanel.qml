import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import UnabaraTheme

// Colour grading panel (v0.4 track C, PR C2). Fills the video inspector's
// Colour section and talks straight to the `colorGrade` context property
// (ColorGradeController) — same pattern as the inspector reading clipList.
//
// Every control that a click/drag writes imperatively gets a Binding
// element for the controller→UI direction (checkbox/slider pattern from
// VideoInspector's Enabled checkbox): slider drags write the controller,
// clip switches and resets re-assert the model value. Slider.onMoved fires
// only on user interaction, so there is no write-back loop to guard.
//
// Depth-anchor rows land here in C3; eyedropper / LUT import / presets in
// C4.
ColumnLayout {
    id: root
    spacing: 8

    // Row forms by panel width, decided by the inspector (VideoInspector:
    // wideRows / narrow): the LUT and anchor rows on one line from a
    // 400 px panel, on two under it; Save as… / Apply span the whole
    // width under a 320 px panel.
    property bool oneLineRows: true
    property bool narrow: false

    Label {
        objectName: "inspectorHint"
        visible: !colorGrade.hasClip
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.dim
        font.pixelSize: 12
        text: qsTr("No clip selected — import or select a video to grade it.")
    }

    ColumnLayout {
        visible: colorGrade.hasClip
        Layout.fillWidth: true
        spacing: 8

        CheckBox {
            id: enableCheck
            text: qsTr("Enable colour grade")
            onToggled: colorGrade.enabled = checked
        }
        Binding {
            target: enableCheck
            property: "checked"
            value: colorGrade.enabled
        }

        // Slider rows (mock .row + .val): RowLabel, slider, the value in
        // the number face in a fixed 48 px column ("+100%" fits in every
        // look).
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 10
            rowSpacing: 8
            enabled: colorGrade.enabled

            RowLabel { text: qsTr("Red recovery") }
            Slider {
                id: redSlider
                Layout.fillWidth: true
                from: 0
                to: 1
                onMoved: colorGrade.redRecovery = value
            }
            Label {
                objectName: "gradeReadout"
                text: Math.round(colorGrade.redRecovery * 100) + "%"
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 48
                Layout.minimumWidth: 48
                Layout.maximumWidth: 48
                font.family: Theme.numFamily
                font.pixelSize: Theme.numPx
            }

            RowLabel { text: qsTr("Water tint") }
            Slider {
                id: tintSlider
                Layout.fillWidth: true
                from: -1   // − = warm (blue water), + = magenta (green water)
                to: 1
                onMoved: colorGrade.waterTint = value
            }
            Label {
                objectName: "gradeReadout"
                text: (colorGrade.waterTint > 0 ? "+" : "")
                      + Math.round(colorGrade.waterTint * 100) + "%"
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 48
                Layout.minimumWidth: 48
                Layout.maximumWidth: 48
                font.family: Theme.numFamily
                font.pixelSize: Theme.numPx
            }

            RowLabel { text: qsTr("Clarity") }
            Slider {
                id: claritySlider
                Layout.fillWidth: true
                from: 0
                to: 1
                onMoved: colorGrade.clarity = value
            }
            Label {
                objectName: "gradeReadout"
                text: Math.round(colorGrade.clarity * 100) + "%"
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 48
                Layout.minimumWidth: 48
                Layout.maximumWidth: 48
                font.family: Theme.numFamily
                font.pixelSize: Theme.numPx
            }
        }
        Binding { target: redSlider; property: "value"; value: colorGrade.redRecovery }
        Binding { target: tintSlider; property: "value"; value: colorGrade.waterTint }
        Binding { target: claritySlider; property: "value"; value: colorGrade.clarity }

        // Two buttons sharing the row (mock .btn.grow).
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            enabled: colorGrade.enabled

            Button {
                id: compareButton
                Layout.fillWidth: true
                horizontalPadding: 6
                text: qsTr("Hold to compare")
                // Hold-to-compare: original while pressed. The player
                // deactivates the whole effect on bypass (cheapest exact
                // original); releasing restores the graded preview.
                onPressedChanged: colorGrade.bypass = pressed
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Show the ungraded video while pressed")
            }

            Button {
                Layout.fillWidth: true
                horizontalPadding: 6
                text: qsTr("Reset")
                onClicked: colorGrade.reset()
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Reset the three sliders to zero")
            }
        }

        // The slider rows' columns, an empty value column: the split track
        // is as long as the three above.
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 10
            rowSpacing: 8
            enabled: colorGrade.enabled

            RowLabel { text: qsTr("Split preview") }
            // Graded LEFT of the split, original right; full right (1.0,
            // the default) = fully graded. Not persisted.
            Slider {
                id: splitSlider
                Layout.fillWidth: true
                from: 0
                to: 1
                onMoved: colorGrade.splitPos = value
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Graded left of the split, original right")
            }
            Item { Layout.preferredWidth: 48 }
        }
        Binding { target: splitSlider; property: "value"; value: colorGrade.splitPos }

        // ── Eyedropper (C4) ──────────────────────────────────────────
        // "Pick neutral" arms colorGrade.pickingActive; the crosshair
        // MouseArea over the video content area (VideoSyncPlayer) does
        // the actual capture and a successful pick disarms the mode, so
        // the toggle releases itself — the Binding re-asserts the
        // controller state. The sample shows the selected anchor's
        // stored sample (the Swatch look, not a button: it takes no
        // click); the close button clears it (removes the white balance).
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            enabled: colorGrade.enabled

            Button {
                id: pickNeutralButton
                horizontalPadding: 6
                text: qsTr("Pick neutral")
                checkable: true
                onClicked: colorGrade.pickingActive = checked
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Then click something gray or white in the video to white-balance the selected anchor")
            }

            Rectangle {
                objectName: "neutralSample"
                visible: colorGrade.hasNeutralSample
                implicitWidth: 44
                implicitHeight: Theme.ctlHeight
                radius: Theme.radius
                color: colorGrade.neutralSampleColor
                border.color: Theme.ctlBorder
                border.width: 1
            }

            // A real Button (not an icon with a tap handler): a press takes
            // the focus, so a half-typed field commits first.
            Button {
                icon.name: "close"
                Accessible.name: ToolTip.text   // no text: the tip names it
                visible: colorGrade.hasNeutralSample
                onClicked: colorGrade.clearNeutralSample()
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Clear the picked sample (removes the white balance)")
            }

            Item { Layout.fillWidth: true }
        }
        Binding {
            target: pickNeutralButton
            property: "checked"
            value: colorGrade.pickingActive
        }

        // ── LUT (C4) ─────────────────────────────────────────────────
        // One line from a 400 px panel; under it the buttons go to a
        // second line in the control column (one set of buttons, moved by
        // the grid, never a copy).
        GridLayout {
            Layout.fillWidth: true
            columns: root.oneLineRows ? 3 : 2
            columnSpacing: 10
            rowSpacing: 8
            enabled: colorGrade.enabled

            RowLabel {
                Layout.row: 0
                Layout.column: 0
                text: qsTr("LUT")
            }
            Label {
                objectName: "lutName"
                Layout.row: 0
                Layout.column: 1
                Layout.fillWidth: true
                elide: Text.ElideRight
                // Off with its row first: "none" fades like the rest of a
                // disabled row (the style's Label rule), as a name does.
                color: !enabled ? Theme.off : colorGrade.hasLut ? Theme.text : Theme.dim
                text: colorGrade.hasLut ? colorGrade.lutLabel : qsTr("none")
            }
            RowLayout {
                Layout.row: root.oneLineRows ? 0 : 1
                Layout.column: root.oneLineRows ? 2 : 1
                spacing: 8

                Button {
                    horizontalPadding: 6
                    text: qsTr("Import…")
                    onClicked: lutFileDialog.open()
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("Import a .cube 3D LUT, applied after the sliders")
                }
                Button {
                    icon.name: "close"
                    Accessible.name: ToolTip.text   // no text: the tip names it
                    enabled: colorGrade.hasLut
                    onClicked: colorGrade.clearLut()
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("Remove the LUT")
                }
            }
        }
        // Missing-file warning (restored clip whose .cube moved): the
        // parametric grade still applies, only the LUT is skipped.
        Label {
            objectName: "lutMissingHint"
            visible: colorGrade.lutMissing
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.warnText
            font.pixelSize: 12
            text: qsTr("LUT file missing: %1 — grading without it.").arg(colorGrade.lutLabel)
        }

        // ── Presets (C4) ─────────────────────────────────────────────
        // Apply writes the preset's three slider values into the SELECTED
        // anchor; the anchor's neutral sample, placement and the LUT are
        // untouched. Save as… stores the selected anchor's sliders in the
        // user preset folder (name collisions get a numeric suffix).
        // The combo has the control column to itself; the two buttons go
        // under it (the whole width under a 320 px panel), Apply the
        // primary one.
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 10
            rowSpacing: 8
            enabled: colorGrade.enabled

            RowLabel { text: qsTr("Preset") }
            ComboBox {
                id: presetCombo
                Layout.fillWidth: true
                model: colorGrade.presets
                textRole: "name"
            }
            Item {
                visible: !root.narrow
                Layout.preferredWidth: 112
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.columnSpan: root.narrow ? 2 : 1
                spacing: 8

                Button {
                    Layout.fillWidth: true
                    horizontalPadding: 6
                    text: qsTr("Save as…")
                    onClicked: {
                        presetNameField.text = ""
                        savePresetDialog.open()
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("Save the selected anchor's sliders as a preset")
                }
                Button {
                    Layout.fillWidth: true
                    horizontalPadding: 6
                    highlighted: true
                    text: qsTr("Apply")
                    enabled: presetCombo.currentIndex >= 0
                    onClicked: colorGrade.applyPreset(
                                   colorGrade.presets[presetCombo.currentIndex].path)
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("Write this preset's slider values into the selected anchor")
                }
            }
        }

        // ── Depth link (C3) ──────────────────────────────────────────
        // Flow: tick "Link to depth", pick the anchor to edit (radio),
        // press "Set" to bind it to the current frame's depth and video
        // time, THEN grade it with the sliders above (they edit the
        // SELECTED anchor). Set-first matters: an unplaced anchor sits
        // out of the ramp, so pre-Set slider moves on a second anchor
        // don't blend; once bound, its weight is ≈1 at that depth and
        // the sliders give live feedback. The preview always shows the
        // result interpolated at the current depth; all depth strings
        // come formatted from C++ (Units).
        ColumnLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 4
            enabled: colorGrade.enabled

            CheckBox {
                id: depthLinkCheck
                text: qsTr("Link to depth")
                enabled: colorGrade.enabled && mainWindow.hasActiveDive
                onToggled: colorGrade.depthLinked = checked
                ToolTip.visible: hovered
                ToolTip.delay: 300
                ToolTip.text: qsTr("Interpolate the grade between two depth anchors as the dive gets deeper")
            }

            Label {
                objectName: "inspectorHint"
                visible: !mainWindow.hasActiveDive
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.dim
                font.pixelSize: 12
                text: qsTr("Import a dive log to link the grade to depth.")
            }

            // One grid PER anchor: the two radios must keep different
            // parents (one parent would add Qt's auto-exclusivity to the
            // Bindings below). The radio sits in the label column; the
            // value (a sentence from C++: the UI face) fills; Set / Go /
            // close follow on the same line from a 400 px panel, under
            // the value otherwise (one set of buttons, moved by the grid).
            GridLayout {
                Layout.fillWidth: true
                columns: root.oneLineRows ? 3 : 2
                columnSpacing: 10
                rowSpacing: 4
                enabled: colorGrade.depthLinked && mainWindow.hasActiveDive

                RadioButton {
                    id: anchor0Radio
                    Layout.row: 0
                    Layout.column: 0
                    Layout.preferredWidth: 112
                    Layout.minimumWidth: 112
                    Layout.maximumWidth: 112
                    text: qsTr("Anchor 1")
                    onClicked: colorGrade.selectedAnchor = 0
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("The sliders above edit this anchor")
                }
                Label {
                    Layout.row: 0
                    Layout.column: 1
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    // Off with its row first, "not set" included.
                    color: !enabled ? Theme.off
                                    : colorGrade.anchor0DepthText === "" ? Theme.dim : Theme.text
                    text: colorGrade.anchor0DepthText === ""
                          ? qsTr("not set")
                          : colorGrade.anchor0DepthText
                            + (colorGrade.anchor0RoleText !== ""
                               ? " (" + colorGrade.anchor0RoleText + ")" : "")
                }
                RowLayout {
                    Layout.row: root.oneLineRows ? 0 : 1
                    Layout.column: root.oneLineRows ? 2 : 1
                    // Under the value the buttons may give up a few pixels
                    // (a 280 px panel's control column is 130 px).
                    Layout.fillWidth: !root.oneLineRows
                    // On one line the buttons stand 4 px apart, not 6: at
                    // a 400 px panel that leaves the value 112 px, enough
                    // for a two-digit depth with its role ("14.2 m
                    // (shallow)" is 108.7 px; at 6 it lost its last letters).
                    spacing: root.oneLineRows ? 4 : 6

                    Button {
                        text: qsTr("Set")
                        Layout.fillWidth: true
                        Layout.preferredWidth: 48
                        Layout.maximumWidth: 48
                        onClicked: colorGrade.setAnchorFromCurrentFrame(0)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Bind this anchor to the current frame's depth and video time — set first, then grade with the sliders")
                    }
                    Button {
                        text: qsTr("Go")
                        Layout.fillWidth: true
                        Layout.preferredWidth: 44
                        Layout.maximumWidth: 44
                        enabled: colorGrade.anchor0HasVideoTime
                        onClicked: colorGrade.goToAnchor(0)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Seek the video to where this anchor was set")
                    }
                    Button {
                        icon.name: "close"
                        Accessible.name: ToolTip.text   // no text: the tip names it
                        enabled: colorGrade.anchor0Set
                        onClicked: colorGrade.clearAnchor(0)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Remove this anchor")
                    }
                }
            }
            Binding {
                target: anchor0Radio
                property: "checked"
                value: colorGrade.selectedAnchor === 0
            }

            GridLayout {
                Layout.fillWidth: true
                columns: root.oneLineRows ? 3 : 2
                columnSpacing: 10
                rowSpacing: 4
                enabled: colorGrade.depthLinked && mainWindow.hasActiveDive

                RadioButton {
                    id: anchor1Radio
                    Layout.row: 0
                    Layout.column: 0
                    Layout.preferredWidth: 112
                    Layout.minimumWidth: 112
                    Layout.maximumWidth: 112
                    text: qsTr("Anchor 2")
                    onClicked: colorGrade.selectedAnchor = 1
                    ToolTip.visible: hovered
                    ToolTip.delay: 300
                    ToolTip.text: qsTr("The sliders above edit this anchor")
                }
                Label {
                    Layout.row: 0
                    Layout.column: 1
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    // Off with its row first, "not set" included.
                    color: !enabled ? Theme.off
                                    : colorGrade.anchor1DepthText === "" ? Theme.dim : Theme.text
                    text: colorGrade.anchor1DepthText === ""
                          ? qsTr("not set")
                          : colorGrade.anchor1DepthText
                            + (colorGrade.anchor1RoleText !== ""
                               ? " (" + colorGrade.anchor1RoleText + ")" : "")
                }
                RowLayout {
                    Layout.row: root.oneLineRows ? 0 : 1
                    Layout.column: root.oneLineRows ? 2 : 1
                    // Under the value the buttons may give up a few pixels
                    // (a 280 px panel's control column is 130 px).
                    Layout.fillWidth: !root.oneLineRows
                    spacing: root.oneLineRows ? 4 : 6   // as the first anchor's row

                    Button {
                        text: qsTr("Set")
                        Layout.fillWidth: true
                        Layout.preferredWidth: 48
                        Layout.maximumWidth: 48
                        onClicked: colorGrade.setAnchorFromCurrentFrame(1)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Bind this anchor to the current frame's depth and video time — set first, then grade with the sliders")
                    }
                    Button {
                        text: qsTr("Go")
                        Layout.fillWidth: true
                        Layout.preferredWidth: 44
                        Layout.maximumWidth: 44
                        enabled: colorGrade.anchor1HasVideoTime
                        onClicked: colorGrade.goToAnchor(1)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Seek the video to where this anchor was set")
                    }
                    Button {
                        icon.name: "close"
                        Accessible.name: ToolTip.text   // no text: the tip names it
                        enabled: colorGrade.anchor1Set
                        onClicked: colorGrade.clearAnchor(1)
                        ToolTip.visible: hovered
                        ToolTip.delay: 300
                        ToolTip.text: qsTr("Remove this anchor")
                    }
                }
            }
            Binding {
                target: anchor1Radio
                property: "checked"
                value: colorGrade.selectedAnchor === 1
            }

            // Live readout, assembled in C++: "Now: 14.2 m — 62% toward
            // deep". Empty (hidden) while the link is off or no playback
            // sample has arrived. A sentence: the UI face.
            Label {
                visible: colorGrade.currentDepthText !== ""
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: colorGrade.currentDepthText
            }
        }
        Binding {
            target: depthLinkCheck
            property: "checked"
            value: colorGrade.depthLinked
        }
    }

    FileDialog {
        id: lutFileDialog
        title: qsTr("Import LUT")
        nameFilters: [qsTr("3D LUT files (*.cube)")]
        // Parse errors surface through colorGrade.errorOccurred → the
        // main-window toast (main.qml owns the toast).
        onAccepted: colorGrade.importLut(selectedFile)
    }

    // Invisible host: the Dialog reparents to the window Overlay when it
    // opens, but as a direct child of the root ColumnLayout its anchors
    // would trip qmllint's layout-positioning check; an invisible Item is
    // skipped by the layout entirely (no phantom spacing row).
    Item {
        visible: false

        Dialog {
            id: savePresetDialog
            title: qsTr("Save preset")
            modal: true
            parent: Overlay.overlay
            anchors.centerIn: parent
            standardButtons: Dialog.Save | Dialog.Cancel
            onAccepted: colorGrade.savePreset(presetNameField.text)
            // The name is what the user types first: the field has the
            // keyboard focus at every opening (Return in it saves).
            onOpened: presetNameField.forceActiveFocus(Qt.TabFocusReason)

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                Label { text: qsTr("Preset name") }
                TextField {
                    id: presetNameField
                    Layout.fillWidth: true
                    Layout.minimumWidth: 220
                    onAccepted: savePresetDialog.accept()
                }
            }
        }
    }
}
