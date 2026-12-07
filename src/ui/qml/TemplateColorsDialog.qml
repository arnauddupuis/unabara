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

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            Button {
                text: qsTr("No")
                onClicked: {
                    if (rememberColorChoiceCheck.checked)
                        config.profileColorSchemePolicy = "never"
                    templateColorsDialog.close()
                }
            }

            Button {
                text: qsTr("Apply")
                highlighted: true
                onClicked: {
                    if (rememberColorChoiceCheck.checked)
                        config.profileColorSchemePolicy = "always"
                    profileGenerator.applyColorScheme(overlayGenerator.primaryColor,
                                                      overlayGenerator.secondaryColor)
                    templateColorsDialog.close()
                }
            }
        }
    }
}
