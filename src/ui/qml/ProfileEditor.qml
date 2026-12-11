import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Unabara.Core 1.0
import Unabara.Generators 1.0
import UnabaraTheme

Item {
    id: root

    property var generator
    implicitHeight: mainColumn.implicitHeight
    implicitWidth: 400

    // Which color the colour dialog is currently editing.
    // Set when one of the three color buttons is clicked; consumed by the dialog's onAccepted.
    property string colorTarget: ""

    // Same rhythm and row vocabulary as OverlayEditor's inspector: the
    // sections stack with no gap inside the SidePanel (each draws its own
    // 1 px rule and its 10 / 14 / 12 px body padding); every grid has the
    // fixed 112 px RowLabel column, 10 px to the control, 8 px between rows,
    // rows at least one control high. A grid with a third column keeps it a
    // fixed 44 px (readout, unit or spacer) so the controls' right edges
    // line up inside the section.
    ColumnLayout {
        id: mainColumn
        anchors.fill: parent
        spacing: 0

        // All sections but the last start collapsed so new users see at a
        // glance that the inspector holds more than fits the first screen.
        CollapsibleSection {
            title: qsTr("Background")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_background"

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 10
                rowSpacing: 8

                RowLabel { text: qsTr("Color") }
                Button {
                    id: bgColorButton
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: Theme.ctlHeight
                    Swatch {
                        fill: root.generator ? root.generator.backgroundColor : "black"
                        keyboardFocus: bgColorButton.visualFocus
                        hovered: bgColorButton.hovered
                        down: bgColorButton.down
                    }

                    onClicked: {
                        root.colorTarget = "background"
                        colorDialog.selectedColor = root.generator ? root.generator.backgroundColor : "black"
                        colorDialog.open()
                    }
                }
                Item { Layout.preferredWidth: 44 }

                RowLabel { text: qsTr("Opacity") }
                Slider {
                    id: bgOpacitySlider
                    Layout.fillWidth: true
                    from: 0.0
                    to: 1.0
                    value: root.generator ? root.generator.backgroundOpacity : 0.0
                    onMoved: {
                        if (root.generator) root.generator.backgroundOpacity = value
                    }
                }
                // The value in the number face, right-aligned in the fixed
                // 44 px third column (mock .val), as the overlay editor's.
                Label {
                    objectName: "bgOpacityReadout"
                    text: bgOpacitySlider.value.toFixed(2)
                    Layout.preferredWidth: 44
                    Layout.minimumWidth: 44
                    Layout.maximumWidth: 44
                    horizontalAlignment: Text.AlignRight
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.numPx
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Depth Curve")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_depth_curve"

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 10
                rowSpacing: 8

                RowLabel { text: qsTr("Color") }
                Button {
                    id: curveColorButton
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: Theme.ctlHeight
                    Swatch {
                        fill: root.generator ? root.generator.curveColor : "purple"
                        keyboardFocus: curveColorButton.visualFocus
                        hovered: curveColorButton.hovered
                        down: curveColorButton.down
                    }

                    onClicked: {
                        root.colorTarget = "curve"
                        colorDialog.selectedColor = root.generator ? root.generator.curveColor : "purple"
                        colorDialog.open()
                    }
                }

                RowLabel { text: qsTr("Thickness (px)") }
                SpinBox {
                    id: curveWidthSpin
                    objectName: "curveWidthSpin"
                    Layout.fillWidth: true
                    from: 1
                    to: 32
                    value: root.generator ? root.generator.curveWidth : 2
                    onValueModified: {
                        if (root.generator) root.generator.curveWidth = value
                    }
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Deco Zone")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_deco_zone"

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 10
                rowSpacing: 8

                RowLabel { text: qsTr("Color") }
                Button {
                    id: decoColorButton
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: Theme.ctlHeight
                    Swatch {
                        fill: root.generator ? root.generator.decoZoneColor : "red"
                        keyboardFocus: decoColorButton.visualFocus
                        hovered: decoColorButton.hovered
                        down: decoColorButton.down
                    }

                    onClicked: {
                        root.colorTarget = "deco"
                        colorDialog.selectedColor = root.generator ? root.generator.decoZoneColor : "red"
                        colorDialog.open()
                    }
                }
                Item { Layout.preferredWidth: 44 }

                RowLabel { text: qsTr("Opacity") }
                Slider {
                    id: decoOpacitySlider
                    Layout.fillWidth: true
                    from: 0.0
                    to: 1.0
                    value: root.generator ? root.generator.decoZoneOpacity : 0.35
                    onMoved: {
                        if (root.generator) root.generator.decoZoneOpacity = value
                    }
                }
                // The value in the number face, right-aligned in the fixed
                // 44 px third column (mock .val), as the overlay editor's.
                Label {
                    objectName: "decoOpacityReadout"
                    text: decoOpacitySlider.value.toFixed(2)
                    Layout.preferredWidth: 44
                    Layout.minimumWidth: 44
                    Layout.maximumWidth: 44
                    horizontalAlignment: Text.AlignRight
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.numPx
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Indicator")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_indicator"

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 10
                rowSpacing: 8

                RowLabel { text: qsTr("Color") }
                Button {
                    id: indicatorColorButton
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: Theme.ctlHeight
                    Swatch {
                        fill: root.generator ? root.generator.indicatorColor : "lime"
                        keyboardFocus: indicatorColorButton.visualFocus
                        hovered: indicatorColorButton.hovered
                        down: indicatorColorButton.down
                    }

                    onClicked: {
                        root.colorTarget = "indicator"
                        colorDialog.selectedColor = root.generator ? root.generator.indicatorColor : "lime"
                        colorDialog.open()
                    }
                }

                RowLabel { text: qsTr("Mode") }
                ComboBox {
                    id: modeCombo
                    Layout.fillWidth: true
                    model: [qsTr("Static"), qsTr("Pulsing")]
                    currentIndex: root.generator ? root.generator.indicatorMode : 0
                    onActivated: {
                        if (root.generator) root.generator.indicatorMode = currentIndex
                    }
                }

                RowLabel { text: qsTr("Radius (px)") }
                SpinBox {
                    id: radiusSpin
                    objectName: "radiusSpin"
                    Layout.fillWidth: true
                    from: 1
                    to: 64
                    value: root.generator ? root.generator.indicatorRadius : 8
                    onValueModified: {
                        if (root.generator) root.generator.indicatorRadius = value
                    }
                }

                RowLabel {
                    text: qsTr("Pulse period (ms)")
                    visible: modeCombo.currentIndex === 1
                }
                SpinBox {
                    id: pulseSpin
                    objectName: "pulseSpin"
                    Layout.fillWidth: true
                    from: 200
                    to: 10000
                    stepSize: 100
                    value: root.generator ? root.generator.pulsePeriodMs : 2000
                    visible: modeCombo.currentIndex === 1
                    onValueModified: {
                        if (root.generator) root.generator.pulsePeriodMs = value
                    }
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Output Resolution")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_output_resolution"

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 10
                rowSpacing: 8

                RowLabel { text: qsTr("Width (px)") }
                SpinBox {
                    id: widthSpin
                    objectName: "widthSpin"
                    Layout.fillWidth: true
                    from: 64
                    to: 7680
                    stepSize: 16
                    value: root.generator ? root.generator.outputWidth : 1920
                    onValueModified: {
                        if (root.generator) root.generator.outputWidth = value
                    }
                }

                RowLabel { text: qsTr("Height (px)") }
                SpinBox {
                    id: heightSpin
                    objectName: "heightSpin"
                    Layout.fillWidth: true
                    from: 64
                    to: 4320
                    stepSize: 16
                    value: root.generator ? root.generator.outputHeight : 400
                    onValueModified: {
                        if (root.generator) root.generator.outputHeight = value
                    }
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Grid")
            Layout.fillWidth: true
            expanded: false
            settingsKey: "profile_grid"

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 10
                rowSpacing: 8

                CheckBox {
                    id: gridEnabledCheck
                    objectName: "gridEnabledCheck"
                    text: qsTr("Enable grid")
                    Layout.columnSpan: 3
                    Layout.minimumHeight: Theme.ctlHeight
                    checked: root.generator ? root.generator.gridEnabled : false
                    onToggled: {
                        if (root.generator) root.generator.gridEnabled = checked
                    }
                }

                RowLabel {
                    text: qsTr("Depth interval")
                    enabled: gridEnabledCheck.checked
                }
                SpinBox {
                    id: gridDepthIntervalSpin
                    objectName: "gridDepthIntervalSpin"
                    Layout.fillWidth: true
                    from: 1
                    to: 200
                    enabled: gridEnabledCheck.checked
                    value: root.generator ? root.generator.gridDepthInterval : 10
                    onValueModified: {
                        if (root.generator) root.generator.gridDepthInterval = value
                    }
                }
                // The unit after the field (mock .unit): dim, number face.
                Label {
                    objectName: "gridDepthUnit"
                    text: (config && config.unitSystem === Units.Metric) ? qsTr("m") : qsTr("ft")
                    Layout.preferredWidth: 44
                    Layout.minimumWidth: 44
                    Layout.maximumWidth: 44
                    enabled: gridEnabledCheck.checked
                    color: enabled ? Theme.dim : Theme.off
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.numPx
                }

                RowLabel {
                    text: qsTr("Time interval")
                    enabled: gridEnabledCheck.checked
                }
                SpinBox {
                    id: gridTimeIntervalSpin
                    objectName: "gridTimeIntervalSpin"
                    Layout.fillWidth: true
                    from: 30
                    to: 7200
                    stepSize: 60
                    enabled: gridEnabledCheck.checked
                    value: root.generator ? root.generator.gridTimeInterval : 600
                    onValueModified: {
                        if (root.generator) root.generator.gridTimeInterval = value
                    }
                }
                // The unit after the field (mock .unit): dim, number face.
                Label {
                    objectName: "gridTimeUnit"
                    text: qsTr("sec")
                    Layout.preferredWidth: 44
                    Layout.minimumWidth: 44
                    Layout.maximumWidth: 44
                    enabled: gridEnabledCheck.checked
                    color: enabled ? Theme.dim : Theme.off
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.numPx
                }

                RowLabel {
                    text: qsTr("Color")
                    enabled: gridEnabledCheck.checked
                }
                Button {
                    id: gridColorButton
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: Theme.ctlHeight
                    enabled: gridEnabledCheck.checked
                    Swatch {
                        fill: root.generator ? root.generator.gridColor : "#b4b4b4"
                        keyboardFocus: gridColorButton.visualFocus
                        hovered: gridColorButton.hovered
                        down: gridColorButton.down
                        // Disabled with the grid: the colour itself dims too (as
                        // the overlay editor's shadow colour).
                        fillOpacity: gridColorButton.enabled ? 1.0 : 0.3
                    }

                    onClicked: {
                        root.colorTarget = "grid"
                        colorDialog.selectedColor = root.generator ? root.generator.gridColor : "#b4b4b4"
                        colorDialog.open()
                    }
                }
                Item { Layout.preferredWidth: 44 }

                RowLabel {
                    text: qsTr("Opacity")
                    enabled: gridEnabledCheck.checked
                }
                Slider {
                    id: gridOpacitySlider
                    Layout.fillWidth: true
                    from: 0.0
                    to: 1.0
                    enabled: gridEnabledCheck.checked
                    value: root.generator ? root.generator.gridOpacity : 0.5
                    onMoved: {
                        if (root.generator) root.generator.gridOpacity = value
                    }
                }
                // The value in the number face, right-aligned in the fixed
                // 44 px third column (mock .val), as the overlay editor's.
                Label {
                    objectName: "gridOpacityReadout"
                    text: gridOpacitySlider.value.toFixed(2)
                    Layout.preferredWidth: 44
                    Layout.minimumWidth: 44
                    Layout.maximumWidth: 44
                    horizontalAlignment: Text.AlignRight
                    font.family: Theme.numFamily
                    font.pixelSize: Theme.numPx
                    enabled: gridEnabledCheck.checked
                }

                RowLabel {
                    text: qsTr("Line width (px)")
                    enabled: gridEnabledCheck.checked
                }
                SpinBox {
                    id: gridLineWidthSpin
                    objectName: "gridLineWidthSpin"
                    Layout.fillWidth: true
                    from: 1
                    to: 8
                    enabled: gridEnabledCheck.checked
                    value: root.generator ? root.generator.gridLineWidth : 1
                    onValueModified: {
                        if (root.generator) root.generator.gridLineWidth = value
                    }
                }
                Item { Layout.preferredWidth: 44 }

                CheckBox {
                    id: gridShowLabelsCheck
                    objectName: "gridShowLabelsCheck"
                    text: qsTr("Show axis labels")
                    Layout.columnSpan: 3
                    Layout.minimumHeight: Theme.ctlHeight
                    enabled: gridEnabledCheck.checked
                    checked: root.generator ? root.generator.gridShowLabels : true
                    onToggled: {
                        if (root.generator) root.generator.gridShowLabels = checked
                    }
                }
            }
        }

        CollapsibleSection {
            title: qsTr("Template Colors")
            Layout.fillWidth: true
            settingsKey: "profile_template_colors"

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 10
                rowSpacing: 8

                // Plain-sight caption, not a tooltip: the beta panel showed the
                // feature is invisible, and a tooltip can't fire on a disabled
                // button anyway.
                Label {
                    objectName: "profileSchemeHint"
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.dim
                    font.pixelSize: 12
                    text: root.generator && overlayGenerator && overlayGenerator.hasColorScheme
                          ? qsTr("Recolors the profile with the overlay template's scheme: curve and deco zone from its primary color, indicator and grid from its secondary color.")
                          : qsTr("The current overlay template carries no color scheme. Set one in the overlay editor's Template Management section.")
                }

                Button {
                    text: qsTr("Apply Template Colors")
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    enabled: root.generator && overlayGenerator && overlayGenerator.hasColorScheme
                    onClicked: root.generator.applyColorScheme(overlayGenerator.primaryColor,
                                                               overlayGenerator.secondaryColor)
                }

                // The on-template-load policy is configured on the Settings tab.
            }
        }

        Item { Layout.fillHeight: true }
    }

    ColorPickerDialog {
        id: colorDialog
        objectName: "profileColorDialog"
        overlay: overlayGenerator
        title: qsTr("Select Color")
        onAccepted: {
            if (!root.generator) return
            switch (root.colorTarget) {
            case "background": root.generator.backgroundColor = selectedColor; break
            case "curve":      root.generator.curveColor = selectedColor; break
            case "indicator":  root.generator.indicatorColor = selectedColor; break
            case "deco":       root.generator.decoZoneColor = selectedColor; break
            case "grid":       root.generator.gridColor = selectedColor; break
            }
        }
    }
}
