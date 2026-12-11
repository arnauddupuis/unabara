import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

/**
 * The app's colour dialog (approved mock of 2026-12-11): a saturation /
 * brightness area over a hue strip, a Before | After swatch, a hex field,
 * Red / Green / Blue boxes, the colours the template already uses and the
 * colours picked last.
 *
 * Used as Qt's ColorDialog was: the site writes `selectedColor`, calls
 * open(), and reads `selectedColor` in its onAccepted.
 *
 *     ColorPickerDialog {
 *         id: labelColorDialog
 *         title: qsTr("Select Label Color")
 *         overlay: root.generator          // fills the Template row
 *         onAccepted: root.generator.labelColor = selectedColor
 *     }
 *
 * No transparency: every colour of the app has its own opacity row, or
 * none. The colour applies on OK only.
 *
 * `selectedColor` is STORED, never derived: a colour that is written,
 * typed (hex, Red / Green / Blue) or clicked (a swatch, "Before") is kept
 * to the bit — it would not survive a trip through hue / saturation /
 * value and back. Only the area and the strip compute it. `hue`, `sat` and
 * `val` say where the marker and the hue handle are: a grey has no hue and
 * black no saturation, so they cannot be read back from the colour (the
 * handle would jump to red whenever the marker touches an edge).
 */
Dialog {
    id: picker

    property color selectedColor
    // The overlay generator: its colours are the Template row. None = an
    // empty row.
    property var overlay: null

    // The colour the dialog opened on (the "Before" half).
    property color startColor
    property real hue: 0     // 0..1
    property real sat: 0     // 0..1
    property real val: 0     // 0..1
    // True while the area / the strip write the colour they computed: the
    // marker is where the user put it, not where that colour would put it.
    property bool fromMarker: false

    // The marker's and the hue handle's two rings: a white one inside a
    // black one, readable on any colour they lie on.
    readonly property color ringInner: "#ffffff"
    readonly property color ringOuter: "#000000"

    readonly property var templateColors: {
        const o = picker.overlay
        if (!o)
            return []
        const list = [{ name: qsTr("Label color"), color: o.labelColor },
                      { name: qsTr("Data color"), color: o.valueColor },
                      { name: qsTr("Shadow color"), color: o.shadowColor }]
        if (o.hasPrimaryColor)
            list.push({ name: qsTr("Template primary color"), color: o.primaryColor })
        if (o.hasSecondaryColor)
            list.push({ name: qsTr("Template secondary color"), color: o.secondaryColor })
        return list
    }

    function placeMarker() {
        // hsvHue is -1 for a grey: the handle stays where it is.
        if (selectedColor.hsvHue >= 0)
            hue = selectedColor.hsvHue
        sat = selectedColor.hsvSaturation
        val = selectedColor.hsvValue
    }
    function pickAt(h: real, s: real, v: real) {
        hue = h
        sat = s
        val = v
        fromMarker = true
        selectedColor = Qt.hsva(h, s, v, 1)
        fromMarker = false
    }
    function hexOf(c: color): string {
        function two(x) {
            const s = Math.round(x * 255).toString(16).toUpperCase()
            return s.length < 2 ? "0" + s : s
        }
        return "#" + two(c.r) + two(c.g) + two(c.b)
    }
    function setChannel(index: int, v: int) {
        const rgb = [Math.round(selectedColor.r * 255), Math.round(selectedColor.g * 255),
                     Math.round(selectedColor.b * 255)]
        rgb[index] = Math.max(0, Math.min(255, v))
        selectedColor = Qt.rgba(rgb[0] / 255, rgb[1] / 255, rgb[2] / 255, 1)
    }

    onSelectedColorChanged: {
        if (!fromMarker)
            placeMarker()
    }
    onAboutToShow: {
        startColor = selectedColor
        placeMarker()
        hexField.showColor()
    }
    onAccepted: config.addRecentColor(selectedColor)

    modal: true
    width: 462
    standardButtons: Dialog.Ok | Dialog.Cancel

    ColumnLayout {
        width: parent.width
        spacing: 12

        RowLayout {
            spacing: 14

            // ── saturation / brightness area, hue strip ─────────────────
            ColumnLayout {
                spacing: 10

                Item {
                    id: svArea
                    objectName: "colorArea"
                    Layout.preferredWidth: 256
                    Layout.preferredHeight: 176
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("Saturation and brightness")

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius
                        color: Qt.hsva(picker.hue, 1, 1, 1)
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: "#ffffffff" }
                            GradientStop { position: 1; color: "#00ffffff" }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius
                        gradient: Gradient {
                            GradientStop { position: 0; color: "#00000000" }
                            GradientStop { position: 1; color: "#ff000000" }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius
                        color: "transparent"
                        border.width: 1
                        border.color: svArea.activeFocus ? Theme.accent : Theme.ctlBorder
                    }
                    FocusRing { shown: svArea.activeFocus }

                    Rectangle {
                        objectName: "colorMarker"
                        x: Math.round(picker.sat * (svArea.width - 1)) - width / 2
                        y: Math.round((1 - picker.val) * (svArea.height - 1)) - height / 2
                        width: 14
                        height: 14
                        radius: 7
                        color: "transparent"
                        border.width: 1
                        border.color: picker.ringOuter
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 1
                            radius: 6
                            color: picker.selectedColor
                            border.width: 2
                            border.color: picker.ringInner
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        function pick(mouse) {
                            picker.pickAt(picker.hue,
                                          Math.max(0, Math.min(1, mouse.x / (svArea.width - 1))),
                                          1 - Math.max(0, Math.min(1, mouse.y / (svArea.height - 1))))
                        }
                        onPressed: function(mouse) {
                            svArea.forceActiveFocus()
                            pick(mouse)
                        }
                        onPositionChanged: function(mouse) { pick(mouse) }
                    }
                    Keys.onLeftPressed: picker.pickAt(picker.hue, Math.max(0, picker.sat - 0.01), picker.val)
                    Keys.onRightPressed: picker.pickAt(picker.hue, Math.min(1, picker.sat + 0.01), picker.val)
                    Keys.onUpPressed: picker.pickAt(picker.hue, picker.sat, Math.min(1, picker.val + 0.01))
                    Keys.onDownPressed: picker.pickAt(picker.hue, picker.sat, Math.max(0, picker.val - 0.01))
                }

                Item {
                    id: hueStrip
                    objectName: "hueStrip"
                    Layout.preferredWidth: 256
                    Layout.preferredHeight: 18
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("Hue")

                    // 1 is red again: the strip stops just short of it.
                    readonly property real last: 0.999

                    Rectangle {
                        y: 3
                        width: parent.width
                        height: 12
                        radius: Theme.radius
                        border.width: 1
                        border.color: hueStrip.activeFocus ? Theme.accent : Theme.ctlBorder
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0 / 6; color: "#ff0000" }
                            GradientStop { position: 1 / 6; color: "#ffff00" }
                            GradientStop { position: 2 / 6; color: "#00ff00" }
                            GradientStop { position: 3 / 6; color: "#00ffff" }
                            GradientStop { position: 4 / 6; color: "#0000ff" }
                            GradientStop { position: 5 / 6; color: "#ff00ff" }
                            GradientStop { position: 6 / 6; color: "#ff0000" }
                        }
                    }
                    Rectangle {
                        objectName: "hueHandle"
                        x: Math.round(picker.hue * (hueStrip.width - 1)) - width / 2
                        width: 8
                        height: 18
                        radius: 3
                        color: Qt.hsva(picker.hue, 1, 1, 1)
                        border.width: 1
                        border.color: picker.ringOuter
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 1
                            radius: 2
                            color: "transparent"
                            border.width: 2
                            border.color: picker.ringInner
                        }
                    }
                    FocusRing { shown: hueStrip.activeFocus }

                    MouseArea {
                        anchors.fill: parent
                        function pick(mouse) {
                            picker.pickAt(Math.max(0, Math.min(hueStrip.last, mouse.x / (hueStrip.width - 1))),
                                          picker.sat, picker.val)
                        }
                        onPressed: function(mouse) {
                            hueStrip.forceActiveFocus()
                            pick(mouse)
                        }
                        onPositionChanged: function(mouse) { pick(mouse) }
                    }
                    Keys.onLeftPressed: picker.pickAt(Math.max(0, picker.hue - 1 / 360), picker.sat, picker.val)
                    Keys.onRightPressed: picker.pickAt(Math.min(hueStrip.last, picker.hue + 1 / 360),
                                                       picker.sat, picker.val)
                }
            }

            // ── before | after, hex, red / green / blue ─────────────────
            ColumnLayout {
                spacing: 8
                Layout.alignment: Qt.AlignTop

                // One outlined swatch in two halves. A click on the
                // "before" half goes back to it.
                Item {
                    Layout.preferredWidth: 168
                    Layout.preferredHeight: 44
                    Rectangle {
                        objectName: "colorBefore"
                        width: parent.width / 2
                        height: parent.height
                        topLeftRadius: Theme.radius
                        bottomLeftRadius: Theme.radius
                        color: picker.startColor
                        MouseArea {
                            anchors.fill: parent
                            // The focus first, as every other click in
                            // the dialog: text typed and not committed
                            // is committed now, then replaced — it
                            // would otherwise come back at OK.
                            onPressed: parent.forceActiveFocus()
                            onClicked: picker.selectedColor = picker.startColor
                        }
                    }
                    Rectangle {
                        objectName: "colorAfter"
                        x: parent.width / 2
                        width: parent.width / 2
                        height: parent.height
                        topRightRadius: Theme.radius
                        bottomRightRadius: Theme.radius
                        color: picker.selectedColor
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.ctlBorder
                    }
                }
                RowLayout {
                    Layout.preferredWidth: 168
                    spacing: 0
                    Label {
                        text: qsTr("Before")
                        color: Theme.dim
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: 84
                    }
                    Label {
                        text: qsTr("After")
                        color: Theme.dim
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: 84
                    }
                }

                GridLayout {
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8
                    Layout.topMargin: 2

                    Label {
                        text: qsTr("Hex")
                        color: Theme.dim
                        Layout.preferredWidth: 48
                    }
                    TextField {
                        id: hexField
                        objectName: "hexField"
                        Layout.preferredWidth: 110
                        font.family: Theme.numFamily
                        font.pixelSize: Theme.numPx
                        maximumLength: 7
                        text: picker.hexOf(picker.selectedColor)

                        // Show the stored colour, whatever was typed: text
                        // typed and not taken (not a colour, or the stored
                        // colour in another case) leaves the binding's
                        // value unchanged, so nothing would replace it.
                        // Installing the binding anew evaluates it and
                        // sets the text.
                        function showColor() {
                            text = Qt.binding(function() { return picker.hexOf(picker.selectedColor) })
                        }
                        // Return or focus loss: "#rgb", "#rrggbb", with or
                        // without the "#". Anything else changes nothing.
                        onEditingFinished: {
                            let typed = text.trim()
                            if (typed.length > 0 && typed[0] !== "#")
                                typed = "#" + typed
                            if (/^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6})$/.test(typed)
                                    && typed.toUpperCase() !== picker.hexOf(picker.selectedColor))
                                picker.selectedColor = typed
                            showColor()
                        }
                    }

                    Label {
                        text: qsTr("Red")
                        color: Theme.dim
                    }
                    SpinBox {
                        objectName: "redBox"
                        Layout.preferredWidth: 110
                        from: 0
                        to: 255
                        value: Math.round(picker.selectedColor.r * 255)
                        onValueModified: picker.setChannel(0, value)
                    }
                    Label {
                        text: qsTr("Green")
                        color: Theme.dim
                    }
                    SpinBox {
                        objectName: "greenBox"
                        Layout.preferredWidth: 110
                        from: 0
                        to: 255
                        value: Math.round(picker.selectedColor.g * 255)
                        onValueModified: picker.setChannel(1, value)
                    }
                    Label {
                        text: qsTr("Blue")
                        color: Theme.dim
                    }
                    SpinBox {
                        objectName: "blueBox"
                        Layout.preferredWidth: 110
                        from: 0
                        to: 255
                        value: Math.round(picker.selectedColor.b * 255)
                        onValueModified: picker.setChannel(2, value)
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.border
        }

        // ── the template's colours, the colours picked last ─────────────
        GridLayout {
            columns: 2
            columnSpacing: 10
            rowSpacing: 8

            Label {
                text: qsTr("Template")
                color: Theme.dim
                Layout.preferredWidth: 64
                Layout.minimumHeight: 22
                verticalAlignment: Text.AlignVCenter
            }
            Row {
                objectName: "templateColors"
                spacing: 6
                Repeater {
                    model: picker.templateColors
                    delegate: Button {
                        id: templateSwatch
                        required property var modelData
                        width: 28
                        height: 22
                        Accessible.name: modelData.name
                        ToolTip.visible: hovered
                        ToolTip.text: modelData.name
                        onClicked: picker.selectedColor = modelData.color
                        Swatch {
                            fill: templateSwatch.modelData.color
                            keyboardFocus: templateSwatch.visualFocus
                            hovered: templateSwatch.hovered
                            down: templateSwatch.down
                        }
                    }
                }
            }

            Label {
                text: qsTr("Recent")
                color: Theme.dim
                Layout.minimumHeight: 22
                verticalAlignment: Text.AlignVCenter
            }
            Row {
                objectName: "recentColors"
                spacing: 6
                Label {
                    objectName: "recentColorsHint"
                    visible: config.recentColors.length === 0
                    height: 22
                    verticalAlignment: Text.AlignVCenter
                    text: qsTr("None yet")
                    color: Theme.dim
                    font.pixelSize: 12
                }
                Repeater {
                    model: config.recentColors
                    delegate: Button {
                        id: recentSwatch
                        required property string modelData
                        width: 28
                        height: 22
                        Accessible.name: modelData
                        onClicked: picker.selectedColor = modelData
                        Swatch {
                            fill: recentSwatch.modelData
                            keyboardFocus: recentSwatch.visualFocus
                            hovered: recentSwatch.hovered
                            down: recentSwatch.down
                        }
                    }
                }
            }
        }
    }
}
