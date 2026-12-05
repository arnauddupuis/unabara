import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UnabaraTheme

// The label of an inspector row (approved mock, mock.css .row > .lbl):
// the first column of a section's GridLayout, the control in the second.
//
//     GridLayout {
//         Layout.fillWidth: true
//         columns: 2
//         columnSpacing: 10
//         rowSpacing: 8
//         RowLabel { text: qsTr("Opacity") }
//         Slider { Layout.fillWidth: true; ... }
//     }
//
// Look: Theme.dim in the UI face at its regular weight (Theme.off while
// disabled — bind `enabled` to the row's own condition), NO trailing colon
// in the string. The column is a FIXED 112 px in every grid of every
// inspector: a label too long for it wraps onto two lines instead of
// widening the column, so the controls of all rows and all sections start
// at the same x (body padding 14 + 112 + columnSpacing 10). Every row is
// at least one control (Theme.ctlHeight, 28 px) high, so rows of check
// boxes and sliders keep the pitch of the rows with fields.
//
// objectName "rowLabel" is what app_chrome_test looks the labels up by.
Label {
    objectName: "rowLabel"
    Layout.preferredWidth: 112
    Layout.minimumWidth: 112
    Layout.maximumWidth: 112
    Layout.minimumHeight: Theme.ctlHeight
    verticalAlignment: Text.AlignVCenter
    wrapMode: Text.WordWrap
    color: enabled ? Theme.dim : Theme.off
}
