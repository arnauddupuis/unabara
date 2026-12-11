import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * "Apply the template's colour scheme to the dive profile?": main.qml sets
 * `templateName` and calls open() when a loaded template carries a scheme
 * and the policy says "ask". The buttons write the policy (when
 * remembered) and apply the scheme through the context properties.
 */
Dialog {
    id: templateColorsDialog
    title: qsTr("Apply Template Colors?")
    property string templateName: ""
    modal: true
    width: 450
    // No explicit height: the dialog sizes to its content. A fixed height
    // overflows when the wrapped text needs more lines (theme/font/locale
    // dependent), pushing the buttons outside the popup.

    onAboutToShow: rememberColorChoiceCheck.checked = false

    ColumnLayout {
        width: parent.width
        spacing: 15

        Label {
            text: qsTr("The template \"%1\" comes with a color scheme.\n\nApply it to the dive profile (curve, indicator, grid and deco zone colors)?").arg(templateColorsDialog.templateName)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        CheckBox {
            id: rememberColorChoiceCheck
            text: qsTr("Remember my choice for all templates")
            checked: false
        }
    }

    // The footer's buttons, with their roles: the PLATFORM orders them (a
    // yes / no pair). The roles close the dialog — No's role is a reject,
    // like Escape and a click outside — so each button's effect stays in
    // its own onClicked: "never" is written by No itself (when
    // remembered), never by a reject.
    footer: DialogButtonBox {
        Button {
            text: qsTr("No")
            DialogButtonBox.buttonRole: DialogButtonBox.NoRole
            onClicked: {
                if (rememberColorChoiceCheck.checked)
                    config.profileColorSchemePolicy = "never"
            }
        }
        Button {
            text: qsTr("Apply")
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.YesRole
            onClicked: {
                if (rememberColorChoiceCheck.checked)
                    config.profileColorSchemePolicy = "always"
                profileGenerator.applyColorScheme(overlayGenerator.primaryColor,
                                                  overlayGenerator.secondaryColor)
            }
        }
    }
}
