pragma Singleton
import QtQuick

// Unabara's theme: two settings in, tokens out.
//
// Every file of the UnabaraStyle control style reads its colours and fonts
// from here and nowhere else, so changing `look` or `scheme` re-evaluates
// their bindings live — no reload, no restart. App QML reaches the tokens
// with `import UnabaraTheme`; it must NEVER `import UnabaraStyle` (that
// import makes a file use the style's control files directly, whatever
// style is active).
//
// Works with no Config at all (the control gallery and ui_style_test have
// none): both settings are plain properties with defaults, and main.qml
// pushes Config's values in with Binding elements. Unknown values fall back
// to the default look / "system" — see lookId / schemeId.
//
// Look-specific decisions live ONLY in this file. Control files read tokens
// (tabOn, headFamily, headCaps, ...) and never test `look`. Adding a look =
// one more pair of entries in `palettes`, one in `paletteOf` and one in
// `typeRoles`; no control file is touched.
QtObject {
    id: theme

    // ── the two user settings (stable ids, never display names) ──────────
    // "unabara" (default: brand colours + Orbitron headings + Share Tech
    // Mono numbers) | "deepblue" (brand colours, plain type) | "neutral"
    // (greys, plain type).
    property string look: "unabara"
    // "system" (follow the OS) | "light" | "dark"
    property string scheme: "system"

    // ── normalised settings: an unknown id never breaks a lookup ─────────
    readonly property string lookId: Object.prototype.hasOwnProperty.call(typeRoles, look)
                                     ? look : "unabara"
    readonly property string schemeId: scheme === "light" || scheme === "dark" ? scheme : "system"

    // What the OS reports. Unknown (no platform theme: Xvfb, offscreen)
    // counts as dark.
    readonly property int osScheme: Application.styleHints.colorScheme
    readonly property bool dark: schemeId === "dark"
                                 || (schemeId === "system" && osScheme !== Qt.ColorScheme.Light)

    // ── token tables ─────────────────────────────────────────────────────
    // Values from the approved mockups, but for the contrast pass of
    // 2026-12-11 (chunk 8, measured in rnd/UI_Research/chunk8): ctlBorder —
    // the edge that alone shows a field, a box, a track, a scroll thumb —
    // is 3:1 against panel and bg in every palette (it was 1.6-2.5);
    // ctlHover is at least 1.15:1 against ctl and panel (the light ones
    // were 1.03-1.09, not to be seen), ctlPressed the same step further in
    // light; blueDark's accentPressed carries textOnAccent at 4.5:1.
    readonly property var palettes: ({
        neutralDark:  { bg: "#1f2124", panel: "#26282c", sunken: "#17181b", canvas: "#131416",
                        ctl: "#33363b", ctlBorder: "#6d7177", border: "#3a3d42",
                        text: "#e3e5e8", dim: "#a0a5ac", off: "#62666d",
                        accent: "#7fb2dc", textOnAccent: "#10161b",
                        ctlHover: "#3c4046", ctlPressed: "#2a2d31", tint: "#297fb2dc",
                        accentHover: "#92bfe3", accentPressed: "#6a9cc6",
                        scrim: "#80000000", scrimModeless: "#1f000000",
                        chartFill: "#477fb2dc", veil: "#e617181b" },
        neutralLight: { bg: "#eef0f1", panel: "#f9fafa", sunken: "#ffffff", canvas: "#c9cdd1",
                        ctl: "#ffffff", ctlBorder: "#868b90", border: "#d4d8dc",
                        text: "#1d2024", dim: "#596069", off: "#a6abb1",
                        accent: "#2b6a99", textOnAccent: "#ffffff",
                        ctlHover: "#e8eaec", ctlPressed: "#d8dbdd", tint: "#1f2b6a99",
                        accentHover: "#357ab0", accentPressed: "#22577e",
                        scrim: "#80000000", scrimModeless: "#1f000000",
                        chartFill: "#382b6a99", veil: "#e6ffffff" },
        blueDark:     { bg: "#071c2c", panel: "#0b2942", sunken: "#04141f", canvas: "#031019",
                        ctl: "#103654", ctlBorder: "#3d769c", border: "#14405f",
                        text: "#e6f1f9", dim: "#8fb8d6", off: "#47708c",
                        accent: "#3498db", textOnAccent: "#04141f",
                        ctlHover: "#154268", ctlPressed: "#0c2b44", tint: "#2e3498db",
                        accentHover: "#4aa5e2", accentPressed: "#2b83be",
                        scrim: "#80000000", scrimModeless: "#1f000000",
                        chartFill: "#4c3498db", veil: "#e604141f" },
        blueLight:    { bg: "#e6f1f9", panel: "#f6fafd", sunken: "#ffffff", canvas: "#b9cedd",
                        ctl: "#ffffff", ctlBorder: "#6a8ea9", border: "#c3dbea",
                        text: "#0a2f4b", dim: "#3c6c8d", off: "#9db6c7",
                        accent: "#1b6aa3", textOnAccent: "#ffffff",
                        ctlHover: "#e2ebf2", ctlPressed: "#cddde9", tint: "#1f1b6aa3",
                        accentHover: "#2279ba", accentPressed: "#155685",
                        scrim: "#80000000", scrimModeless: "#1f000000",
                        chartFill: "#3d1b6aa3", veil: "#e6ffffff" }
    })
    // Unabara shares Deep Blue's colours and differs only in type.
    readonly property var paletteOf: ({ unabara: "blue", deepblue: "blue", neutral: "neutral" })
    readonly property var typeRoles: ({
        neutral:  { head: "DejaVu Sans", num: "DejaVu Sans", headPx: 13, headWeight: 400,
                    headWeightOn: 700, caps: false, spacing: 0, tabAccent: false,
                    clockPx: 13, clockWeight: 700, clockAccent: false,
                    titlePx: 13, sectionPx: 12, sectionAccent: false, numPx: 13 },
        deepblue: { head: "DejaVu Sans", num: "DejaVu Sans", headPx: 13, headWeight: 400,
                    headWeightOn: 700, caps: false, spacing: 0, tabAccent: true,
                    clockPx: 13, clockWeight: 700, clockAccent: false,
                    titlePx: 13, sectionPx: 12, sectionAccent: false, numPx: 13 },
        unabara:  { head: "Orbitron", num: "Share Tech Mono", headPx: 11, headWeight: 600,
                    headWeightOn: 600, caps: true, spacing: 1.1, tabAccent: true,
                    clockPx: 16, clockWeight: 400, clockAccent: true,
                    titlePx: 12, sectionPx: 11, sectionAccent: true, numPx: 14 }
    })

    readonly property var p: palettes[paletteOf[lookId] + (dark ? "Dark" : "Light")]
    readonly property var t: typeRoles[lookId]

    // ── surface and text colours ─────────────────────────────────────────
    readonly property color bg: p.bg
    readonly property color panel: p.panel
    readonly property color sunken: p.sunken
    readonly property color canvas: p.canvas
    readonly property color ctl: p.ctl
    readonly property color ctlBorder: p.ctlBorder
    readonly property color border: p.border
    readonly property color text: p.text
    readonly property color dim: p.dim
    readonly property color off: p.off
    readonly property color accent: p.accent
    // Text/glyphs drawn ON an accent fill. Deliberately NOT "onAccent":
    // under that name (on + Uppercase, the signal-handler pattern) the
    // property was observed to read back #000000 on Qt 6.8.3 and 6.10.3,
    // from QML and from C++ alike. Keep token names off that pattern;
    // ui_style_test compares every token with its table entry.
    readonly property color textOnAccent: p.textOnAccent
    // Control states. ctlHover / ctlPressed: the fill of a control (button,
    // combo, spin arrow, list row) under the mouse / while pressed.
    // accentHover / accentPressed: the same for accent-filled ones (primary
    // and checked buttons, slider knob). tint: the translucent accent of the
    // 2 px keyboard-focus halo (the mockups' translucent accent).
    readonly property color ctlHover: p.ctlHover
    readonly property color ctlPressed: p.ctlPressed
    readonly property color accentHover: p.accentHover
    readonly property color accentPressed: p.accentPressed
    readonly property color tint: p.tint
    // The veil drawn over the window behind a popup: scrim behind a modal
    // one (a dialog), scrimModeless behind a dimming modeless one. Black at
    // 50 % / 12 % (Basic's own values), the same in every look and scheme;
    // they sit in the palette tables so the test's literal table checks
    // their alpha too.
    readonly property color scrim: p.scrim
    readonly property color scrimModeless: p.scrimModeless
    // The ground of a label lying on a clip thumbnail.
    readonly property color veil: p.veil
    // The area under the timeline chart's depth curve: the accent at a
    // per-palette alpha (the mockups' --chart-fill).
    readonly property color chartFill: p.chartFill
    // Selected-tab text: the accent in the brand looks, plain text in Neutral.
    readonly property color tabOn: t.tabAccent ? accent : text
    // The timeline's time readout (with clockPx / clockWeight below): the
    // accent in the Unabara look, plain text in the two others.
    readonly property color clockColor: t.clockAccent ? accent : text
    // The title of a collapsible section (and its chevron): the accent in
    // the Unabara look, plain text in the two others (mock.css .sec-h).
    readonly property color sectionHead: t.sectionAccent ? accent : text

    // ── meaning colours (the app's existing semantic colours) ────────────
    // Identical in every look. The *Text variants are for text and thin
    // strokes: a darker shade on light grounds, where the base colour
    // lacks contrast.
    readonly property color video: "#ff8c00"   // video: active clip, clip bands
    readonly property color warn: "#e0a030"    // warning / deco
    readonly property color ok: "#3cb371"      // synced / success
    readonly property color bad: "#e05050"     // error / problem
    readonly property color brand: "#3498db"   // logo blue
    readonly property color warnText: dark ? warn : "#8a5a00"
    readonly property color okText: dark ? ok : "#1c7a48"
    readonly property color badText: dark ? bad : "#c03030"
    readonly property color videoText: dark ? video : "#a85400"
    // The dark second tone of edit chrome drawn over user content (the
    // overlay editor's guides, frames and dots on template art; the video
    // overlays' red chrome on footage): a 1 px companion beside the
    // coloured line, so that on any ground one of the two reads. Black at
    // 60 %: >= 3:1 over white (5.74), the light canvases (4.88 / 4.90) and
    // the #ff3030 chrome itself (3.43); the same in every look and scheme,
    // like the chrome it goes with (chunk 8, pass8/chrome_sweep.py).
    readonly property color chromeShade: "#99000000"
    // The Cells list's override badges (custom font / colour / shadow):
    // the canvas dots' cyan / magenta / orange in dark; in light, darker
    // shades of the same hues, >= 3:1 on the panel, a hovered row and a
    // selected row (they were 1.19 / 2.98 / 1.88 on the light panel).
    // The canvas dots themselves sit on template art and keep the pure
    // colours (with a chromeShade ring).
    readonly property color badgeFont: dark ? "#00ffff" : "#008b8b"
    readonly property color badgeColor: dark ? "#ff00ff" : "#d000d0"
    readonly property color badgeShadow: dark ? "#ffa500" : "#b07000"

    // ── type ─────────────────────────────────────────────────────────────
    readonly property string uiFamily: "DejaVu Sans"
    readonly property int uiPx: 13
    readonly property string headFamily: t.head
    readonly property string numFamily: t.num
    readonly property int headPx: t.headPx
    readonly property int headWeight: t.headWeight
    readonly property int headWeightOn: t.headWeightOn
    readonly property bool headCaps: t.caps
    readonly property real headSpacing: t.spacing
    // The timeline's time readout, in numFamily (colour: clockColor).
    readonly property int clockPx: t.clockPx
    readonly property int clockWeight: t.clockWeight
    // Heading-role sizes (headFamily, headWeightOn, headCaps, headSpacing):
    // a sidebar title (mock.css .side-h) and a section title (.sec-h).
    readonly property int titlePx: t.titlePx
    readonly property int sectionPx: t.sectionPx
    // Size of the numbers in a field (SpinBox), in numFamily.
    readonly property int numPx: t.numPx
    // The UNABARA wordmark is the logo: always Orbitron, in every look.
    readonly property string brandFamily: "Orbitron"

    readonly property int radius: 4
    // Height of every single-line control (buttons, fields, combos, spin
    // boxes, slider rows, list rows).
    readonly property int ctlHeight: 28

    // One text baseline for every single-line control, whatever its font:
    // where body text (uiFamily, uiPx) sits when centred in a box of height
    // `h`. A control places its text at ctlBaseline(height) - its own
    // font's ascent, so a Button, TextField, ComboBox and a SpinBox in the
    // number face line up in a row instead of each centring its own face.
    readonly property FontMetrics uiMetrics: FontMetrics {
        font.family: theme.uiFamily
        font.pixelSize: theme.uiPx
    }
    function ctlBaseline(h: real): real {
        return Math.round((h - uiMetrics.height) / 2 + uiMetrics.ascent)
    }
}
