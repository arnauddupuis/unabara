pragma Singleton
import QtQuick

// Unabara's icon set: ONE table, icon name -> SVG path data.
//
// Line icons on a 16 px grid, drawn as 1.6 px round-capped, round-joined
// strokes (no fills) by UIcon.qml, which tints them from the theme. Vector
// paths inside QML on purpose: the app loads no SVG file at runtime and must
// not gain a QtSvg plugin dependency for its icons.
//
// The freedesktop names are the ones the app already requests through
// `icon.name:`, so those lines can stay unchanged when the style's buttons
// start drawing UIcon. The rest are glyphs the control files need.
QtObject {
    readonly property var paths: ({
        // ── freedesktop names used by the app today ──────────────────────
        "document-open": "M9 2H4.5A1.5 1.5 0 0 0 3 3.5v9A1.5 1.5 0 0 0 4.5 14h7a1.5 1.5 0 0 0 1.5-1.5V6L9 2z M9 2v4h4",
        "document-save": "M8 10V2.5 M5 5.5l3-3 3 3 M2.5 10v2.5a1 1 0 0 0 1 1h9a1 1 0 0 0 1-1V10",
        "edit-undo": "M6 3.5L3 6.5l3 3 M3 6.5h6.5a3.5 3.5 0 0 1 0 7H8",
        "edit-redo": "M10 3.5l3 3-3 3 M13 6.5H6.5a3.5 3.5 0 0 0 0 7H8",
        "zoom-in": "M3 7a4 4 0 1 0 8 0a4 4 0 1 0-8 0 M10 10l3.5 3.5 M5.2 7h3.6 M7 5.2v3.6",
        "zoom-out": "M3 7a4 4 0 1 0 8 0a4 4 0 1 0-8 0 M10 10l3.5 3.5 M5.2 7h3.6",
        "zoom-original": "M3.5 8a4.5 4.5 0 1 0 1.4-3.2 M3 2.8v2.4h2.4",
        "go-first": "M4 3.5v9 M12 3.5l-5 4.5 5 4.5",
        "go-previous": "M10 3.5l-5 4.5 5 4.5",
        "go-next": "M6 3.5l5 4.5-5 4.5",
        "go-last": "M12 3.5v9 M4 3.5l5 4.5-5 4.5",
        "help-about": "M2 8a6 6 0 1 0 12 0a6 6 0 1 0-12 0 M8 7.4v3.8 M8 4.9v.1",
        "window-close": "M4 4l8 8 M12 4l-8 8",
        // ── control glyphs ───────────────────────────────────────────────
        "check": "M3.4 8.3l3.2 3.2 6.1-6.7",
        "chevron-down": "M4 6l4 4 4-4",
        "chevron-up": "M4 10l4-4 4 4",
        "chevron-right": "M6 4l4 4-4 4",
        "plus": "M8 3v10 M3 8h10",
        "close": "M5 5l6 6 M11 5l-6 6",
        "play": "M4.7 2.9v10.2L13.3 8z",
        "pause": "M5.5 3.5v9 M10.5 3.5v9",
        "warning": "M8 2.4L14.6 13.6H1.4z M8 6.6v3.2 M8 11.7v.1"
    })

    function has(name: string): bool {
        return Object.prototype.hasOwnProperty.call(paths, name)
    }

    // Names already reported by warnUnknown(): one warning per name per
    // run, however many controls ask for it or how often they re-evaluate
    // (every theme switch re-runs the bindings that call pathFor()).
    property var reportedUnknown: ({})

    // Warns once about a non-empty name the table does not have. A typo in
    // an `icon.name:` then shows up in the log instead of as a silently
    // blank button.
    function warnUnknown(name: string) {
        if (name === "" || has(name) || reportedUnknown[name] === true)
            return
        reportedUnknown[name] = true
        console.warn("UIcon: unknown icon name \"" + name + "\"")
    }

    // Path data for `name`; empty (draws nothing) for an unknown name or
    // the empty string, with a one-time warning for a non-empty unknown one.
    function pathFor(name: string): string {
        if (!has(name)) {
            warnUnknown(name)
            return ""
        }
        return paths[name]
    }
}
