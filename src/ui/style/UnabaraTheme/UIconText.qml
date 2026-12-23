import QtQuick
import QtQuick.Templates as T

// Content of a button-like control (Button, ToolButton, ItemDelegate): an
// icon from OUR set (UIcon, Icons.qml) and/or a text, arranged per
// AbstractButton.display. Deliberately NOT Qt's IconLabel/IconImage: those
// resolve `icon.name` through the desktop icon theme, so the same button
// would look different on every machine — or blank where no theme exists.
//
// An icon name missing from Icons.qml draws nothing, takes no room, and is
// reported once per run (Icons.warnUnknown).
//
// Single-line text sits on Theme.ctlBaseline(height): fill the control's
// full height (zero vertical padding) to share the row baseline of the
// other controls.
Item {
    id: root

    property string iconName
    property real iconSize: 16
    property color iconColor: Theme.text
    property string text
    property font font
    property color color: Theme.text
    property int display: T.AbstractButton.TextBesideIcon
    property real spacing: 6
    // Qt.AlignHCenter (buttons) or Qt.AlignLeft (list rows).
    property int horizontalAlignment: Qt.AlignHCenter
    property bool mirrored: false

    readonly property bool hasIcon: iconName !== "" && Icons.has(iconName)
                                    && display !== T.AbstractButton.TextOnly
    readonly property bool hasText: text !== "" && display !== T.AbstractButton.IconOnly
    readonly property bool under: display === T.AbstractButton.TextUnderIcon
    readonly property real gap: hasIcon && hasText ? spacing : 0
    readonly property real iconPart: hasIcon ? iconSize : 0
    // The text's natural width, from a Text of its own with no width set:
    // the label's width follows from this value, and a Text narrowed to 0
    // reports an implicit width of 0 — read back from the label itself, a
    // button that went icon-only never got its label back (0 stayed 0).
    readonly property real textPart: hasText ? naturalText.implicitWidth : 0

    onIconNameChanged: Icons.warnUnknown(iconName)
    Component.onCompleted: Icons.warnUnknown(iconName)

    implicitWidth: under ? Math.max(iconPart, textPart) : iconPart + gap + textPart
    implicitHeight: under ? iconPart + gap + (hasText ? label.implicitHeight : 0)
                          : Math.max(iconPart, hasText ? label.implicitHeight : 0)
    baselineOffset: label.y + label.baselineOffset

    // Left edge of the icon+text group (centred, or flush left).
    readonly property real groupWidth: Math.min(width, implicitWidth)
    readonly property real groupX: horizontalAlignment === Qt.AlignLeft
                                   ? 0 : Math.round((width - groupWidth) / 2)

    UIcon {
        id: glyph
        visible: root.hasIcon
        name: root.hasIcon ? root.iconName : ""
        size: root.iconSize
        color: root.iconColor
        x: root.under ? Math.round((root.width - width) / 2)
                      : (root.mirrored ? root.groupX + root.groupWidth - width : root.groupX)
        y: root.under ? Math.round((root.height - root.implicitHeight) / 2)
                      : Math.round((root.height - height) / 2)
    }

    FontMetrics {
        id: metrics
        font: root.font
    }

    Text {
        id: label
        visible: root.hasText
        text: root.text
        font: root.font
        color: root.color
        elide: Text.ElideRight
        horizontalAlignment: root.under ? Text.AlignHCenter : Text.AlignLeft
        width: root.under ? root.width : Math.max(0, root.groupWidth - root.iconPart - root.gap)
        x: root.under ? 0 : (root.mirrored ? root.groupX : root.groupX + root.iconPart + root.gap)
        y: root.under ? glyph.y + root.iconPart + root.gap
                      : Theme.ctlBaseline(root.height) - metrics.ascent
    }

    // Never shown: measures (declared after the label, which stays the
    // item's first Text).
    Text {
        id: naturalText
        visible: false
        Accessible.ignored: true
        text: root.text
        font: root.font
    }
}
