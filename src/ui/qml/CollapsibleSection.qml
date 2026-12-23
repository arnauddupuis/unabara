import QtQuick
import QtQuick.Layouts
import UnabaraTheme

/**
 * A titled inspector section with a clickable header that collapses/expands
 * its content. Children declared inside the section land in the content
 * column via the default property.
 *
 * Look (approved mock, mock.css .sec / .sec-h / .sec-b): a 32 px header
 * band on the window ground (Theme.panel under the mouse) with a 12 px
 * chevron and the title in the heading role at Theme.sectionPx, both in
 * Theme.sectionHead; the body on whatever the section sits on (the
 * sidebar's panel colour) with 10 / 14 / 12 px padding and 8 px between
 * rows; NO rule between header and body and ONE 1 px Theme.border rule
 * under the section, so stacked sections (host spacing 0) never double it.
 *
 * The header is a bare MouseArea on purpose: it is not a tab stop and a
 * click on it takes no focus (a value half-typed in a SpinBox elsewhere is
 * neither committed nor lost by a toggle).
 *
 * Usage:
 *   CollapsibleSection {
 *       Layout.fillWidth: true
 *       title: qsTr("Text")
 *       GridLayout { ... }
 *   }
 */
Column {
    id: section

    property string title: ""
    property bool expanded: true

    // Optional persistence: give the section a stable settingsKey (e.g.
    // "overlay_template", no '/') and its expand/collapse state is restored
    // from Config on creation and saved on every toggle. The declared
    // `expanded` value acts as the first-run default.
    property string settingsKey: ""

    // Persistence backend. Defaults to the app's Config context property but
    // stays optional, so the component can be instantiated in a tool or a
    // QML test that has no `config` (typeof guards the missing name).
    property var settingsStore: typeof config !== "undefined" ? config : null

    default property alias contentData: contentColumn.data

    spacing: 0

    // Persistence must stay off until the restore has run: applying the
    // instantiating document's initial `expanded:` value fires
    // onExpandedChanged during object creation (with settingsKey already
    // set), which would overwrite the stored state with the default.
    property bool _stateRestored: false

    Component.onCompleted: {
        if (settingsKey !== "" && settingsStore)
            expanded = settingsStore.sectionExpanded(settingsKey, expanded)
        _stateRestored = true
    }

    onExpandedChanged: {
        if (_stateRestored && settingsKey !== "" && settingsStore)
            settingsStore.setSectionExpanded(settingsKey, expanded)
    }

    // Expand without the slide animation, for programmatic reveals: the
    // What's New "Show me" flash measures the target's final geometry one
    // frame after the reveal, which the 150 ms slide would break.
    property bool _revealing: false
    function expandNow() {
        _revealing = true
        expanded = true
        _revealing = false
    }

    Rectangle {
        id: header
        objectName: "sectionHeader"
        width: section.width
        height: 32
        color: headerMouse.containsMouse ? Theme.panel : Theme.bg

        UIcon {
            id: chevron
            objectName: "sectionChevron"
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            name: section.expanded ? "chevron-down" : "chevron-right"
            size: 12
            color: Theme.sectionHead
        }

        Text {
            id: titleText
            objectName: "sectionTitle"
            anchors.left: chevron.right
            anchors.leftMargin: 8
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: section.title
            color: Theme.sectionHead
            font.family: Theme.headFamily
            font.pixelSize: Theme.sectionPx
            font.weight: Theme.headWeightOn
            font.capitalization: Theme.headCaps ? Font.AllUppercase : Font.MixedCase
            font.letterSpacing: Theme.headSpacing
            elide: Text.ElideRight
        }

        MouseArea {
            id: headerMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: section.expanded = !section.expanded
        }
    }

    // Clipped wrapper so the content slides away cleanly on collapse.
    Item {
        id: contentWrapper
        width: section.width
        clip: true
        // .sec-b padding: 10 px above, 12 px below the content.
        height: section.expanded ? contentColumn.implicitHeight + 22 : 0
        // Zero-height clipped items keep their children in the tab-focus
        // chain — without this, keyboard navigation walks blindly through
        // the controls of every collapsed section. Height > 0 keeps the
        // content visible while the collapse animation is still running.
        visible: section.expanded || height > 0

        Behavior on height {
            // Off until the persisted state has been applied: a stored
            // state that differs from the declared default would otherwise
            // play a visible slide on every launch. Also off during
            // expandNow() reveals.
            enabled: section._stateRestored && !section._revealing
            NumberAnimation { duration: 150; easing.type: Easing.InOutQuad }
        }

        ColumnLayout {
            id: contentColumn
            x: 14
            y: 10
            width: contentWrapper.width - 28
            spacing: 8
        }
    }

    // The section's one rule (.sec border-bottom): under the body, or right
    // under the header when collapsed.
    Rectangle {
        objectName: "sectionRule"
        width: section.width
        height: 1
        color: Theme.border
    }
}
