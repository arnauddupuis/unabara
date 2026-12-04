import QtQuick

// The UNABARA wordmark: the logo, set as text. Orbitron (Theme.brandFamily)
// in EVERY look — never Theme.headFamily, which is DejaVu Sans in the two
// plain looks — in the accent colour.
//
//   Wordmark {}
//
// Values from the approved mockups: 700 weight, 15 px, letter-spacing
// .14em (= 2.1 px). Qt adds the spacing after every letter, the last one
// included: that trailing 2.1 px stays inside the item, as in the mock
// (trimming it moved the ink 2 px right of the mock's).
Text {
    text: "UNABARA"
    color: Theme.accent
    font.family: Theme.brandFamily
    font.pixelSize: 15
    font.weight: Font.Bold
    font.letterSpacing: 2.1
}
