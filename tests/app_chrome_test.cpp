// app_chrome_test — the app's own chrome QML (unified UI, chunk 4 onwards):
// the files under src/ui/qml that have moved onto Theme tokens, checked at
// the source and, where a file can run outside the app, at runtime.
//
// What it proves:
//   1. appChromeUsesThemeTokens — every file in kChromeMigrated takes its
//      colours and fonts from Theme: no palette.* / SystemPalette, no CSS
//      colour string, no font-family literal, and every colour literal left
//      in it is on a COUNTED allow-list (file, literal, exact count, reason)
//      — a ratchet both ways: an unlisted literal fails, and so does an
//      entry whose count no longer matches the file ("tighten me").
//   2. appThemeTokensExist — every `Theme.<name>` in any src/ui/qml file
//      names a real property or method of the live Theme singleton, and
//      none of its internals. The app's .qmllint.ini switches qmllint's
//      MissingProperty off, so a misspelt token is otherwise silent (in
//      paint code until that code runs, in a binding until boot).
//   3. the UNABARA wordmark (UnabaraTheme/Wordmark.qml, the module type the
//      toolbar uses) resolves to the bundled Orbitron, bold, in the accent
//      colour, in all 6 look x scheme combinations.
//   4. main.qml's toolbar and window follow the approved mock (source pins:
//      main.qml itself cannot be loaded outside the app).
//   5. the real TimelineView.qml (bar, clock, chart, status row, Canvas
//      repaint on every look / scheme switch, horizontal wheel) and the real
//      ToastNotification.qml (look, width cap, wrapping, focus), loaded BY
//      SOURCE PATH with the real C++ Timeline + ClipListModel and stubs for
//      the `mainWindow` and `config` context properties.
//   6. (chunk 5) the Dive Computer Overlay and Dive Profile tabs: the
//      shared pieces — UnabaraTheme's SegmentedSwitch (contract, keyboard
//      equal to the TabBar it replaced, painted focus), SidePanel inside a
//      SplitView, CollapsibleSection, EmptyState, RowLabel, Swatch — and the
//      REAL OverlayCanvas, OverlayEditor, CellsPanel, OverlayCell and
//      ProfileEditor loaded by source path with QML stubs of the generators
//      (checked against OverlayGenerator's meta-object): looks follow the
//      theme, rows follow the mock, and every control still does what it
//      did (nothing disconnected, the SpinBoxes' commit contract).
//   7. the previews catch up when their tab is shown (source pins on
//      main.qml, runtime on OverlayCanvas).
//   8. no Qt/QML warning during the whole run.
//
// Set-up: the ui_style_test one (gallery window, our style, the Theme from
// ui_gallery.qrc), so a component loaded from a src/ui/qml SOURCE PATH shares
// the same Theme singleton. The core library (unabara_testlib) and
// timeline.cpp are linked in for Timeline / ClipListModel / DiveData; Config
// is linked too but NEVER constructed (TimelineView's `config` is a stub),
// and the settings store is isolated anyway.

#include <atomic>
#include <cmath>

#include <QLocale>
#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFontInfo>
#include <QJSValue>
#include <QMetaMethod>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlProperty>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickImageProvider>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextOption>
#include <QWheelEvent>
#include <QtTest>

#include "settings_isolation.h"
#include "ui_gallery/gallery_support.h"
#include "app_chrome_harness.h"

#include "include/core/clip_list_model.h"
#include "include/core/dive_data.h"
#include "include/core/units.h"
#include "include/core/video_clip.h"
#include "include/ui/timeline.h"

// timeline.cpp pokes these globals (null-guarded) to push the current time
// into the Quick image providers; stubbed as in timeline_facade_test.cpp.
#include "include/generators/overlay_gen.h"
#include "include/generators/overlay_image_provider.h"
#include "include/generators/profile_image_provider.h"
OverlayImageProvider* g_imageProvider = nullptr;
ProfileImageProvider* g_profileImageProvider = nullptr;
void OverlayImageProvider::setCurrentTime(double) {}
void ProfileImageProvider::setCurrentTime(double) {}

using namespace AppChrome;

namespace {

// ── the files that have moved onto Theme tokens ─────────────────────────
// Later chunks append the files they migrate. A file joins this list in the
// change that migrates it, never before.
const QStringList kChromeMigrated = {
    QStringLiteral("main.qml"),
    QStringLiteral("TimelineView.qml"),
    QStringLiteral("ToastNotification.qml"),
    // The What's New "Show me" frame, moved out of main.qml.
    QStringLiteral("ShowMeFlash.qml"),
    // chunk 5: the Dive Computer Overlay / Dive Profile frames.
    QStringLiteral("OverlayCanvas.qml"),
    QStringLiteral("CollapsibleSection.qml"),
    QStringLiteral("SidePanel.qml"),
    QStringLiteral("EmptyState.qml"),
    // chunk 5: the Overlay Editor, the Cells list, the edit canvas.
    QStringLiteral("OverlayEditor.qml"),
    QStringLiteral("CellsPanel.qml"),
    QStringLiteral("InteractiveOverlayPreview.qml"),
    QStringLiteral("OverlayCell.qml"),
    // chunk 5: the Profile Editor and the two row components it
    // shares with the Overlay Editor.
    QStringLiteral("ProfileEditor.qml"),
    QStringLiteral("RowLabel.qml"),
    QStringLiteral("Swatch.qml"),
    // chunk 6: the Video tab's stage — the clip strip, the player (viewer
    // and transport), the overlay items over the footage.
    QStringLiteral("ClipStrip.qml"),
    QStringLiteral("VideoSyncPlayer.qml"),
    QStringLiteral("VideoOverlayItem.qml"),
    // chunk 6: the Video Inspector's content.
    QStringLiteral("VideoInspector.qml"),
    QStringLiteral("SyncSection.qml"),
    QStringLiteral("ColorPanel.qml"),
    QStringLiteral("PercentField.qml"),
    // chunk 7, pass 0: the dialogs moved out of main.qml unchanged (main.qml
    // was already on the list: they were scanned there before).
    QStringLiteral("InfoDialog.qml"),
    QStringLiteral("UpdateDialog.qml"),
    QStringLiteral("ExportProgressDialog.qml"),
    QStringLiteral("VideoExportProgressDialog.qml"),
    QStringLiteral("TemplateColorsDialog.qml"),
    QStringLiteral("DiveSelectionDialog.qml"),
    // chunk 7, pass L: the Settings tab and the release notes.
    QStringLiteral("SettingsPanel.qml"),
    QStringLiteral("WhatsNewDialog.qml"),
    // The app's own colour dialog (2026-12-11), born on tokens.
    QStringLiteral("ColorPickerDialog.qml"),
};

// Every src/ui/qml file chunk 5 migrated (its seven files and the app
// components it made; SegmentedSwitch lives in the UnabaraTheme module):
// appChromeUsesThemeTokens fails if one of them drops off kChromeMigrated.
const QStringList kChunk5Files = {
    QStringLiteral("OverlayCanvas.qml"),     QStringLiteral("CollapsibleSection.qml"),
    QStringLiteral("OverlayEditor.qml"),     QStringLiteral("CellsPanel.qml"),
    QStringLiteral("InteractiveOverlayPreview.qml"), QStringLiteral("OverlayCell.qml"),
    QStringLiteral("ProfileEditor.qml"),     QStringLiteral("SidePanel.qml"),
    QStringLiteral("EmptyState.qml"),        QStringLiteral("RowLabel.qml"),
    QStringLiteral("Swatch.qml"),
};

// The src/ui/qml files chunk 6 has migrated so far (the Video tab; its
// later passes append theirs): the same guard as kChunk5Files.
const QStringList kChunk6Files = {
    QStringLiteral("ClipStrip.qml"),         QStringLiteral("VideoSyncPlayer.qml"),
    QStringLiteral("VideoOverlayItem.qml"),  QStringLiteral("VideoInspector.qml"),
    QStringLiteral("SyncSection.qml"),       QStringLiteral("ColorPanel.qml"),
    QStringLiteral("PercentField.qml"),
};

// The src/ui/qml files chunk 7 has migrated so far (the dialogs pass 0
// moved out of main.qml, then the Settings tab and What's New; main.qml
// itself was already listed): the same guard as kChunk5Files.
const QStringList kChunk7Files = {
    QStringLiteral("InfoDialog.qml"),        QStringLiteral("UpdateDialog.qml"),
    QStringLiteral("ExportProgressDialog.qml"), QStringLiteral("VideoExportProgressDialog.qml"),
    QStringLiteral("TemplateColorsDialog.qml"), QStringLiteral("DiveSelectionDialog.qml"),
    QStringLiteral("SettingsPanel.qml"),     QStringLiteral("WhatsNewDialog.qml"),
};

// The src/ui/qml files made after chunk 7: the same guard as kChunk5Files.
const QStringList kLaterFiles = {
    QStringLiteral("ColorPickerDialog.qml"),
};

// Colour literals a migrated file may still hold, each with its exact count
// and the reason it is still there. Literals are compared lower-case.
struct Allowed {
    const char* file;
    const char* literal;
    int count;
    const char* reason;
};
const Allowed kAllowed[] = {
    // The drop-target veil's text lies on Theme.scrim (50 % black) over the
    // window, light or dark: it must be light in both schemes, and no token
    // is (text / textOnAccent / sunken flip with the scheme).
    { "main.qml", "\"white\"", 1, "drop-target text on the scrim: light in both schemes, which no token is" },
    // Template data: what the editor shows / the canvas cell draws while the
    // generator (or the model) gives no colour; the overlay's own defaults.
    { "OverlayEditor.qml", "\"white\"", 2, "template data: label / data colour without a generator" },
    { "OverlayEditor.qml", "\"black\"", 1, "template data: shadow colour without a generator" },
    { "OverlayCell.qml", "\"white\"", 2, "template data: label / value colour before the model binds" },
    { "OverlayCell.qml", "\"black\"", 1, "template data: shadow colour before the model binds" },
    // Edit chrome over the template art: drawn on any background a template
    // brings, so not themed with the panels.
    { "OverlayCell.qml", "\"lime\"", 2, "edit chrome over template art: selection border, resize-handle fill" },
    { "OverlayCell.qml", "\"#004000\"", 1, "edit chrome over template art: resize-handle frame" },
    { "OverlayCell.qml", "\"#80000000\"", 1, "edit chrome over template art: the editor-only cell plate" },
    { "OverlayCell.qml", "\"red\"", 2, "edit chrome over template art: overlap border (still and dragged)" },
    { "OverlayCell.qml", "\"#40ffffff\"", 1, "edit chrome over template art: hover border" },
    { "OverlayCell.qml", "\"cyan\"", 2, "edit chrome over template art: custom-font dot, border while dragged" },
    { "OverlayCell.qml", "\"magenta\"", 1, "edit chrome over template art: custom-colour dot" },
    { "OverlayCell.qml", "\"orange\"", 1, "edit chrome over template art: custom-shadow dot" },
    { "InteractiveOverlayPreview.qml", "Qt.rgba(1, 1, 1, 0.3)", 1, "edit chrome over template art: snap grid lines" },
    { "InteractiveOverlayPreview.qml", "Qt.rgba(1, 215 / 255, 0, 0.9)", 1, "edit chrome over template art: centre alignment guide (gold)" },
    { "InteractiveOverlayPreview.qml", "Qt.rgba(0, 1, 1, 0.9)", 1, "edit chrome over template art: edge alignment guide (cyan)" },
    // The profile colours shown (and handed to the colour dialog) while
    // there is no generator: user data, not chrome.
    { "ProfileEditor.qml", "\"black\"", 2, "user colour fallback: background colour without a generator" },
    { "ProfileEditor.qml", "\"purple\"", 2, "user colour fallback: curve colour without a generator" },
    { "ProfileEditor.qml", "\"red\"", 2, "user colour fallback: deco-zone colour without a generator" },
    { "ProfileEditor.qml", "\"lime\"", 2, "user colour fallback: indicator colour without a generator" },
    { "ProfileEditor.qml", "\"#b4b4b4\"", 2, "user colour fallback: grid colour without a generator" },
    // Drawn over the user's footage (chunk 6, decision 8): the video's own
    // frame and the overlay items' edit chrome, on footage of any colour —
    // not themed with the panels.
    { "VideoSyncPlayer.qml", "\"black\"", 1, "the video frame, behind the footage (the letterbox bars show the canvas)" },
    { "VideoOverlayItem.qml", "\"#ff3030\"", 1, "edit chrome over footage: outline, handles, move chip" },
    { "VideoOverlayItem.qml", "\"white\"", 1, "edit chrome over footage: handle edge" },
    { "VideoOverlayItem.qml", "Qt.rgba(0, 0, 0, 0.9)", 1, "edit chrome over footage: move chip ground (its red glyph 4.76:1 over white footage)" },
    // The colour dialog draws colour itself: the area's two fades, the hue
    // strip's rainbow, and the marker rings that must show on any colour.
    { "ColorPickerDialog.qml", "\"#ffffffff\"", 1, "the colour area: white at the left edge" },
    { "ColorPickerDialog.qml", "\"#00ffffff\"", 1, "the colour area: the white fades out to the right" },
    { "ColorPickerDialog.qml", "\"#00000000\"", 1, "the colour area: no black at the top" },
    { "ColorPickerDialog.qml", "\"#ff000000\"", 1, "the colour area: black at the bottom edge" },
    { "ColorPickerDialog.qml", "\"#ff0000\"", 2, "the hue strip: red at both ends" },
    { "ColorPickerDialog.qml", "\"#ffff00\"", 1, "the hue strip: yellow" },
    { "ColorPickerDialog.qml", "\"#00ff00\"", 1, "the hue strip: green" },
    { "ColorPickerDialog.qml", "\"#00ffff\"", 1, "the hue strip: cyan" },
    { "ColorPickerDialog.qml", "\"#0000ff\"", 1, "the hue strip: blue" },
    { "ColorPickerDialog.qml", "\"#ff00ff\"", 1, "the hue strip: magenta" },
    { "ColorPickerDialog.qml", "\"#ffffff\"", 1, "the marker's inner ring: on any colour, so not a token" },
    { "ColorPickerDialog.qml", "\"#000000\"", 1, "the marker's outer ring: on any colour, so not a token" },
    { "ColorPickerDialog.qml", "\"red\"", 1, "a channel's name (the Red box's label), not a colour" },
    { "ColorPickerDialog.qml", "\"green\"", 1, "a channel's name (the Green box's label), not a colour" },
    { "ColorPickerDialog.qml", "\"blue\"", 1, "a channel's name (the Blue box's label), not a colour" },
};

// Theme members app QML must not read: the token tables behind the public
// tokens, and the look itself (per-look differences are tokens in Theme.qml
// — a look test in app QML is a look branch).
const QStringList kThemeInternals = {
    QStringLiteral("p"),       QStringLiteral("t"),         QStringLiteral("palettes"),
    QStringLiteral("paletteOf"), QStringLiteral("typeRoles"), QStringLiteral("look"),
    QStringLiteral("lookId"),
};

// Does updateCursor() read the DERIVED `exactDiveTime` binding? It runs from
// the change handlers of that binding's own sources (videoOffset, the
// player's position), i.e. before the binding re-evaluates, so it would read
// the previous value (the cursor trailed every offset edit by one step).
bool updateCursorReadsDerivedTime(const QString& code)
{
    static const QRegularExpression derived(QStringLiteral("\\b(exactDiveTime|currentDiveTime|videoPositionSeconds)\\b"));
    return functionBody(code, QStringLiteral("updateCursor")).contains(derived);
}

// The same for pushDepthSample(), which runs from onExactDiveTimeChanged:
// the sibling binding videoPositionSeconds (same source, the player's
// position) has not re-evaluated yet at that point.
bool pushDepthSampleReadsDerivedTime(const QString& code)
{
    static const QRegularExpression derived(QStringLiteral("\\b(exactDiveTime|currentDiveTime|videoPositionSeconds)\\b"));
    return functionBody(code, QStringLiteral("pushDepthSample")).contains(derived);
}

// Counts the wheel events an item is offered (whether or not it takes them):
// a notch "that changed nothing" proves something only if it landed.
class WheelCounter : public QObject
{
public:
    int count = 0;

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel)
            ++count;
        return false;
    }
};

// The four rules of appChromeUsesThemeTokens, for one file. Returns one
// line per failure.
QStringList scanChromeFile(const QString& path, const QString& name)
{
    QStringList failures;
    bool ok = false;
    const QList<SourceLine> lines = readSource(path, &ok);
    if (!ok || lines.size() < 10)
        return { name + QStringLiteral(": cannot read ") + path };

    // R1: the window palette is not a colour source any more.
    static const QRegularExpression paletteRef(QStringLiteral("\\bpalette\\s*[.{]|\\bSystemPalette\\b"));
    // R2: a colour written as a CSS function inside a string or template
    // literal ("rgba(255, 140, 0, 0.8)", `rgba(${r}, ...)`). Canvas styles
    // take colour VALUES (a token, Qt.rgba(token.r, token.g, token.b, a)).
    static const QRegularExpression cssColour(QStringLiteral("\\b(rgba?|hsla?)\\s*\\("),
                                              QRegularExpression::CaseInsensitiveOption);
    // R3: colour literals: a quoted hex colour of 3/4/6/8 digits, a quoted
    // colour NAME (anything QColor accepts: an open set, not a list kept
    // here), or Qt.rgba/hsla/hsva with a literal first argument.
    static const QRegularExpression hexColour(QStringLiteral("^#([0-9a-f]{3,4}|[0-9a-f]{6}|[0-9a-f]{8})$"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression word(QStringLiteral("^[a-z]+$"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression numericColour(QStringLiteral("Qt\\.(rgba|hsla|hsva)\\s*\\(\\s*[-0-9.][^)]*\\)"));
    // R4: fonts come from Theme too: no family literal, no all-literal
    // Canvas font string, no CSS generic family anywhere in a string.
    static const QRegularExpression familyLiteral(
        QStringLiteral("\\bfamily\\s*:\\s*[\"'`]|\\.font\\s*=\\s*[\"'][^\"']*[\"']\\s*;?\\s*$"));
    static const QRegularExpression genericFamily(
        QStringLiteral("\\b(sans-serif|serif|monospace|cursive|fantasy|system-ui)\\b"),
        QRegularExpression::CaseInsensitiveOption);

    QHash<QString, int> seen;
    QHash<QString, QString> firstAt;
    // The Canvas-font rule is about Canvas code: a file that never takes a
    // 2D context has none (OverlayEditor's `generator.font = font` assigns
    // a QFont VALUE to a generator property).
    bool hasCanvas = false;
    for (const SourceLine& l : lines)
        hasCanvas = hasCanvas || l.code.contains(QLatin1String("getContext("));
    const auto colourLiteral = [&](const QString& literal, int lineNo, const QString& code) {
        const QString key = literal.toLower();
        if (!seen.contains(key))
            firstAt.insert(key, name + QLatin1Char(':') + QString::number(lineNo) + QStringLiteral(": ")
                                    + code.trimmed());
        seen[key] += 1;
    };
    for (int i = 0; i < lines.size(); ++i) {
        const SourceLine& line = lines.at(i);
        const QString where = name + QLatin1Char(':') + QString::number(i + 1) + QStringLiteral(": ");
        if (line.code.contains(paletteRef))
            failures << where + QStringLiteral("palette reference: ") + line.code.trimmed();
        if (line.code.contains(familyLiteral))
            failures << where + QStringLiteral("font family literal: ") + line.code.trimmed();
        // A Canvas font is "<n>px '" + Theme.<x>Family + "'": an unquoted
        // multi-word family silently resolves to its LAST word ("Mono").
        static const QRegularExpression canvasFont(QStringLiteral("\\.font\\s*=(?!=)"));
        static const QRegularExpression canvasFontOk(QStringLiteral(
            "\\.font\\s*=\\s*\"\\d+px '\"\\s*\\+\\s*Theme\\.\\w+Family\\s*\\+\\s*\"'\"\\s*;?\\s*$"));
        if (hasCanvas && line.code.contains(canvasFont) && !line.code.contains(canvasFontOk))
            failures << where + QStringLiteral("canvas font is not \"<n>px '\" + Theme.<x>Family + \"'\": ") + line.code.trimmed();
        // One depth -> y mapping: nothing divides by maxDepth except the
        // line that defines depthScale (a second mapping is how layers end
        // up disagreeing on depth, and 0 / 0 on a surface-only dive).
        static const QRegularExpression dividesByMaxDepth(QStringLiteral("/\\s*maxDepth\\b"));
        if (line.code.contains(dividesByMaxDepth) && !line.code.contains(QLatin1String("var depthScale =")))
            failures << where + QStringLiteral("a second depth mapping (use depthScale): ") + line.code.trimmed();
        // No index access that sidesteps the scans above: palette["x"],
        // Theme["x"] (a misspelt one is silent in paint code).
        static const QRegularExpression indexed(QStringLiteral("\\b(palette|Theme)\\s*\\["));
        if (line.code.contains(indexed))
            failures << where + QStringLiteral("indexed palette / Theme access: ") + line.code.trimmed();
        for (const QString& literal : line.strings) {
            const QString text = inner(literal);
            if (text.contains(cssColour))
                failures << where + QStringLiteral("CSS colour string: ") + line.code.trimmed();
            if (text.contains(genericFamily))
                failures << where + QStringLiteral("font family literal: ") + line.code.trimmed();
            // A colour inside a longer string (rich-text markup such as
            // <font color="#ff8c00"> or style='color:red').
            static const QRegularExpression embedded(
                QStringLiteral("color\\s*[=:]\\s*\\\\?[\"']?\\s*(#[0-9a-f]{3,8}\\b|[a-z]+)"),
                QRegularExpression::CaseInsensitiveOption);
            for (QRegularExpressionMatchIterator it = embedded.globalMatch(text); it.hasNext();) {
                const QString value = it.next().captured(1);
                if (value.startsWith(QLatin1Char('#')) || QColor::isValidColorName(value))
                    colourLiteral(QLatin1Char('"') + value + QLatin1Char('"'), i + 1, line.code);
            }
            const QString trimmed = text.trimmed();
            const bool named = trimmed.contains(word) && QColor::isValidColorName(trimmed)
                               && trimmed.compare(QLatin1String("transparent"), Qt::CaseInsensitive) != 0;
            if (trimmed.contains(hexColour) || named)
                colourLiteral(QLatin1Char('"') + trimmed + QLatin1Char('"'), i + 1, line.code);
        }
        for (QRegularExpressionMatchIterator it = numericColour.globalMatch(line.code); it.hasNext();)
            colourLiteral(it.next().captured(0), i + 1, line.code);
    }

    // Every literal seen is allow-listed with its exact count; every entry
    // still matches the file.
    QHash<QString, int> allowed;
    for (const Allowed& a : kAllowed)
        if (name == QLatin1String(a.file))
            allowed.insert(QString::fromUtf8(a.literal).toLower(), a.count);
    for (auto it = seen.cbegin(); it != seen.cend(); ++it) {
        if (!allowed.contains(it.key()))
            failures << firstAt.value(it.key()) + QStringLiteral("  <- colour literal ") + it.key()
                            + QStringLiteral(" x") + QString::number(it.value())
                            + QStringLiteral(" is not on the allow-list: use a Theme token");
        else if (allowed.value(it.key()) != it.value())
            failures << name + QStringLiteral(": allow-list says ") + QString::number(allowed.value(it.key()))
                            + QStringLiteral(" x ") + it.key() + QStringLiteral(", the file has ")
                            + QString::number(it.value()) + QStringLiteral(" (update the entry)");
    }
    for (auto it = allowed.cbegin(); it != allowed.cend(); ++it)
        if (!seen.contains(it.key()))
            failures << name + QStringLiteral(": allow-list entry ") + it.key()
                            + QStringLiteral(" matches nothing any more: remove it");
    return failures;
}

} // namespace

// OverlayCanvas's Render page asks image://overlay/preview/<ts>: a provider
// that answers with a small transparent picture and counts the requests.
class StubOverlayProvider : public QQuickImageProvider
{
public:
    StubOverlayProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString&, QSize* size, const QSize&) override
    {
        ++requests;
        QImage image(4, 2, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        if (size)
            *size = image.size();
        return image;
    }
    static inline std::atomic<int> requests { 0 };
};

class AppChromeTest : public AppChromeHarness
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void appChromeUsesThemeTokens();
    void appThemeTokensExist();
    void wordmarkIsOrbitronInEveryLook();
    void mainToolbarFollowsTheMock();
    void profilePreviewCatchesUpWhenItsTabShows();
    void overlayCanvasCatchesUpWhenItsTabShows();

    void timelineBarAndCollapse();
    void timelineClockUsesTheClockTokens();
    void timelineStatusRowFollowsTheTheme();
    void timelineCurveStaysOutOfTheTimeLabelStrip();
    void timelinePaintsADiveThatNeverLeavesTheSurface();
    void timelineCanvasRepaintsOnEverySwitch();
    void timelineHorizontalWheelDoesNotZoom();
    void timelineBandClickTakesTheFocusFirst();
    void timelineVideoOffsetClampsATypedNumber();
    void timelineFollowsTheUnitSystem();
    void toastButtonsNeverTakeFocus();
    void toastFollowsTheTheme();
    void videoSyncPlayerCursorReadsTheSources();

    // chunk 5: the frames of the Dive Computer Overlay and Dive
    // Profile tabs.
    void sectionHeaderFollowsTheTheme();
    void sectionKeepsItsContract();
    void segmentedSwitchContract();
    void segmentedSwitchKeyboardIsTheTabBars();
    void segmentedSwitchFollowsTheTheme();
    void overlayCanvasModeStripAndGround();
    void overlayCanvasRefreshesOnlyWhileShown();
    void overlayCanvasShowsTheArtAtOneSizeInBothModes();
    void sidePanelCollapsesAndRestores();
    void sidePanelFollowsKeyboardFocus();
    void emptyStateWithAndWithoutAction();
    void emptyStateQuickImportList();
    void recentDivesAreWiredIn();
    void selectDiveDialogShowsTheSelectedRow();
    void selectDiveDialogDatesAreShort();
    void tabsZeroAndOneShareTheSidePanel();
    void showMeFlashWaitsForTheLayout();
    void showMeTargetsOfTheReleaseNotesAreHandled();

    // chunk 5: the Overlay Editor, the Cells list, the edit canvas.
    void overlayEditorResetButtonsHaveNoOwnOpacity();
    void overlayEditorTemplateButtonsNeverElide();
    void overlayEditorRowsFollowTheMock();
    void overlayEditorSwatchesAlwaysOutlined();
    void overlayEditorControlsStillApply();
    void overlayEditorColorDialogsOpenOnTheCurrentColor();
    void cellsListSelectionKeepsTheEyeBox();
    void cellsListBadgesFollowACellOverride();
    void overlayCellFontFactorIsTheRenderers();
    void overlayCellBordersPaintOverThePlate();
    void overlayCellPaddingScalesWithTheView();
    void overlayEditorSelectionDeclarationOrder();
    void overlayGeneratorStubsMatchTheRealGenerator();

    // chunk 5: the Profile Editor.
    void profileEditorRowsFollowTheMock();
    void profileEditorSwatchesAlwaysOutlined();
    void profileEditorSpinBoxesKeepTheirContract();
    void profileEditorControlsStillApply();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();

private:
    // The context OverlayEditor runs in (a QML `config` with the section
    // store and the template settings), and the editor in its SidePanel.
    QQmlContext* editorContext();
    QQuickItem* createEditorScene();
    // The same for ProfileEditor (plus an `overlayGenerator`), in tab 1's
    // SidePanel (400 / 280 px), every section opened.
    QQmlContext* profileContext();
    QQuickItem* createProfileScene();
    // The SpinBox contract of a plain `value:` box applying through
    // onValueModified: typing changes nothing until committed; Enter
    // commits exactly once; a typed value then focus loss (to `sink`)
    // commits exactly once; a later change of the source property FROM
    // OUTSIDE is shown (the binding survived the typing); the wheel changes
    // nothing. `panel` (a SidePanel, or null) scrolls the box into view.
    // Returns one line per failure; leaves the source at its start value.
    QStringList spinBoxContract(QQuickItem* box, QObject* source, const char* prop, int typedEnter,
                                int typedFocus, int outside, QQuickItem* sink, QQuickItem* panel);
    QObject* timelineOf(QQuickItem* view) const { return view->property("timeline").value<QObject*>(); }

    QQmlContext* m_editorContext = nullptr;
    QObject* m_editorConfig = nullptr;
    QQmlContext* m_profileContext = nullptr;
    QObject* m_overlayGeneratorStub = nullptr;
};

void AppChromeTest::initTestCase()
{
    initHarness(
        [] {
            qmlRegisterType<Timeline>("Unabara.UI", 1, 0, "Timeline");
            // OverlayEditor imports Unabara.Core (registered before the first load:
            // an import that failed once stays failed for the engine).
            qmlRegisterUncreatableMetaObject(Units::staticMetaObject, "Unabara.Core", 1, 0, "Units", QStringLiteral("enum only"));
            // ProfileEditor imports Unabara.Generators (no type of it is used).
            qmlRegisterModule("Unabara.Generators", 1, 0);
        },
        [](QQmlApplicationEngine& engine) {
            engine.addImageProvider(QStringLiteral("overlay"), new StubOverlayProvider);
        });
}

void AppChromeTest::cleanupTestCase()
{
    cleanupHarness();
}

void AppChromeTest::appChromeUsesThemeTokens()
{
    const QDir appDir(QStringLiteral(APP_QML_DIR));
    QVERIFY(!kChromeMigrated.isEmpty());
    QStringList failures;
    for (const QString& name : kChromeMigrated)
        failures << scanChromeFile(appDir.filePath(name), name);
    // An allow-list entry for a file that is not on the list is dead weight.
    for (const Allowed& a : kAllowed)
        if (!kChromeMigrated.contains(QLatin1String(a.file)))
            failures << QStringLiteral("allow-list entry for %1, which is not in kChromeMigrated").arg(a.file);
    // "chunk N" marked a literal as waiting for that chunk: chunk 7 was the
    // last one with such entries, and its pass L took or reasoned them all.
    for (const Allowed& a : kAllowed)
        if (QLatin1String(a.reason).contains(QLatin1String("chunk 7")))
            failures << QStringLiteral("allow-list entry %1 %2 still waits for chunk 7").arg(a.file, a.literal);
    // The list only grows: no chunk-5 file may drop off it.
    for (const QString& name : kChunk5Files)
        if (!kChromeMigrated.contains(name))
            failures << name + QStringLiteral(" is no longer in kChromeMigrated");
    for (const QString& name : kChunk6Files)
        if (!kChromeMigrated.contains(name))
            failures << name + QStringLiteral(" is no longer in kChromeMigrated");
    for (const QString& name : kChunk7Files)
        if (!kChromeMigrated.contains(name))
            failures << name + QStringLiteral(" is no longer in kChromeMigrated");
    for (const QString& name : kLaterFiles)
        if (!kChromeMigrated.contains(name))
            failures << name + QStringLiteral(" is no longer in kChromeMigrated");
    // Every migrated file is served by the app (resources.qrc, bare alias):
    // a component missing there loads here, by source path, and fails only
    // at runtime in the app.
    QFile qrc(appDir.filePath(QStringLiteral("../../../resources.qrc")));
    QVERIFY2(qrc.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(qrc.fileName()));
    const QString qrcText = QString::fromUtf8(qrc.readAll());
    for (const QString& name : kChromeMigrated)
        if (!qrcText.contains(QStringLiteral("<file alias=\"%1\">src/ui/qml/%1</file>").arg(name)))
            failures << name + QStringLiteral(" is not in resources.qrc (bare alias)");
    // QVERIFY2 truncates a long message, and colour-literal lines come in
    // hash order: the complete list, sorted, goes to the log line by line
    // and to a file beside the test binary.
    failures.sort();
    const QString dump = QDir(QCoreApplication::applicationDirPath())
                             .filePath(QStringLiteral("app_chrome_test_ratchet.txt"));
    QFile::remove(dump); // never a stale list from an earlier run
    if (!failures.isEmpty()) {
        QFile out(dump);
        if (out.open(QIODevice::WriteOnly | QIODevice::Text))
            out.write(failures.join(QLatin1Char('\n')).toUtf8() + '\n');
        qInfo().noquote() << failures.size() << "ratchet failure(s), also written to" << dump;
        for (const QString& f : failures)
            qInfo().noquote() << "  RATCHET" << f;
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
}

void AppChromeTest::appThemeTokensExist()
{
    const QDir appDir(QStringLiteral(APP_QML_DIR));
    const QStringList files = appDir.entryList({ QStringLiteral("*.qml") }, QDir::Files, QDir::Name);
    QVERIFY2(files.size() >= 15, qPrintable(appDir.absolutePath()));

    const QMetaObject* meta = m_theme->metaObject();
    const auto isMember = [meta](const QString& name) {
        if (meta->indexOfProperty(name.toLatin1().constData()) >= 0)
            return true;
        for (int i = 0; i < meta->methodCount(); ++i)
            if (QString::fromLatin1(meta->method(i).name()) == name)
                return true;
        return false;
    };
    // Sanity: the lookup itself works (a property, a method, a non-member).
    QVERIFY(isMember(QStringLiteral("panel")));
    QVERIFY(isMember(QStringLiteral("ctlBaseline")));
    QVERIFY(!isMember(QStringLiteral("pannel")));

    // `Theme.name` as an unqualified member access (`target: Theme` in a
    // Binding has no dot and names no token).
    static const QRegularExpression use(QStringLiteral("(?<![\\w.])Theme\\s*\\.\\s*([A-Za-z_]\\w*)"));
    QStringList failures;
    int uses = 0;
    for (const QString& name : files) {
        bool ok = false;
        const QList<SourceLine> lines = readSource(appDir.filePath(name), &ok);
        QVERIFY2(ok, qPrintable(name));
        for (int i = 0; i < lines.size(); ++i) {
            // Strings out: a "Theme.x" inside a message names nothing.
            QString code = lines.at(i).code;
            for (const QString& s : lines.at(i).strings)
                code.replace(s, QString(s.size(), QLatin1Char(' ')));
            static const QRegularExpression styleImport(QStringLiteral("^\\s*import\\s+UnabaraStyle\\b"));
            if (code.contains(styleImport))
                failures << name + QLatin1Char(':') + QString::number(i + 1) + QStringLiteral(": app QML imports UnabaraStyle");
            for (QRegularExpressionMatchIterator it = use.globalMatch(code); it.hasNext();) {
                const QString token = it.next().captured(1);
                ++uses;
                const QString where = name + QLatin1Char(':') + QString::number(i + 1) + QStringLiteral(": Theme.")
                                      + token;
                if (kThemeInternals.contains(token))
                    failures << where + QStringLiteral(" is internal to Theme.qml: read a public token");
                else if (!isMember(token))
                    failures << where + QStringLiteral(" does not exist on the Theme singleton");
            }
        }
    }
    qInfo("Theme.<token> uses in src/ui/qml: %d", uses);
    QVERIFY2(uses > 0, "no Theme.<token> use found: the scan reads nothing");
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
}

void AppChromeTest::wordmarkIsOrbitronInEveryLook()
{
    // Through the module type, as main.qml uses it: the qmldir line and the
    // .qrc entry are part of what is proven.
    QScopedPointer<QObject> mark(create("import QtQuick\nimport UnabaraTheme\nWordmark {}\n"));
    QVERIFY2(mark, "UnabaraTheme's Wordmark did not load");
    // Negative control: a heading-role text is NOT Orbitron in the plain
    // looks, so QFontInfo does tell the faces apart here.
    QScopedPointer<QObject> head(create("import QtQuick\nimport UnabaraTheme\n"
                                        "Text { text: \"UNABARA\"; font.family: Theme.headFamily }\n"));
    QVERIFY(head);
    int controlDiffers = 0;
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString tag = c.look + QLatin1Char('-') + c.scheme + QStringLiteral(": ");
        const QFont font = mark->property("font").value<QFont>();
        const QFontInfo info(font);
        QVERIFY2(info.family() == QLatin1String("Orbitron"), qPrintable(tag + info.family()));
        QVERIFY2(font.weight() == QFont::Bold, qPrintable(tag + QString::number(font.weight())));
        QCOMPARE(font.pixelSize(), 15);
        // .14em of 15 px; QFont keeps the spacing in 1/64 px (2.09375).
        QVERIFY2(qAbs(font.letterSpacing() - 2.1) < 0.02, qPrintable(tag + QString::number(font.letterSpacing())));
        QCOMPARE(hex(mark->property("color")), hex(m_theme->property("accent")));
        QCOMPARE(mark->property("text").toString(), QStringLiteral("UNABARA"));
        if (QFontInfo(head->property("font").value<QFont>()).family() != QLatin1String("Orbitron"))
            ++controlDiffers;
    }
    QCOMPARE(controlDiffers, 4); // deepblue and neutral, dark and light
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
}

// main.qml needs every C++ object main.cpp builds, so the toolbar is pinned
// at the source (the same technique as ui_style_test's
// mainTabsAreContentWidth).
// main.qml cannot be loaded here, so this is a source pin. The Dive Profile
// preview renders nothing while its tab is hidden (the cursor also moves
// during video playback), so it has to catch up when the tab becomes the
// current one — without that, a dive imported on another tab left the
// preview empty, and a cursor moved elsewhere left it stale, until the next
// cursor move. (Also driven in the real app on Qt 6.8.3 and 6.10.3.)
void AppChromeTest::profilePreviewCatchesUpWhenItsTabShows()
{
    bool readOk = false;
    QString source;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/main.qml"), &readOk))
        source += line.code + QLatin1Char('\n');
    QVERIFY(readOk);
    const qsizetype start = source.indexOf(QLatin1String("id: profilePreviewImage"));
    QVERIFY(start > 0);
    const qsizetype end = source.indexOf(QLatin1String("ProfileEditor {"), start);
    QVERIFY(end > start);
    const QString block = source.mid(start, end - start);

    // The hidden-tab guard is still there...
    const QString onTime = functionBody(block, QStringLiteral("onCurrentTimeChanged"));
    QVERIFY2(onTime.contains(QLatin1String("contentTabs.currentIndex === 1")),
             "the preview renders on every cursor move again, also while its tab is hidden");
    // ...and so is the catch-up it needs.
    static const QRegularExpression tabConnections(QStringLiteral(
        "Connections\\s*\\{\\s*target:\\s*contentTabs\\b"));
    QVERIFY2(block.contains(tabConnections), "the profile preview does not listen to the tab bar");
    const QString onTab = functionBody(block, QStringLiteral("onCurrentIndexChanged"));
    QVERIFY2(!onTab.isEmpty(), "no onCurrentIndexChanged() in the profile preview block");
    QVERIFY2(onTab.contains(QLatin1String("contentTabs.currentIndex")), qPrintable(onTab));
    QVERIFY2(onTab.contains(QLatin1String("profilePreviewImage.updatePreview()")),
             "showing the Dive Profile tab does not refresh its preview");
    // Leaving the tab drops a refresh that is still waiting in the debounce:
    // it would render with another tab current.
    QVERIFY2(onTab.contains(QLatin1String("profileUpdateTimer.stop()")),
             "a refresh pending in the debounce survives leaving the tab");
    // A change handler runs BEFORE the bindings derived from its source: the
    // pulse tick's `running` still holds the previous tab's value here.
    QVERIFY2(!onTab.contains(QLatin1String(".running")),
             "the tab handler reads a Timer's derived `running` instead of its inputs");
    // The SHAPE of the handler, not only its words: stop + return when the
    // tab is NOT the profile tab, refresh when the tick will not draw it.
    static const QRegularExpression leaving(QStringLiteral(
        "if \\(contentTabs\\.currentIndex !== 1\\) \\{\\s*profileUpdateTimer\\.stop\\(\\)\\s*return\\s*\\}"));
    QVERIFY2(onTab.contains(leaving), "the tab handler no longer stops + returns when LEAVING the profile tab");
    static const QRegularExpression arriving(QStringLiteral(
        "if \\(!pulsing\\)\\s*profilePreviewImage\\.updatePreview\\(\\)"));
    QVERIFY2(onTab.contains(arriving), "the tab handler no longer refreshes when the pulse tick will not");
}

// The same hole on the Dive Computer Overlay tab: OverlayCanvas skips every
// refresh while its tab is hidden (onCurrentTimeChanged tests tabActive), so
// it must refresh when the tab shows again — in Edit mode (the cell model)
// and in Render mode alike. Before, onTabActiveChanged only re-rendered when
// renderDirty was set, and the skipped refresh never set it: after a cursor
// move on another tab both modes kept showing the old time until the next
// move. A source pin of the handler; overlayCanvasRefreshesOnlyWhileShown
// runs the same rule on the real file.
void AppChromeTest::overlayCanvasCatchesUpWhenItsTabShows()
{
    bool readOk = false;
    QString code;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/OverlayCanvas.qml"), &readOk))
        code += line.code + QLatin1Char('\n');
    QVERIFY(readOk);

    // The hidden-tab guard is still there...
    const QString onTime = functionBody(code, QStringLiteral("onCurrentTimeChanged"));
    QVERIFY2(onTime.contains(QLatin1String("root.tabActive")),
             "the canvas refreshes on every cursor move again, also while its tab is hidden");
    // ...and showing the tab refreshes everything, whatever renderDirty says.
    const qsizetype at = code.indexOf(QLatin1String("onTabActiveChanged:"));
    QVERIFY2(at > 0, "no onTabActiveChanged handler in OverlayCanvas.qml");
    const qsizetype open = code.indexOf(QLatin1Char('{'), at);
    const qsizetype close = code.indexOf(QLatin1Char('}'), open);
    QVERIFY(open > at && close > open);
    const QString handler = code.mid(open, close - open + 1);
    QVERIFY2(handler.contains(QLatin1String("refreshAll()")), qPrintable(handler));
    QVERIFY2(!handler.contains(QLatin1String("renderDirty")),
             "the catch-up depends on renderDirty, which a skipped refresh never sets");
}

void AppChromeTest::mainToolbarFollowsTheMock()
{
    bool readOk = false;
    QString source;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/main.qml"), &readOk))
        source += line.code + QLatin1Char('\n');
    QVERIFY(readOk);
    const qsizetype start = source.indexOf(QLatin1String("header: ToolBar {"));
    QVERIFY(start > 0);
    const qsizetype end = source.indexOf(QLatin1String("SplitView {"), start);
    QVERIFY(end > start);
    const QString bar = source.mid(start, end - start);

    // Import | Export | separator | Undo Redo (icon-only) | dive name | wordmark.
    QCOMPARE(bar.count(QLatin1String("Wordmark {")), 1);
    QVERIFY2(bar.count(QLatin1String("ToolSeparator {")) >= 1, "no ToolSeparator in the toolbar");
    QCOMPARE(bar.count(QLatin1String("icon.name: \"edit-undo\"")), 1);
    QCOMPARE(bar.count(QLatin1String("icon.name: \"edit-redo\"")), 1);
    QVERIFY2(bar.count(QLatin1String("display: AbstractButton.IconOnly")) >= 2, "Undo / Redo are not icon-only");
    QVERIFY2(bar.lastIndexOf(QLatin1String("Wordmark {")) > bar.lastIndexOf(QLatin1String("Label {")),
             "the wordmark is not after the dive name");
    QVERIFY2(!source.contains(QLatin1String("editMenu")), "the Edit menu is back");
    // Shortcut text from the platform's key bindings, never a typed chord.
    static const QRegularExpression chord(QStringLiteral("\"[^\"]*\\b(Ctrl|Cmd|Meta|Alt|Shift)\\s*\\+"));
    QVERIFY2(!bar.contains(chord), "a hard-coded key chord in the toolbar");

    // The Import menu opens under its button and toggles with it.
    const qsizetype menu = bar.indexOf(QLatin1String("id: importMenu"));
    QVERIFY(menu > 0);
    const QString menuBlock = bar.mid(menu, bar.indexOf(QLatin1String("MenuItem"), menu) - menu);
    QVERIFY2(menuBlock.contains(QLatin1String("y: parent.height")), qPrintable(menuBlock));
    QVERIFY2(menuBlock.contains(QLatin1String("Popup.CloseOnPressOutsideParent")), qPrintable(menuBlock));

    // the button toggles the menu; Undo / Redo keep the export guard.
    QVERIFY2(bar.contains(QLatin1String("onClicked: importMenu.visible ? importMenu.close() : importMenu.open()")),
             "the Import button does not toggle its menu");
    static const QRegularExpression undoButton(QStringLiteral(
        "icon\\.name: \"edit-undo\"[^}]*enabled: undoManager\\.canUndo && !imageExporter\\.busy && !videoExporter\\.busy[^}]*"
        "onClicked: undoManager\\.undo\\(\\)"));
    static const QRegularExpression redoButton(QStringLiteral(
        "icon\\.name: \"edit-redo\"[^}]*enabled: undoManager\\.canRedo && !imageExporter\\.busy && !videoExporter\\.busy[^}]*"
        "onClicked: undoManager\\.redo\\(\\)"));
    QVERIFY2(bar.contains(undoButton), "the Undo button lost its export guard or its action");
    QVERIFY2(bar.contains(redoButton), "the Redo button lost its export guard or its action");
    // Icon-only buttons carry a name for assistive technology (the Edit
    // menu rows they replace were named).
    QVERIFY2(bar.contains(QLatin1String("Accessible.name: qsTr(\"Undo\")")), "the Undo button has no accessible name");
    QVERIFY2(bar.contains(QLatin1String("Accessible.name: qsTr(\"Redo\")")), "the Redo button has no accessible name");
    // The toast is hosted in the overlay, above modal dialogs.
    static const QRegularExpression toastHost(QStringLiteral("ToastNotification \\{[^}]*parent: Overlay\\.overlay"));
    QVERIFY2(source.contains(toastHost), "main.qml no longer hosts the toast in Overlay.overlay");

    // The window declares its minimum size (root-level lines, before the
    // first child).
    const QString root = source.left(start);
    // (minimumHeight gives way on a small screen: settings_chrome_test's
    // windowMinimumGivesWayOnASmallScreen evaluates it.)
    static const QRegularExpression minW(QStringLiteral("\\n    minimumWidth:\\s*960\\n"));
    static const QRegularExpression minH(QStringLiteral("\\n    minimumHeight:[^\\n]*\\b600\\b"));
    QVERIFY2(root.contains(minW), "the window declares no minimumWidth");
    QVERIFY2(root.contains(minH), "the window declares no minimumHeight");
    // It opens at 1280 x 720 (it opened at 1280 x 1024, taller than a
    // 1366 x 768 screen).
    static const QRegularExpression startW(QStringLiteral("\\n    width:\\s*1280\\n"));
    static const QRegularExpression startH(QStringLiteral("\\n    height:\\s*720\\n"));
    QVERIFY2(root.contains(startW), "the window does not open 1280 px wide");
    QVERIFY2(root.contains(startH), "the window does not open 720 px high");
}

// ── TimelineView.qml ─────────────────────────────────────────────────────

// The bar is 38 px (one source: barHeight, which main.qml's collapsed pane
// height reads too); the chart sits under it, 20 px in from each side, the
// status line under the chart; collapsing hides both.
void AppChromeTest::timelineBarAndCollapse()
{
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1000, 200));
    QVERIFY(view);
    QCOMPARE(view->property("barHeight").toInt(), 38);
    auto* bar = view->findChild<QQuickItem*>(QStringLiteral("timelineBar"));
    auto* chart = view->findChild<QQuickItem*>(QStringLiteral("timelineChart"));
    auto* status = view->findChild<QQuickItem*>(QStringLiteral("timelineStatus"));
    QVERIFY(bar && chart && status);
    QCOMPARE(bar->height(), 38.0);
    QCOMPARE(bar->y(), 0.0);
    // The bar's icon-only buttons are named for assistive technology by
    // their tooltip (source pin: Qt 6.8.3 offers no accessible interface
    // to query offscreen).
    bool timelineReadOk = false;
    QString timelineCode;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/TimelineView.qml"), &timelineReadOk))
        timelineCode += line.code + QLatin1Char('\n');
    QVERIFY(timelineReadOk);
    static const QRegularExpression namedButtons(
        QStringLiteral("component TimelineButton: ToolButton \\{[^}]*Accessible\\.name: ToolTip\\.text"));
    QVERIFY2(timelineCode.contains(namedButtons), "TimelineButton has no accessible name");
    QVERIFY(chart->isVisible() && status->isVisible());
    QCOMPARE(chart->y(), 38.0);
    QCOMPARE(chart->x(), 20.0);
    QCOMPARE(chart->width(), 1000.0 - 40.0);
    QCOMPARE(status->height(), 34.0);
    QCOMPARE(status->y(), chart->y() + chart->height());
    QCOMPARE(status->y() + status->height(), 200.0);

    view->setProperty("collapsed", true);
    settle();
    QVERIFY(!chart->isVisible());
    QVERIFY(!status->isVisible());
    QCOMPARE(bar->height(), 38.0);
    view->setProperty("collapsed", false);
    settle();
    QVERIFY(chart->isVisible() && status->isVisible());

    bool readOk = false;
    QString mainCode;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/main.qml"), &readOk))
        mainCode += line.code + QLatin1Char('\n');
    QVERIFY(readOk);
    static const QRegularExpression link(QStringLiteral("collapsedHeight:\\s*timelineView\\.barHeight\\b"));
    QVERIFY2(mainCode.contains(link),
             "main.qml's timelineArea.collapsedHeight does not read timelineView.barHeight");
}

// The readout is the m:ss Text of the bar: number face, clockPx, clockWeight,
// clockColor in every look; its dim "Time" caption shares its baseline.
void AppChromeTest::timelineClockUsesTheClockTokens()
{
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1000, 200));
    QVERIFY(view);
    auto* bar = view->findChild<QQuickItem*>(QStringLiteral("timelineBar"));
    QVERIFY(bar);
    static const QRegularExpression clockText(QStringLiteral("^\\d+:\\d\\d$"));
    QQuickItem* clock = nullptr;
    QQuickItem* caption = nullptr;
    int clocks = 0;
    for (QQuickItem* it : descendants(bar)) {
        if (!it->inherits("QQuickText"))
            continue;
        const QString text = it->property("text").toString();
        if (text.contains(clockText)) {
            clock = it;
            ++clocks;
        } else if (text == QLatin1String("Time")) {
            caption = it;
        }
    }
    QVERIFY2(clocks == 1, "the bar holds no lone m:ss readout");
    QVERIFY2(caption, "no \"Time\" caption in the bar");
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString tag = c.look + QLatin1Char('-') + c.scheme + QStringLiteral(": ");
        const QFont font = clock->property("font").value<QFont>();
        QVERIFY2(QFontInfo(font).family() == m_theme->property("numFamily").toString(),
                 qPrintable(tag + QFontInfo(font).family()));
        QCOMPARE(font.pixelSize(), m_theme->property("clockPx").toInt());
        QCOMPARE(int(font.weight()), m_theme->property("clockWeight").toInt());
        QCOMPARE(hex(clock->property("color")), hex(m_theme->property("clockColor")));
        QCOMPARE(hex(caption->property("color")), hex(m_theme->property("dim")));
        const qreal clockBaseline = clock->mapToScene(QPointF(0, clock->baselineOffset())).y();
        const qreal captionBaseline = caption->mapToScene(QPointF(0, caption->baselineOffset())).y();
        QVERIFY2(qAbs(clockBaseline - captionBaseline) < 0.5,
                 qPrintable(tag + QStringLiteral("baselines %1 / %2").arg(clockBaseline).arg(captionBaseline)));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // the readout follows the time.
    QObject* timeline = timelineOf(view.data());
    QVERIFY(timeline);
    timeline->setProperty("currentTime", 125.0);
    settle();
    QCOMPARE(clock->property("text").toString(), QStringLiteral("2:05"));

    // the sync hint: Theme.videoText, and it elides in a narrow bar
    // without moving the clock out of the bar.
    view->setProperty("videoSyncMode", true);
    settle();
    QQuickItem* hint = nullptr;
    for (QQuickItem* it : descendants(bar))
        if (it->inherits("QQuickText") && it->property("text").toString().contains(QLatin1String("cursor follows video")))
            hint = it;
    QVERIFY2(hint && hint->isVisible(), "no sync hint in sync mode");
    for (const char* scheme : { "dark", "light" }) {
        setLookAndScheme(QStringLiteral("unabara"), QLatin1String(scheme));
        QCOMPARE(hex(hint->property("color")), hex(m_theme->property("videoText")));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY2(!hint->property("truncated").toBool(), "the hint is cut in a 1000 px bar");
    view->setWidth(520);
    settle();
    QVERIFY2(hint->property("truncated").toBool(), "the hint does not elide in a 520 px bar");
    QVERIFY(clock->mapToScene(QPointF(clock->width(), 0)).x() <= 520.0);
}

// The status line is its own row under the chart (not an overlay on it),
// and its colours follow a theme switch at once: its `text` is a binding
// over the data and the tokens, not a string built on a time change.
void AppChromeTest::timelineStatusRowFollowsTheTheme()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 200));
    QVERIFY(view);
    QObject* timeline = timelineOf(view.data());
    QVERIFY(timeline);
    timeline->setProperty("currentTime", 2000.0); // in the deco third
    settle();
    auto* text = view->findChild<QQuickItem*>(QStringLiteral("timelineStatusText"));
    auto* chart = view->findChild<QQuickItem*>(QStringLiteral("timelineChart"));
    QVERIFY(text && chart);
    QVERIFY2(text->mapToScene(QPointF(0, 0)).y() >= chart->mapToScene(QPointF(0, chart->height())).y(),
             "the status line overlaps the chart");

    const auto check = [&](const QString& tag) {
        const QString s = text->property("text").toString();
        for (const char* token : { "dim", "text", "warnText" })
            if (!s.contains(hex(m_theme->property(token)), Qt::CaseInsensitive))
                return tag + QStringLiteral(": no Theme.%1 (%2) in %3").arg(QLatin1String(token),
                                                                             hex(m_theme->property(token)), s);
        // labels in dim, values in text, DECO in warnText.
        const QString depth = QStringLiteral("<font color=\"%1\">Depth</font> <font color=\"%2\">")
                                  .arg(hex(m_theme->property("dim")), hex(m_theme->property("text")));
        if (!s.contains(depth, Qt::CaseInsensitive))
            return tag + QStringLiteral(": no %1 in %2").arg(depth, s);
        const QString deco = QStringLiteral("<font color=\"%1\">DECO</font>").arg(hex(m_theme->property("warnText")));
        if (!s.contains(deco, Qt::CaseInsensitive))
            return tag + QStringLiteral(": no %1 in %2").arg(deco, s);
        if (text->property("textFormat").toInt() != 4 /* Text.StyledText */)
            return tag + QStringLiteral(": the status text is not StyledText");
        if (QFontInfo(text->property("font").value<QFont>()).family() != m_theme->property("numFamily").toString())
            return tag + QStringLiteral(": the status text is not in the number face");
        // Body size: below it the number face's zero reads as an eight.
        if (text->property("font").value<QFont>().pixelSize() != m_theme->property("uiPx").toInt())
            return tag + QStringLiteral(": the status text is not at the body size");
        for (const char* part : { "Depth", "Temp", "TTS", "DECO", "CNS", "Tank 1", " m<", " bar<" })
            if (!s.contains(QLatin1String(part)))
                return tag + QStringLiteral(": no \"%1\" in %2").arg(QLatin1String(part), s);
        return QString();
    };
    QString failure = check(QStringLiteral("unabara-dark"));
    QVERIFY2(failure.isEmpty(), qPrintable(failure));
    const QString dark = text->property("text").toString();
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("light"));
    failure = check(QStringLiteral("unabara-light"));
    QVERIFY2(failure.isEmpty(), qPrintable(failure));
    QVERIFY2(text->property("text").toString() != dark, "the status line kept its colours over a scheme switch");
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("light"));
    failure = check(QStringLiteral("neutral-light"));
    QVERIFY2(failure.isEmpty(), qPrintable(failure));
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
}

// The time labels run along the chart's bottom edge, and the depth curve
// reaches the maximum depth by definition: depths are therefore plotted
// above a label strip, so the curve never runs through the labels. Counted
// on the painted pixels: none in the curve's colour in the strip, plenty
// above it (so "none" is not an empty canvas).
void AppChromeTest::timelineCurveStaysOutOfTheTimeLabelStrip()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
    QVERIFY(canvas);
    view->setProperty("currentTime", 1700.0);   // the cursor, in the water above the diver
    QSignalSpy painted(canvas, SIGNAL(painted()));
    QVERIFY(QMetaObject::invokeMethod(canvas, "requestPaint"));
    QVERIFY2(painted.wait(2000), "the Canvas never emitted painted()");

    const QSharedPointer<QQuickItemGrabResult> grab = canvas->grabToImage();
    QVERIFY(grab);
    QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
    QVERIFY(ready.wait(3000));
    const QImage image = grab->image().convertToFormat(QImage::Format_ARGB32);
    QVERIFY(image.height() > 60);

    const QColor curve = m_theme->property("accent").value<QColor>();
    const auto isCurve = [&](QRgb px) {
        return qAbs(qRed(px) - curve.red()) <= 24 && qAbs(qGreen(px) - curve.green()) <= 24
               && qAbs(qBlue(px) - curve.blue()) <= 24;
    };
    const int stripRows = 12;   // inside TimelineView's 14 px label strip
    int inStrip = 0;
    int above = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (isCurve(line[x]))
                (y >= image.height() - stripRows ? inStrip : above) += 1;
        }
    }
    QVERIFY2(above > 500, qPrintable(QStringLiteral("no depth curve found in the grab (%1 px)").arg(above)));
    // the area is filled surface-to-curve: at t = 1620 s (45 % of the
    // width, off the grid columns) the diver is at ~25 of 35 m, so 30 % of
    // the plot height is water above the diver (tinted) and 92 % is below
    // (the plain ground). Rows off the 20 % grid rows.
    const QColor ground = m_theme->property("sunken").value<QColor>();
    const int plotH = image.height() - 14;
    const int col = qRound(image.width() * 0.45) + 3;
    const auto isGround = [&](QRgb px) {
        return qAbs(qRed(px) - ground.red()) <= 3 && qAbs(qGreen(px) - ground.green()) <= 3
               && qAbs(qBlue(px) - ground.blue()) <= 3;
    };
    QVERIFY2(!isGround(image.pixel(col, qRound(plotH * 0.30))), "the water above the diver is not tinted");
    QVERIFY2(isGround(image.pixel(col, qRound(plotH * 0.92))), "the area under the curve is tinted");
    QVERIFY2(inStrip == 0, qPrintable(QStringLiteral("%1 curve pixels in the time-label strip").arg(inStrip)));

    // The time cursor (chunk 8): 2 px of Theme.bad with a 1 px Theme.sunken
    // edge on each side, so it reads over any zone painted under it (over
    // the default deco zone the red alone was 1.54-2.86:1); bad vs sunken
    // is >= 3:1 in every palette. Found on a row of the tinted water.
    {
        const QColor bad = m_theme->property("bad").value<QColor>();
        const int row = qRound(plotH * 0.30) + 1;
        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(row));
        int first = -1, last = -1;
        for (int x = 0; x < image.width(); ++x)
            if (QColor(line[x]) == bad) {
                if (first < 0)
                    first = x;
                last = x;
            }
        QVERIFY2(first > 2 && last == first + 1, qPrintable(QStringLiteral("cursor columns %1..%2").arg(first).arg(last)));
        QVERIFY2(isGround(line[first - 1]) && isGround(line[last + 1]),
                 qPrintable(QStringLiteral("cursor edges %1 | %2, want the chart ground %3")
                                .arg(QColor(line[first - 1]).name(), QColor(line[last + 1]).name(), ground.name())));
        QVERIFY2(!isGround(line[first - 2]) && !isGround(line[last + 2]), "the edge is wider than 1 px");
    }

    // The axis labels (chunk 8) are in Theme.text: in dim the depth labels
    // on the area under the curve were 3.98-4.10:1 at 10 px, lower under a
    // clip band. In the depth column (left) and the time strip, the
    // strongest pixel against the chart ground (a label's core: 10 px text
    // is antialiased, its exact colour depends on the rasteriser) must be
    // nearer the text colour than dim.
    {
        const QColor text = m_theme->property("text").value<QColor>();
        const QColor dim = m_theme->property("dim").value<QColor>();
        const auto dist2 = [](const QColor& a, const QColor& b) {
            const int dr = a.red() - b.red(), dg = a.green() - b.green(), db = a.blue() - b.blue();
            return dr * dr + dg * dg + db * db;
        };
        const QRect depthColumn(2, 0, 30, plotH);
        const QRect timeStrip(0, image.height() - 13, image.width(), 13);
        for (const QRect& r : { depthColumn, timeStrip }) {
            QColor strongest = ground;
            for (int y = r.top(); y <= r.bottom(); ++y)
                for (int x = r.left(); x <= r.right(); ++x) {
                    const QColor c = image.pixelColor(x, y);
                    if (contrastRatio(c, ground) > contrastRatio(strongest, ground))
                        strongest = c;
                }
            QVERIFY2(dist2(strongest, text) < dist2(strongest, dim),
                     qPrintable(QStringLiteral("labels at %1,%2: strongest ink %3 is nearer dim %4 than text %5")
                                    .arg(r.x()).arg(r.y()).arg(strongest.name(), dim.name(), text.name())));
        }
    }
}

// A log whose samples are all at 0 m (a bench test, a surface interval) has
// maxDepth 0: the depth-grid step is then 0, and a loop stepping by it never
// ended — the window froze. The grid loop is counted now, so the paint must
// simply return. (A loop that steps by depthStep again would hang this slot
// and allocate until the ctest TIMEOUT.)
void AppChromeTest::timelinePaintsADiveThatNeverLeavesTheSurface()
{
    DiveData surface;
    for (int t = 0; t <= 600; t += 10)
        surface.addDataPoint(DiveDataPoint(t, 0.0, 15.0, 99.0, 0.0, 21.0, 0.0));
    QCOMPARE(surface.maxDepth(), 0.0);
    m_mainWindow.setDive(&surface);
    {
        QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
        QVERIFY(view);
        auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
        QVERIFY(canvas);
        QQmlExpression data(qmlContext(canvas), canvas, QStringLiteral("timelineData.length"));
        QVERIFY2(data.evaluate().toInt() > 10, "the canvas has no data to paint");
        QSignalSpy painted(canvas, SIGNAL(painted()));
        QVERIFY(QMetaObject::invokeMethod(canvas, "requestPaint"));
        QVERIFY2(painted.wait(3000), "the Canvas never finished painting a 0 m dive");
        // The status row still reads the sample.
        auto* text = view->findChild<QQuickItem*>(QStringLiteral("timelineStatusText"));
        QVERIFY(text);
        QVERIFY(text->property("text").toString().contains(QLatin1String("Depth")));
    }
    m_mainWindow.setDive(m_dive);
    settle();
}

// The Canvas repaints on EVERY look or scheme switch, including the
// look-only ones (deepblue -> neutral in light keeps the ground and changes
// every other ink; unabara <-> deepblue share a palette and repaint the
// same picture). Five clips (active, inactive, disabled, partly
// outside the dive, fully outside = stacked) make every band branch of the
// paint code run under noQtWarningsDuringRun.
void AppChromeTest::timelineCanvasRepaintsOnEverySwitch()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    VideoClip* active = addClip(QStringLiteral("clip_active.mp4"));
    VideoClip* inactive = addClip(QStringLiteral("clip_inactive.mp4"));
    VideoClip* disabled = addClip(QStringLiteral("clip_disabled.mp4"));
    VideoClip* outside = addClip(QStringLiteral("clip_outside.mp4"));
    VideoClip* straddling = addClip(QStringLiteral("clip_straddling.mp4"));
    QVERIFY(active && inactive && disabled && outside && straddling);
    straddling->setSyncOffset(3300);   // 600 s long on a 3600 s dive: partly outside
    active->setSyncOffset(900);
    inactive->setSyncOffset(2400);
    disabled->setSyncOffset(1700);
    disabled->setEnabled(false);
    outside->setSyncOffset(-5000);
    m_clips->setActiveIndex(m_clips->indexOfPath(active->path()));
    settle();

    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
    QVERIFY(canvas);
    // The Canvas paints at all here (offscreen, software scene graph).
    QSignalSpy painted(canvas, SIGNAL(painted()));
    QVERIFY(QMetaObject::invokeMethod(canvas, "requestPaint"));
    QVERIFY2(painted.wait(2000), "the Canvas never emitted painted()");
    const auto eval = [&](const char* expression) {
        QQmlExpression e(qmlContext(canvas), canvas, QString::fromLatin1(expression));
        return e.evaluate();
    };
    QVERIFY2(eval("timelineData.length").toInt() > 50, "the canvas has no dive data to paint");
    QCOMPARE(eval("clipBands.length").toInt(), 5);
    QCOMPARE(eval("clipBands.filter(function(b) { return b.stacked }).length").toInt(), 1);
    QCOMPARE(eval("clipBands.filter(function(b) { return b.outOfDive && !b.stacked }).length").toInt(), 1);
    QCOMPARE(eval("clipBands.filter(function(b) { return !b.enabled }).length").toInt(), 1);

    struct Step {
        const char* look;
        const char* scheme;
    };
    const Step steps[] = {
        { "deepblue", "dark" },  // look only: same palette, the face changes
        { "unabara", "dark" },   // look only
        { "unabara", "light" },  // scheme
        { "deepblue", "light" }, // look only
        { "neutral", "light" },  // look only: ground and text family unchanged
        { "neutral", "dark" },   // scheme
        { "deepblue", "dark" },  // look and palette
        { "unabara", "light" },  // both
    };
    QStringList stale;
    for (const Step& s : steps) {
        painted.clear();
        setLookAndScheme(QLatin1String(s.look), QLatin1String(s.scheme));
        if (painted.isEmpty())
            painted.wait(1000);
        if (painted.isEmpty())
            stale << QStringLiteral("%1-%2").arg(QLatin1String(s.look), QLatin1String(s.scheme));
    }
    QVERIFY2(stale.isEmpty(), qPrintable(QStringLiteral("no repaint after the switch to: ") + stale.join(QStringLiteral(", "))));
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
}

// A horizontal notch (angleDelta.y == 0: tilt wheel, Alt+wheel) over the
// chart is not a zoom request; a vertical one is. Every notch is counted on
// the chart's MouseArea: an undelivered event would prove nothing.
void AppChromeTest::timelineHorizontalWheelDoesNotZoom()
{
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
    QVERIFY(canvas);
    QQuickItem* area = nullptr;
    for (QQuickItem* it : descendants(canvas))
        if (it->inherits("QQuickMouseArea"))
            area = it;
    QVERIFY(area);
    QObject* timeline = timelineOf(view.data());
    QVERIFY(timeline);
    QVERIFY(QMetaObject::invokeMethod(timeline, "resetZoom"));
    settle();
    const auto range = [timeline] {
        return QPair<double, double>(timeline->property("startTime").toDouble(), timeline->property("endTime").toDouble());
    };

    WheelCounter counter;
    area->installEventFilter(&counter);
    // First a vertical notch IN: it must zoom (and leaves the view zoomed,
    // so a horizontal notch mistaken for "zoom out" would show).
    const auto full = range();
    sendWheelAt(sceneCenter(canvas), QPoint(0, 120));
    QCOMPARE(counter.count, 1);
    const auto zoomed = range();
    QVERIFY2(zoomed != full, "a vertical notch did not zoom");
    for (const QPoint& angle : { QPoint(120, 0), QPoint(-120, 0) }) {
        sendWheelAt(sceneCenter(canvas), angle);
        QVERIFY2(range() == zoomed, qPrintable(QStringLiteral("a horizontal notch (%1) changed the view range")
                                                   .arg(angle.x())));
    }
    QCOMPARE(counter.count, 3);
    area->removeEventFilter(&counter);
    QVERIFY(QMetaObject::invokeMethod(timeline, "resetZoom"));
}

// A clean click on an inactive clip band activates its clip: the clip every
// Video Inspector field edits. The chart's MouseArea takes no focus by
// itself, so it must take it BEFORE the switch (see video_chrome_test's
// cardClickCommitsAHalfTypedFieldToItsClip): a field that still has the
// focus when the active clip changes commits its half-typed text, at its
// next focus loss, to the wrong clip.
void AppChromeTest::timelineBandClickTakesTheFocusFirst()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    // Two clips of this slot's own (earlier slots may have left theirs).
    VideoClip* first = addClip(QStringLiteral("focus_first.mp4"));
    VideoClip* second = addClip(QStringLiteral("focus_second.mp4"));
    QVERIFY(first && second);
    first->setSyncOffset(300);
    second->setSyncOffset(2700);
    m_clips->setActiveIndex(m_clips->indexOfPath(first->path()));
    settle();

    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
    QVERIFY(canvas);
    QQuickItem* area = nullptr;
    for (QQuickItem* it : descendants(canvas))
        if (it->inherits("QQuickMouseArea"))
            area = it;
    QVERIFY(area);
    QScopedPointer<QObject> fieldObject(create("import QtQuick\nimport QtQuick.Controls\nTextField { y: 300; width: 120 }\n"));
    auto* field = qobject_cast<QQuickItem*>(fieldObject.data());
    QVERIFY(field);
    settle();

    // A chart x that lies on an inactive band and off the active one, and
    // the clip the press handler will pick there (the topmost inactive band).
    QQmlExpression pick(qmlContext(canvas), canvas, QStringLiteral(
        "(function() {"
        "  var bands = bandRangesPx(), active = null, i, x;"
        "  for (i = 0; i < bands.length; i++) if (bands[i].active) active = bands[i];"
        "  for (x = 2; x < width - 2; x++) {"
        "    if (active && x >= active.startX && x <= active.endX) continue;"
        "    for (i = bands.length - 1; i >= 0; i--)"
        "      if (!bands[i].active && x >= bands[i].startX + 1 && x <= bands[i].endX - 1)"
        "        return x + \":\" + bands[i].index;"
        "  }"
        "  return \"\";"
        "})()"));
    const QStringList picked = pick.evaluate().toString().split(QLatin1Char(':'));
    QVERIFY2(picked.size() == 2, "no inactive band to click on the chart");
    const int expected = picked.at(1).toInt();
    QVERIFY(expected != m_clips->activeIndex());

    field->forceActiveFocus();
    QTRY_VERIFY(field->hasActiveFocus());
    int switches = 0;
    bool focusAtSwitch = false;
    const QMetaObject::Connection watch = connect(m_clips, &ClipListModel::activeIndexChanged, this, [&] {
        ++switches;
        focusAtSwitch = field->hasActiveFocus();
    });
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier,
                      area->mapToScene(QPointF(picked.at(0).toDouble(), area->height() / 2)).toPoint());
    disconnect(watch);
    QCOMPARE(m_clips->activeIndex(), expected);
    QCOMPARE(switches, 1);
    QVERIFY2(!focusAtSwitch, "the field still had the keyboard focus when the band click switched the active clip");
    QVERIFY(!field->hasActiveFocus());

    view.reset();
    m_clips->removeClip(m_clips->indexOfPath(second->path()));
    m_clips->removeClip(m_clips->indexOfPath(first->path()));
    settle();
}

// Pass E6: a number typed into Video Offset is never silently turned into
// ANOTHER number. Out of range it is clamped to the nearest limit, as the
// PercentFields do. The box's validator was bounded by from / to, and Qt's
// IntValidator rejects the KEYSTROKE that makes a negative number longer
// than the bottom's digits: "-18001" stopped at "-1800" and committed that.
void AppChromeTest::timelineVideoOffsetClampsATypedNumber()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    VideoClip* clip = addClip(QStringLiteral("offset_typed.mp4"));
    QVERIFY(clip);
    m_clips->setActiveIndex(m_clips->indexOfPath(clip->path()));
    clip->setSyncOffset(0);
    settle();
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    QQuickItem* box = firstOfClass(view.data(), "QQuickSpinBox");
    QVERIFY(box && box->isVisible());
    auto* field = box->property("contentItem").value<QQuickItem*>();
    QVERIFY(field);
    struct Typed {
        const char* text;
        double want;
    };
    const Typed typed[] = { { "-18001", -18000 }, { "-1800", -1800 }, { "20000", 18000 }, { "18000", 18000 },
                            { "-99999", -18000 }, { "123", 123 }, { "99999999999", 18000 } };
    QStringList problems;
    for (const Typed& t : typed) {
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(field).toPoint());
        QTRY_VERIFY(field->hasActiveFocus());
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray(t.text))
            QTest::keyClick(m_window, c);
        const QString shown = field->property("text").toString();
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        // What the field SHOWS, read as a number in the machine's locale
        // (the box writes it in that locale: not always an ASCII minus).
        bool isNumber = false;
        const int shownValue = QLocale().toInt(field->property("text").toString(), &isNumber);
        if (clip->syncOffset() != t.want || !isNumber || shownValue != t.want)
            problems << QStringLiteral("typed %1 (the field took \"%2\"): offset %3, shows \"%4\"; want %5")
                            .arg(QLatin1String(t.text), shown).arg(clip->syncOffset())
                            .arg(field->property("text").toString()).arg(t.want);
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("\n"))));
    view.reset();
    m_clips->removeClip(m_clips->indexOfPath(clip->path()));
    settle();
}

// Pass E7: every value of the timeline that HAS a unit system follows
// config.unitSystem, at once (no cursor move needed): the readout's depth,
// temperature and tank pressures, and the depth axis (the Canvas
// repaints). Those texts come from C++ (Timeline's invokables over Units):
// no m, ft, °C, °F, bar or psi is written in the QML. (Minutes and percent
// have one form; the QML still writes them.)
void AppChromeTest::timelineFollowsTheUnitSystem()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    const auto metricAgain = qScopeGuard([this] { m_config.setProperty("unitSystem", 0); settle(); });
    {
        bool ok = false;
        const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/TimelineView.qml"), &ok);
        QVERIFY(ok);
        for (const QString& unit : { QStringLiteral("\" m\""), QStringLiteral("\u00B0C"), QStringLiteral("\u00B0F"),
                                     QStringLiteral("\" bar\""), QStringLiteral("\" ft\""), QStringLiteral("\" psi\"") })
            QVERIFY2(!code.contains(unit), qPrintable(QStringLiteral("TimelineView.qml still writes %1 itself").arg(unit)));
    }
    QScopedPointer<QQuickItem> view(loadAppFile(QStringLiteral("TimelineView.qml"), 1200, 220));
    QVERIFY(view);
    timelineOf(view.data())->setProperty("currentTime", 2000.0);
    settle();
    auto* text = view->findChild<QQuickItem*>(QStringLiteral("timelineStatusText"));
    auto* canvas = view->findChild<QQuickItem*>(QStringLiteral("timelineCanvas"));
    QVERIFY(text && canvas);
    const auto shows = [&](const QStringList& want, const QStringList& not_) {
        const QString s = text->property("text").toString();
        QStringList wrong;
        for (const QString& w : want)
            if (!s.contains(w))
                wrong << QStringLiteral("no \"%1\"").arg(w);
        for (const QString& n : not_)
            if (s.contains(n))
                wrong << QStringLiteral("\"%1\"").arg(n);
        return wrong.isEmpty() ? QString() : wrong.join(QStringLiteral(", ")) + QStringLiteral(" in ") + s;
    };
    const QStringList metric = { QStringLiteral(" m<"), QStringLiteral(" \u00B0C<"), QStringLiteral(" bar<") };
    const QStringList imperial = { QStringLiteral(" ft<"), QStringLiteral(" \u00B0F<"), QStringLiteral(" psi<") };
    QString wrong = shows(metric, imperial);
    QVERIFY2(wrong.isEmpty(), qPrintable(QStringLiteral("metric: ") + wrong));
    for (int system : { 1, 0 }) {
        QSignalSpy painted(canvas, SIGNAL(painted()));
        m_config.setProperty("unitSystem", system);
        settle();
        wrong = system == 1 ? shows(imperial, metric) : shows(metric, imperial);
        QVERIFY2(wrong.isEmpty(), qPrintable(QStringLiteral("unit system %1: ").arg(system) + wrong));
        if (painted.isEmpty())
            painted.wait(1000);
        QVERIFY2(!painted.isEmpty(), qPrintable(QStringLiteral("no repaint of the depth axis on the switch to unit system %1").arg(system)));
    }
}

// ── ToastNotification.qml ────────────────────────────────────────────────

// The toast lives in the overlay, above any modal dialog. A click on either
// of its buttons must not take keyboard focus: not from a field the user is
// typing in, not out of an open modal dialog (whose Escape must still work).
void AppChromeTest::toastButtonsNeverTakeFocus()
{
    // Hosted as main.qml hosts it: parented to Overlay.overlay, z 1000.
    QQmlComponent component(m_engine);
    component.setData(R"(import QtQuick
import QtQuick.Controls
Item {
    id: scene
    anchors.fill: parent
    z: 1000
    property alias field: field
    property alias dialog: dialog
    property alias toast: toast
    property int actions: 0
    function showToast(withAction) {
        toast.show("Focus probe", withAction
                   ? { duration: 60000, actionText: "Open folder", onAction: function() { scene.actions++ } }
                   : { duration: 60000 })
    }
    TextField { id: field; x: 40; y: 40; width: 200 }
    Dialog {
        id: dialog
        modal: true
        focus: true
        title: "Modal"
        x: 200; y: 120; width: 320; height: 180
        standardButtons: Dialog.Close
    }
    ToastNotification { id: toast; parent: Overlay.overlay; anchors.fill: parent; z: 1000 }
}
)", QUrl::fromLocalFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(QStringLiteral("app_chrome_test_toast_scene.qml"))));
    QObject* object = component.beginCreate(m_engine->rootContext());
    QVERIFY2(object, qPrintable(component.errorString()));
    auto* sceneItem = qobject_cast<QQuickItem*>(object);
    sceneItem->setParentItem(m_window->contentItem());
    component.completeCreate();
    QScopedPointer<QQuickItem> scene(sceneItem);
    settle();
    auto* field = scene->property("field").value<QQuickItem*>();
    QObject* dialog = scene->property("dialog").value<QObject*>();
    auto* toast = scene->property("toast").value<QQuickItem*>();
    QVERIFY(field && dialog && toast);
    QVERIFY2(toast->parentItem() && toast->parentItem()->inherits("QQuickOverlay"), "the toast is not in the overlay");
    auto* box = toast->findChild<QQuickItem*>(QStringLiteral("toastBox"));
    auto* close = toast->findChild<QQuickItem*>(QStringLiteral("toastClose"));
    auto* action = toast->findChild<QQuickItem*>(QStringLiteral("toastAction"));
    QVERIFY(box && close && action);
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const auto click = [&](QQuickItem* it) { QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(it).toPoint()); settle(); };
    const auto show = [&](bool withAction) {
        QMetaObject::invokeMethod(scene.data(), "showToast", Q_ARG(QVariant, withAction));
        settle();
    };

    // 1. A field has focus: neither button takes it.
    field->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QVERIFY(field->hasActiveFocus());
    show(false);
    QVERIFY(box->isVisible());
    click(close);
    QVERIFY2(!box->isVisible(), "the click did not reach the close button");
    QVERIFY2(field->hasActiveFocus(), "the close button took the focus from the field");
    show(true);
    QVERIFY(action->isVisible());
    click(action);
    QCOMPARE(scene->property("actions").toInt(), 1);
    QVERIFY2(!box->isVisible(), "the action did not dismiss the toast");
    QVERIFY2(field->hasActiveFocus(), "the action button took the focus from the field");

    // 2. A modal dialog is open: a click on the toast leaves it the focus,
    // and Escape still closes it.
    QMetaObject::invokeMethod(dialog, "open");
    QTRY_VERIFY(dialog->property("opened").toBool());
    QTRY_VERIFY(dialog->property("activeFocus").toBool());
    show(false);
    click(close);
    QVERIFY2(!box->isVisible(), "the click over the modal dialog did not reach the close button");
    QVERIFY(dialog->property("opened").toBool());
    QVERIFY2(dialog->property("activeFocus").toBool(), "the close button took the focus out of the modal dialog");
    show(true);
    click(action);
    QCOMPARE(scene->property("actions").toInt(), 2);
    QVERIFY(dialog->property("opened").toBool());
    QVERIFY2(dialog->property("activeFocus").toBool(), "the action button took the focus out of the modal dialog");
    QTest::keyClick(m_window, Qt::Key_Escape);
    QTRY_VERIFY2(!dialog->property("visible").toBool(), "Escape no longer closes the modal dialog");
    settle();
}

// Panel ground, Theme.dim edge, Theme.radius corners, opaque; at most 640 px
// wide (a long message wraps); a long token with no space breaks instead of
// running under the buttons.
void AppChromeTest::toastFollowsTheTheme()
{
    QScopedPointer<QQuickItem> toast(loadAppFile(QStringLiteral("ToastNotification.qml"), 1400, 600));
    QVERIFY(toast);
    auto* box = toast->findChild<QQuickItem*>(QStringLiteral("toastBox"));
    auto* label = toast->findChild<QQuickItem*>(QStringLiteral("toastText"));
    auto* action = toast->findChild<QQuickItem*>(QStringLiteral("toastAction"));
    auto* close = toast->findChild<QQuickItem*>(QStringLiteral("toastClose"));
    QVERIFY(box && label && action && close);
    QVERIFY2(close->property("text").toString().isEmpty(), "the close button still draws a text glyph");
    QCOMPARE(QQmlProperty::read(close, QStringLiteral("icon.name")).toString(), QStringLiteral("close"));
    const auto show = [&](const QString& text) {
        QVariantMap opts;
        opts.insert(QStringLiteral("duration"), 60000);
        opts.insert(QStringLiteral("actionText"), QStringLiteral("Open folder"));
        QVERIFY(QMetaObject::invokeMethod(toast.data(), "show", Q_ARG(QVariant, text), Q_ARG(QVariant, opts)));
        settle();
    };
    const auto dismiss = [&] { QMetaObject::invokeMethod(toast.data(), "dismiss"); settle(); };

    show(QStringLiteral("Video imported"));
    QVERIFY(box->isVisible());
    QTRY_COMPARE(box->opacity(), 1.0);
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString tag = c.look + QLatin1Char('-') + c.scheme;
        QVERIFY2(hex(box->property("color")) == hex(m_theme->property("panel")), qPrintable(tag));
        QObject* border = box->property("border").value<QObject*>();
        QVERIFY(border);
        QVERIFY2(hex(border->property("color")) == hex(m_theme->property("dim")), qPrintable(tag));
        QCOMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(box->property("radius").toReal(), m_theme->property("radius").toReal());
        QCOMPARE(hex(label->property("color")), hex(m_theme->property("text")));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    dismiss();

    // 300 characters with spaces: capped at 640 px, two lines or more.
    QString longText;
    while (longText.size() < 300)
        longText += QStringLiteral("The export finished and the file was written. ");
    show(longText.left(300));
    QVERIFY2(box->width() <= 640.0, qPrintable(QString::number(box->width())));
    QVERIFY2(label->property("lineCount").toInt() >= 2, "a long message does not wrap");
    dismiss();

    // in a 400 px host the box keeps 24 px each side.
    toast->setWidth(400);
    show(longText.left(300));
    QVERIFY2(box->width() <= 400.0 - 48.0, qPrintable(QString::number(box->width())));
    dismiss();
    toast->setWidth(1400);
    settle();

    // 120 characters and no space: broken, never under the action button.
    show(QStringLiteral("GX") + QString(118, QLatin1Char('0')));
    QVERIFY(box->width() <= 640.0);
    const qreal contentWidth = label->property("contentWidth").toReal();
    QVERIFY2(contentWidth <= label->width() + 0.5,
             qPrintable(QStringLiteral("the text is %1 px wide in a %2 px label").arg(contentWidth).arg(label->width())));
    QVERIFY(label->mapToScene(QPointF(label->width(), 0)).x() <= action->mapToScene(QPointF(0, 0)).x());
    QVERIFY(label->property("lineCount").toInt() >= 2);
    dismiss();
}

// VideoSyncPlayer.qml needs the whole app to load, so it is pinned at the
// source: updateCursor() computes the cursor time from its sources.
void AppChromeTest::videoSyncPlayerCursorReadsTheSources()
{
    // The check itself bites (the pre-fix line).
    QVERIFY(updateCursorReadsDerivedTime(QStringLiteral(
        "function updateCursor() {\n    if (tabActive)\n        root.cursorTimeRequested(exactDiveTime)\n}\n")));
    QVERIFY(!updateCursorReadsDerivedTime(QStringLiteral(
        "function updateCursor() { root.cursorTimeRequested(p / 1000.0 + o) }\nreadonly property real exactDiveTime: 0\n")));

    bool ok = false;
    const QList<SourceLine> lines = readSource(QStringLiteral(APP_QML_DIR "/VideoSyncPlayer.qml"), &ok);
    QVERIFY(ok);
    QString code;
    for (const SourceLine& line : lines)
        code += line.code + QLatin1Char('\n');
    QVERIFY2(!functionBody(code, QStringLiteral("updateCursor")).isEmpty(), "no updateCursor() in VideoSyncPlayer.qml");
    QVERIFY2(!updateCursorReadsDerivedTime(code),
             "VideoSyncPlayer.qml's updateCursor() reads exactDiveTime: compute it from the position and the offset");
    QVERIFY2(!functionBody(code, QStringLiteral("pushDepthSample")).isEmpty(), "no pushDepthSample() in VideoSyncPlayer.qml");
    QVERIFY2(!pushDepthSampleReadsDerivedTime(code),
             "VideoSyncPlayer.qml's pushDepthSample() reads a derived time binding: compute from the player position");

    // SyncSection.qml: the functions onDiveChanged runs read root.dive,
    // not the derived diveAvailable.
    const QList<SourceLine> syncLines = readSource(QStringLiteral(APP_QML_DIR "/SyncSection.qml"), &ok);
    QVERIFY(ok);
    QString sync;
    for (const SourceLine& line : syncLines)
        sync += line.code + QLatin1Char('\n');
    static const QRegularExpression derivedDive(QStringLiteral("\\bdiveAvailable\\b"));
    for (const char* fn : { "unsyncedClips", "profileApplicableClips", "refreshBulkCounts" }) {
        const QString body = functionBody(sync, QLatin1String(fn));
        QVERIFY2(!body.isEmpty(), fn);
        QVERIFY2(!body.contains(derivedDive), fn);
    }
}

// ── chunk 5: the frames of tabs 0 and 1 ─────────────────────────

namespace {

// The heading role of chunk 5 per look, as literals (Theme.qml must agree).
struct HeadRole {
    const char* family;
    int titlePx;
    int sectionPx;
    int weight;
    bool caps;
    double spacing;
    bool sectionAccent;
};
HeadRole headRoleFor(const QString& look)
{
    if (look == QLatin1String("unabara"))
        return { "Orbitron", 12, 11, 600, true, 1.1, true };
    return { "DejaVu Sans", 13, 12, 700, false, 0.0, false };
}

// A QML stand-in for the OverlayGenerator members OverlayCanvas and
// InteractiveOverlayPreview read (properties, NOTIFY signals, invokables).
const char kGeneratorStub[] = R"QML(QtObject {
        property bool showDepth: true; property bool showTemperature: true; property bool showTime: true
        property bool showGas: false; property bool showCNS: false; property bool showMeanDepth: false
        property bool showMaxDepth: false; property bool showNDL: true; property bool showTTS: false
        property bool showStopDepth: false; property bool showStopTime: false
        property bool showPO2Cell1: false; property bool showPO2Cell2: false; property bool showPO2Cell3: false
        property bool showCompositePO2: false; property bool showCircuitMode: false; property bool showPressure: true
        property string selectedCellId: ""
        property bool snapToGrid: true; property int gridSpacing: 10; property bool showGrid: false
        property string templatePath: ""; property int templateWidth: 640; property int templateHeight: 120
        property font font: Qt.font({ pointSize: 12 })
        property color labelColor: "#ffffff"; property color valueColor: "#ffffff"
        property bool showLabel: true
        property real backgroundOpacity: 1.0
        signal cellsChanged(); signal cellLayoutChanged(); signal templateChanged(); signal shadowChanged()
        function cellCount() { return 1 }
        function initializeDefaultCellLayout(d) {}
        function adjustTankCellVisibility(d) {}
        function setCellTypeVisible(id, v) {}
        function setPressureCellsVisible(v, d) {}
        property string hitId: ""
        function cellIdAt(d, t, p) { return hitId }
        function setCellPosition(id, p) {}
        function setCellGeometry(id, p, s) {}
    })QML";

} // namespace

// CollapsibleSection's header (approved mock, .sec-h): a 32 px band on the
// window ground, a chevron and the title in the heading role at sectionPx,
// both in Theme.sectionHead (the accent in the Unabara look only), the
// panel colour under the mouse; one 1 px rule under each section, so three
// stacked collapsed sections paint bg x32 / border x1 three times. Checked
// in all six combinations, across the look-only switches too (a binding
// that missed a token would keep the previous look's value there).
void AppChromeTest::sectionHeaderFollowsTheTheme()
{
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
Item {
    width: 400
    height: 300
    property alias first: s1
    Column {
        width: 400
        CollapsibleSection { id: s1; width: 400; title: "Template"; expanded: false; Item { implicitHeight: 40 } }
        CollapsibleSection { width: 400; title: "Layout"; expanded: false; Item { implicitHeight: 40 } }
        CollapsibleSection { width: 400; title: "Text"; expanded: false; Item { implicitHeight: 40 } }
    }
}
)", QStringLiteral("app_chrome_test_section_scene.qml")));
    QVERIFY(scene);
    auto* section = scene->property("first").value<QQuickItem*>();
    QVERIFY(section);
    QQuickItem* header = namedItem(section, QStringLiteral("sectionHeader"));
    QQuickItem* title = namedItem(section, QStringLiteral("sectionTitle"));
    QQuickItem* chevron = namedItem(section, QStringLiteral("sectionChevron"));
    QVERIFY2(header && title && chevron, "CollapsibleSection has no sectionHeader / sectionTitle / sectionChevron");
    QCOMPARE(header->height(), 32.0);
    QCOMPARE(header->width(), 400.0);
    QCOMPARE(chevron->width(), 12.0);
    QCOMPARE(chevron->x(), 12.0);
    QCOMPARE(title->x(), 32.0); // chevron 12 + 12 + gap 8
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);

    for (const LookStep& step : kLookSteps) {
        const QString look = QLatin1String(step.look);
        setLookAndScheme(look, QLatin1String(step.scheme));
        const QString tag = look + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const HeadRole role = headRoleFor(look);
        const QFont font = title->property("font").value<QFont>();
        QVERIFY2(QFontInfo(font).family() == QLatin1String(role.family), qPrintable(tag + QFontInfo(font).family()));
        QVERIFY2(font.pixelSize() == role.sectionPx, qPrintable(tag + QString::number(font.pixelSize())));
        QVERIFY2(int(font.weight()) == role.weight, qPrintable(tag + QString::number(int(font.weight()))));
        QVERIFY2((font.capitalization() == QFont::AllUppercase) == role.caps, qPrintable(tag));
        QVERIFY2(qAbs(font.letterSpacing() - role.spacing) < 0.02, qPrintable(tag + QString::number(font.letterSpacing())));
        const QString ink = hex(m_theme->property(role.sectionAccent ? "accent" : "text"));
        QCOMPARE(hex(m_theme->property("sectionHead")), ink);
        QVERIFY2(hex(title->property("color")) == ink, qPrintable(tag + hex(title->property("color"))));
        QVERIFY2(hex(chevron->property("color")) == ink, qPrintable(tag + hex(chevron->property("color"))));
        const QString bg = hex(m_theme->property("bg"));
        const QString border = hex(m_theme->property("border"));
        QVERIFY2(hex(header->property("color")) == bg, qPrintable(tag + hex(header->property("color"))));

        // What is painted: the band, the one rule under each section, the
        // title and chevron ink.
        const QImage shot = m_window->grabWindow();
        for (int i = 0; i < 3; ++i) {
            const qreal top = i * 33;
            for (qreal y : { top, top + 16, top + 31 })
                QVERIFY2(hexAt(shot, scene.data(), QPointF(396, y)) == bg,
                         qPrintable(tag + QStringLiteral("row %1: ").arg(y) + hexAt(shot, scene.data(), QPointF(396, y))));
            QVERIFY2(hexAt(shot, scene.data(), QPointF(396, top + 32)) == border,
                     qPrintable(tag + QStringLiteral("rule row %1: ").arg(top + 32)
                                + hexAt(shot, scene.data(), QPointF(396, top + 32))));
        }
        QVERIFY2(inkPixels(shot, title, QColor(ink)) > 0, qPrintable(tag + QStringLiteral("no title ink")));
        QVERIFY2(inkPixels(shot, chevron, QColor(ink)) > 0, qPrintable(tag + QStringLiteral("no chevron ink")));
        if (role.sectionAccent)
            QVERIFY2(inkPixels(shot, title, QColor(hex(m_theme->property("text")))) == 0,
                     qPrintable(tag + QStringLiteral("title drawn in Theme.text")));

        // Under the mouse: the panel colour.
        const QPoint at = sceneCenter(header).toPoint() + QPoint(150, 0);
        QTest::mouseMove(m_window, at + QPoint(2, 0));
        QTest::mouseMove(m_window, at);
        settle();
        const QString panel = hex(m_theme->property("panel"));
        QVERIFY2(hex(header->property("color")) == panel, qPrintable(tag + QStringLiteral("hovered ") + hex(header->property("color"))));
        QVERIFY2(hexAt(m_window->grabWindow(), scene.data(), QPointF(396, 16)) == panel, qPrintable(tag + QStringLiteral("hovered band")));
        QTest::mouseMove(m_window, away);
        settle();
    }
}

// The section's behaviour, unchanged by the restyle: a stored state wins
// over the declared one without being written back, one store write per
// toggle, expandNow() opens in the same turn (the What's New "Show me"
// measures right after), the slide is animated otherwise, collapsed
// content leaves the Tab chain, and a click on the header takes no focus
// (a value half-typed in a SpinBox is neither committed nor lost).
void AppChromeTest::sectionKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
import QtQuick.Controls
Item {
    id: scene
    width: 400
    height: 400
    property alias section: section
    property alias before: before
    property alias inside: inside
    property alias after: after
    property int committed: 0
    property QtObject store: QtObject {
        property var stored: ({ "probe_key": false })
        property int reads: 0
        property int writes: 0
        property string lastWrite
        function sectionExpanded(k, d) { reads++; return stored.hasOwnProperty(k) ? stored[k] : d }
        function setSectionExpanded(k, e) { writes++; lastWrite = k + "=" + e }
    }
    Column {
        width: 400
        SpinBox { id: before; from: 0; to: 99; value: 5; onValueModified: scene.committed++ }
        CollapsibleSection {
            id: section
            width: 400
            title: "Depth Curve"
            settingsKey: "probe_key"
            settingsStore: scene.store
            TextField { id: inside; text: "inside" }
        }
        CheckBox { id: after; text: "after" }
    }
}
)", QStringLiteral("app_chrome_test_section_contract_scene.qml")));
    QVERIFY(scene);
    auto* section = scene->property("section").value<QQuickItem*>();
    QObject* store = scene->property("store").value<QObject*>();
    auto* before = scene->property("before").value<QQuickItem*>();
    auto* inside = scene->property("inside").value<QQuickItem*>();
    auto* after = scene->property("after").value<QQuickItem*>();
    QVERIFY(section && store && before && inside && after);
    QQuickItem* header = namedItem(section, QStringLiteral("sectionHeader"));
    QQuickItem* rule = namedItem(section, QStringLiteral("sectionRule"));
    QVERIFY(header && rule);

    // Restore: the stored "closed" wins over the declared default, read
    // once, never written back.
    QCOMPARE(section->property("expanded").toBool(), false);
    QCOMPARE(store->property("reads").toInt(), 1);
    QCOMPARE(store->property("writes").toInt(), 0);
    QCOMPARE(rule->y(), 32.0);
    QQuickItem* sectionChevron = namedItem(section, QStringLiteral("sectionChevron"));
    QVERIFY(sectionChevron);
    QCOMPARE(sectionChevron->property("name").toString(), QStringLiteral("chevron-right"));

    // Collapsed: Tab skips the content.
    before->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY2(after->hasActiveFocus() && !inside->hasActiveFocus(), "Tab walks into a collapsed section");

    // A click on the header with a half-typed SpinBox: the section opens,
    // one write; the SpinBox keeps its focus and its typed text, nothing
    // is committed.
    before->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(before->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_4);
    QTest::keyClick(m_window, Qt::Key_2);
    settle();
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(header).toPoint());
    QTest::qWait(300);
    QCOMPARE(section->property("expanded").toBool(), true);
    QCOMPARE(store->property("writes").toInt(), 1);
    QCOMPARE(store->property("lastWrite").toString(), QStringLiteral("probe_key=true"));
    QCOMPARE(sectionChevron->property("name").toString(), QStringLiteral("chevron-down"));
    QVERIFY2(before->hasActiveFocus(), "a click on the section header took the focus");
    QCOMPARE(before->property("value").toInt(), 5);
    QCOMPARE(scene->property("committed").toInt(), 0);
    QCOMPARE(before->property("contentItem").value<QObject*>()->property("text").toString(), QStringLiteral("42"));
    QTest::keyClick(m_window, Qt::Key_Escape);

    // Open: Tab walks in; the body's padding is 10 / 14 / 12.
    before->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY2(inside->hasActiveFocus(), "Tab does not reach the content of an open section");
    const QPointF at = inside->mapToItem(section, QPointF(0, 0));
    QCOMPARE(at.x(), 14.0);
    QCOMPARE(at.y(), 32.0 + 10.0);
    QCOMPARE(inside->parentItem()->width(), 400.0 - 28.0); // the content column
    QCOMPARE(inside->parentItem()->property("spacing").toReal(), 8.0); // between rows
    QQuickItem* wrapper = inside->parentItem() ? inside->parentItem()->parentItem() : nullptr;
    QVERIFY(wrapper);
    const qreal open = inside->height() + 22;
    QCOMPARE(wrapper->height(), open);
    QCOMPARE(rule->y(), 32.0 + open);

    // expandNow(): no animation, the full height in the same turn.
    section->setProperty("expanded", false);
    QTest::qWait(400);
    QCOMPARE(wrapper->height(), 0.0);
    QMetaObject::invokeMethod(section, "expandNow");
    QCOMPARE(wrapper->height(), open);
    QCOMPARE(store->property("writes").toInt(), 3);
    // The plain path is animated (the negative control of the above).
    section->setProperty("expanded", false);
    QTest::qWait(400);
    section->setProperty("expanded", true);
    QVERIFY2(wrapper->height() < open, "expanded = true opened without the slide");
    QTest::qWait(400);
    QCOMPARE(wrapper->height(), open);
    QCOMPARE(store->property("writes").toInt(), 5);
    after->forceActiveFocus();
    settle();
}

// SegmentedSwitch (UnabaraTheme) as a CONTROLLED component: the owner's
// value is the only state. Click on the current segment: no signal, still
// drawn selected; on the other: activated(i) once; outside writes are
// shown, also after all the clicks (nothing broke a binding); the segment
// widths do not move with the selection; a half-typed SpinBox commits
// before activated() runs. What is PAINTED is checked, not only properties.
void AppChromeTest::segmentedSwitchContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
import QtQuick.Controls
import UnabaraTheme
Item {
    id: scene
    width: 600
    height: 60
    property int mode: 0
    property var log: []
    property alias sw: sw
    property alias spin: spin
    Row {
        x: 10
        y: 10
        spacing: 8
        SpinBox { id: spin; from: 5; to: 100; value: 10; onValueModified: scene.log.push("spin " + value) }
        SegmentedSwitch {
            id: sw
            model: [ { text: "Edit", toolTip: "Edit tip" }, { text: "Render", toolTip: "Render tip" } ]
            currentIndex: scene.mode
            onActivated: (index) => { scene.log.push("activated " + index + " spin " + spin.value); scene.mode = index }
        }
    }
}
)", QStringLiteral("app_chrome_test_segmented_scene.qml")));
    QVERIFY(scene);
    auto* sw = scene->property("sw").value<QQuickItem*>();
    auto* spin = scene->property("spin").value<QQuickItem*>();
    QVERIFY(sw && spin);
    QQuickItem* seg0 = namedItem(sw, QStringLiteral("segment0"));
    QQuickItem* seg1 = namedItem(sw, QStringLiteral("segment1"));
    QVERIFY(seg0 && seg1);
    QSignalSpy activated(sw, SIGNAL(activated(int)));
    QVERIFY(activated.isValid());
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    settle();

    // Geometry: 28 px, 26 px segments 1 px in, a 1 px divider, each segment
    // its bold text plus 14 px a side.
    QCOMPARE(sw->height(), 28.0);
    QCOMPARE(seg0->height(), 26.0);
    QCOMPARE(seg0->mapToItem(sw, QPointF(0, 0)), QPointF(1, 1));
    QCOMPARE(seg1->mapToItem(sw, QPointF(0, 0)).x(), 1 + seg0->width() + 1);
    QCOMPARE(sw->width(), seg0->width() + seg1->width() + 3);
    const qreal w0 = seg0->width();
    const qreal w1 = seg1->width();

    const QString accent = hex(m_theme->property("accent"));
    const QString ctl = hex(m_theme->property("ctl"));
    const QString frame = hex(m_theme->property("ctlBorder"));
    // Painted: the selected segment on the accent, the other on the control
    // fill (sampled in the 14 px padding, clear of the text), the frame and
    // the divider in ctlBorder.
    const auto painted = [&](int mode) {
        const QImage shot = m_window->grabWindow();
        QQuickItem* on = mode == 0 ? seg0 : seg1;
        QQuickItem* off = mode == 0 ? seg1 : seg0;
        QStringList bad;
        if (hexAt(shot, on, QPointF(5, 13)) != accent)
            bad << QStringLiteral("selected ground %1").arg(hexAt(shot, on, QPointF(5, 13)));
        if (hexAt(shot, on, QPointF(on->width() - 5, 13)) != accent)
            bad << QStringLiteral("selected ground (right) %1").arg(hexAt(shot, on, QPointF(on->width() - 5, 13)));
        if (hexAt(shot, off, QPointF(5, 13)) != ctl)
            bad << QStringLiteral("other ground %1").arg(hexAt(shot, off, QPointF(5, 13)));
        if (hexAt(shot, sw, QPointF(1 + seg0->width(), 14)) != frame)
            bad << QStringLiteral("divider %1").arg(hexAt(shot, sw, QPointF(1 + seg0->width(), 14)));
        if (hexAt(shot, sw, QPointF(20, 0)) != frame)
            bad << QStringLiteral("frame %1").arg(hexAt(shot, sw, QPointF(20, 0)));
        auto* onText = namedItem(on, QStringLiteral("segmentText"));
        auto* offText = namedItem(off, QStringLiteral("segmentText"));
        if (!onText || !offText)
            bad << QStringLiteral("no segmentText");
        else {
            if (!onText->property("font").value<QFont>().bold() || offText->property("font").value<QFont>().bold())
                bad << QStringLiteral("bold on the wrong segment");
            if (inkPixels(shot, onText, QColor(hex(m_theme->property("textOnAccent")))) == 0)
                bad << QStringLiteral("no textOnAccent ink on the selected segment");
            // The selected (bold) text has its 14 px a side: the width was
            // reserved for the bold text, not for the regular one.
            if (std::ceil(onText->implicitWidth()) + 28 != on->width())
                bad << QStringLiteral("selected segment %1 px for a %2 px text").arg(on->width()).arg(onText->implicitWidth());
        }
        if (scene->property("mode").toInt() != mode)
            bad << QStringLiteral("owner mode %1").arg(scene->property("mode").toInt());
        if (seg0->width() != w0 || seg1->width() != w1)
            bad << QStringLiteral("widths moved: %1 / %2").arg(seg0->width()).arg(seg1->width());
        return bad.join(QStringLiteral(", "));
    };
    const auto click = [&](QQuickItem* it) {
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(it).toPoint());
        settle();
    };

    QCOMPARE(painted(0), QString());
    click(seg1);
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.at(0).at(0).toInt(), 1);
    QTest::mouseMove(m_window, away);
    settle();
    QCOMPARE(painted(1), QString());
    click(seg1); // the current one: nothing, still selected
    QCOMPARE(activated.count(), 1);
    QTest::mouseMove(m_window, away);
    settle();
    QCOMPARE(painted(1), QString());
    scene->setProperty("mode", 0); // an outside write
    settle();
    QCOMPARE(painted(0), QString());
    click(seg0); // current again
    QCOMPARE(activated.count(), 1);
    QTest::mouseMove(m_window, away);
    settle();
    QCOMPARE(painted(0), QString());
    // After all of that, outside writes are still shown.
    scene->setProperty("mode", 1);
    settle();
    QCOMPARE(painted(1), QString());
    scene->setProperty("mode", 0);
    settle();
    QCOMPARE(painted(0), QString());

    // A click takes the focus FIRST: a half-typed value commits before
    // activated() runs (the TabButtons did the same).
    scene->setProperty("log", QVariantList());
    spin->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(spin->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_5);
    QTest::keyClick(m_window, Qt::Key_5);
    settle();
    click(seg1);
    QCOMPARE(scene->property("log").toStringList(), QStringList({ QStringLiteral("spin 55"), QStringLiteral("activated 1 spin 55") }));
    QVERIFY(seg1->hasActiveFocus());
    QCOMPARE(seg1->property("visualFocus").toBool(), false);
    // ...also on the current segment (the value commits, nothing else).
    scene->setProperty("log", QVariantList());
    spin->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(spin->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_6);
    QTest::keyClick(m_window, Qt::Key_0);
    settle();
    click(seg1);
    QCOMPARE(scene->property("log").toStringList(), QStringList({ QStringLiteral("spin 60") }));

    // Disabled: border-coloured frame, window ground, Theme.off text, and a
    // click picks nothing.
    {
        const int modeBefore = scene->property("mode").toInt();
        const int picks = activated.count();
        sw->setProperty("enabled", false);
        QTest::mouseMove(m_window, away);
        settle();
        const QImage shot = m_window->grabWindow();
        QCOMPARE(hexAt(shot, seg0, QPointF(5, 13)), hex(m_theme->property("bg")));
        QCOMPARE(hexAt(shot, seg1, QPointF(5, 13)), hex(m_theme->property("bg")));
        QCOMPARE(hexAt(shot, sw, QPointF(20, 0)), hex(m_theme->property("border")));
        for (QQuickItem* seg : { seg0, seg1 })
            QCOMPARE(hex(namedItem(seg, QStringLiteral("segmentText"))->property("color")), hex(m_theme->property("off")));
        click(modeBefore == 0 ? seg1 : seg0);
        QCOMPARE(activated.count(), picks);
        QCOMPARE(scene->property("mode").toInt(), modeBefore);
        QTest::mouseMove(m_window, away);
        sw->setProperty("enabled", true);
        settle();
        QCOMPARE(painted(modeBefore), QString());
    }
    // The text sits on the shared baseline of the 28 px controls beside it.
    {
        QQmlExpression baseline(qmlContext(scene.data()), scene.data(), QStringLiteral("Theme.ctlBaseline(28)"));
        const qreal want = baseline.evaluate().toReal();
        QVERIFY2(want > 0, qPrintable(baseline.error().toString()));
        for (QQuickItem* seg : { seg0, seg1 }) {
            QQuickItem* text = namedItem(seg, QStringLiteral("segmentText"));
            const qreal ascent = QFontMetricsF(text->property("font").value<QFont>()).ascent();
            const qreal got = text->mapToItem(sw, QPointF(0, text->property("topPadding").toReal() + ascent)).y();
            QVERIFY2(qAbs(got - want) < 0.01, qPrintable(QStringLiteral("%1: baseline at %2, want %3").arg(seg->objectName()).arg(got).arg(want)));
        }
    }

    // Under the mouse: the tooltip of the segment, from our style, after
    // the 500 ms delay.
    // (ToolTip.toolTip: the one shared instance every attached ToolTip
    // shows, read in the scene's own context.)
    QQmlExpression shared(qmlContext(scene.data()), scene.data(), QStringLiteral("ToolTip.toolTip"));
    QObject* tip = shared.evaluate().value<QObject*>();
    QVERIFY2(tip, qPrintable(shared.error().toString()));
    QTest::mouseMove(m_window, sceneCenter(seg0).toPoint() + QPoint(2, 0));
    QTest::mouseMove(m_window, sceneCenter(seg0).toPoint());
    QTRY_VERIFY(tip->property("opened").toBool());
    QCOMPARE(tip->property("text").toString(), QStringLiteral("Edit tip"));
    QCOMPARE(tip->property("unabaraStyled").toBool(), true);
    QCOMPARE(tip->property("delay").toInt(), 500);
    QTest::mouseMove(m_window, away);
    settle();

    // At the source: what no runtime check on Linux sees (click focus is
    // Qt's default here, not on macOS), and the rules the style's own files
    // follow (ui_style_test::styleSourcesFollowTheRules covers UnabaraStyle
    // only).
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/../style/UnabaraTheme/SegmentedSwitch.qml"), &ok);
    QVERIFY(ok);
    QVERIFY2(code.contains(QLatin1String("focusPolicy: Qt.StrongFocus")), "segments without click focus");
    QVERIFY2(code.contains(QLatin1String("hoverEnabled: true")), "segments without hoverEnabled");
    static const QRegularExpression checkable(QStringLiteral("(^|\\n)\\s*checkable\\s*:\\s*true"));
    QVERIFY2(!code.contains(checkable), "checkable segments toggle themselves");
    QVERIFY2(!code.contains(QLatin1String("currentIndex =")) && !code.contains(QLatin1String("currentIndex=")),
             "SegmentedSwitch writes its own currentIndex");
    QVERIFY2(code.contains(QLatin1String("T.ToolTip.delay: 500")), "the segment tooltip lost its 500 ms delay");
    static const QRegularExpression motion(QStringLiteral(
        "\\bBehavior\\b|\\bTransition\\b|\\btransitions\\s*:|\\bstates\\s*:|\\w*Animator\\b|\\w*Animation\\b"));
    QVERIFY2(!code.contains(motion), "SegmentedSwitch animates");
    static const QRegularExpression lookTest(QStringLiteral("\\bTheme\\.look(Id)?\\b|\\blookId\\b"));
    QVERIFY2(!code.contains(lookTest), "SegmentedSwitch tests the look");
    QVERIFY2(code.contains(QLatin1String("Accessible.role: Accessible.PageTab")), "segments have no accessible role");
    QVERIFY2(code.contains(QLatin1String("Accessible.checked: segment.current")), "segments report no checked state");
    spin->forceActiveFocus();
    settle();
}

// The keys of the TabBar + TabButtons the switch replaced, as measured under
// our style on Qt 6.8.3 and 6.10.3 (chunk 5): two tab stops, Space
// picks the focused segment, Return / Enter nothing, Left / Right step the
// selection without wrapping (focus follows it only from the current
// segment, without the keyboard ring), Up / Down / Home / End nothing.
void AppChromeTest::segmentedSwitchKeyboardIsTheTabBars()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
import QtQuick.Controls
import UnabaraTheme
Item {
    id: scene
    width: 600
    height: 60
    property int mode: 0
    property alias sw: sw
    property alias spin: spin
    property alias after: after
    Row {
        x: 10
        y: 10
        spacing: 8
        SpinBox { id: spin; from: 5; to: 100; value: 10 }
        SegmentedSwitch {
            id: sw
            model: [ { text: "Edit" }, { text: "Render" } ]
            currentIndex: scene.mode
            onActivated: (index) => scene.mode = index
        }
        CheckBox { id: after; text: "after" }
        SegmentedSwitch {
            id: sw3
            model: [ { text: "A" }, { text: "B" }, { text: "C" } ]
            currentIndex: scene.mode3
            onActivated: (index) => scene.mode3 = index
        }
    }
    property int mode3: 0
    property alias sw3: sw3
}
)", QStringLiteral("app_chrome_test_segmented_keys_scene.qml")));
    QVERIFY(scene);
    auto* sw = scene->property("sw").value<QQuickItem*>();
    auto* spin = scene->property("spin").value<QQuickItem*>();
    auto* after = scene->property("after").value<QQuickItem*>();
    QQuickItem* seg[2] = { namedItem(sw, QStringLiteral("segment0")), namedItem(sw, QStringLiteral("segment1")) };
    QVERIFY(sw && spin && after && seg[0] && seg[1]);
    const auto who = [&]() -> QString {
        if (seg[0]->hasActiveFocus()) return QStringLiteral("seg0");
        if (seg[1]->hasActiveFocus()) return QStringLiteral("seg1");
        if (spin->hasActiveFocus()) return QStringLiteral("spin");
        if (after->hasActiveFocus()) return QStringLiteral("after");
        return QStringLiteral("?");
    };

    // Tab / Shift+Tab: two stops, in order.
    spin->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QStringList stops;
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(m_window, Qt::Key_Tab);
        settle();
        stops << who();
    }
    QCOMPARE(stops, QStringList({ QStringLiteral("seg0"), QStringLiteral("seg1"), QStringLiteral("after") }));
    stops.clear();
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(m_window, Qt::Key_Backtab);
        settle();
        stops << who();
    }
    QCOMPARE(stops, QStringList({ QStringLiteral("seg1"), QStringLiteral("seg0"), QStringLiteral("spin") }));

    struct Case {
        int mode;
        int focus;
        Qt::Key key;
        int wantMode;
        const char* wantFocus;
    };
    const Case cases[] = {
        { 0, 1, Qt::Key_Space, 1, "seg1" },  { 0, 0, Qt::Key_Space, 0, "seg0" },
        { 0, 1, Qt::Key_Return, 0, "seg1" }, { 0, 0, Qt::Key_Return, 0, "seg0" },
        { 0, 1, Qt::Key_Enter, 0, "seg1" },  { 0, 0, Qt::Key_Enter, 0, "seg0" },
        { 0, 0, Qt::Key_Right, 1, "seg1" },  { 1, 1, Qt::Key_Right, 1, "seg1" },
        { 0, 1, Qt::Key_Right, 1, "seg1" },  { 1, 0, Qt::Key_Right, 1, "seg0" },
        { 0, 0, Qt::Key_Left, 0, "seg0" },   { 1, 1, Qt::Key_Left, 0, "seg0" },
        { 0, 1, Qt::Key_Left, 0, "seg1" },   { 1, 0, Qt::Key_Left, 0, "seg0" },
    };
    QStringList bad;
    for (const Case& c : cases) {
        scene->setProperty("mode", c.mode);
        // Focus from elsewhere first: a forceActiveFocus() on the item that
        // already has it keeps the old focus reason.
        after->forceActiveFocus(Qt::OtherFocusReason);
        seg[c.focus]->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QTest::keyClick(m_window, c.key);
        settle();
        const QString got = QStringLiteral("mode %1 focus %2").arg(scene->property("mode").toInt()).arg(who());
        const QString want = QStringLiteral("mode %1 focus %2").arg(c.wantMode).arg(QLatin1String(c.wantFocus));
        if (got != want)
            bad << QStringLiteral("key %1 from mode %2 on seg%3: %4, want %5").arg(int(c.key), 0, 16).arg(c.mode).arg(c.focus).arg(got, want);
        // Focus that FOLLOWED the selection carries no keyboard ring (the
        // TabBar moved it the same way); focus that stayed keeps it.
        const bool moved = c.focus != (QLatin1String(c.wantFocus) == QLatin1String("seg1") ? 1 : 0);
        if (got == want && seg[moved ? 1 - c.focus : c.focus]->property("visualFocus").toBool() == moved)
            bad << QStringLiteral("key %1 from mode %2 on seg%3: visualFocus %4").arg(int(c.key), 0, 16).arg(c.mode).arg(c.focus).arg(!moved);
    }
    for (Qt::Key key : { Qt::Key_Up, Qt::Key_Down, Qt::Key_Home, Qt::Key_End })
        for (int mode : { 0, 1 })
            for (int focus : { 0, 1 }) {
                scene->setProperty("mode", mode);
                after->forceActiveFocus(Qt::OtherFocusReason);
                seg[focus]->forceActiveFocus(Qt::TabFocusReason);
                settle();
                QTest::keyClick(m_window, key);
                settle();
                if (scene->property("mode").toInt() != mode || !seg[focus]->hasActiveFocus())
                    bad << QStringLiteral("key %1 from mode %2 on seg%3 changed something").arg(int(key), 0, 16).arg(mode).arg(focus);
            }
    // Keyboard focus is DRAWN: the accent frame on the focused segment
    // (sampled on its left edge, on the off segment), gone with the focus.
    {
        QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
        scene->setProperty("mode", 0);
        after->forceActiveFocus(Qt::OtherFocusReason);
        settle();
        const QString edgeBefore = hexAt(m_window->grabWindow(), seg[1], QPointF(0.5, 13));
        seg[1]->forceActiveFocus(Qt::TabFocusReason);
        settle();
        const QString edgeFocused = hexAt(m_window->grabWindow(), seg[1], QPointF(0.5, 13));
        if (!seg[1]->property("visualFocus").toBool() || edgeFocused != hex(m_theme->property("accent"))
                || edgeBefore != hex(m_theme->property("ctl")))
            bad << QStringLiteral("focus frame: edge %1 without focus, %2 with keyboard focus").arg(edgeBefore, edgeFocused);
        // ...and on the CURRENT segment, whose ground IS the accent: an
        // accent frame there is 1.00:1 (the segment looked unfocused, which
        // the TabBar this control replaced never did). The frame is drawn in
        // the on-accent colour, two pixels inside the segment.
        after->forceActiveFocus(Qt::OtherFocusReason);
        settle();
        const QString insetBefore = hexAt(m_window->grabWindow(), seg[0], QPointF(2.5, 13));
        seg[0]->forceActiveFocus(Qt::TabFocusReason);
        settle();
        const QImage focusedGrab = m_window->grabWindow();
        const QString insetFocused = hexAt(focusedGrab, seg[0], QPointF(2.5, 13));
        const QString fillFocused = hexAt(focusedGrab, seg[0], QPointF(6.5, 4.5));
        if (!seg[0]->property("visualFocus").toBool() || insetBefore != hex(m_theme->property("accent"))
                || insetFocused != hex(m_theme->property("textOnAccent")) || fillFocused != hex(m_theme->property("accent")))
            bad << QStringLiteral("focus frame on the CURRENT segment: %1 without focus, %2 with keyboard focus (fill %3)")
                       .arg(insetBefore, insetFocused, fillFocused);
        after->forceActiveFocus(Qt::OtherFocusReason);
        settle();
    }
    // Three segments (two cannot tell): focus on a segment that is NOT the
    // current one stays where it is when Left / Right move the selection.
    auto* sw3 = scene->property("sw3").value<QQuickItem*>();
    QVERIFY(sw3);
    QQuickItem* third = namedItem(sw3, QStringLiteral("segment2"));
    QQuickItem* second = namedItem(sw3, QStringLiteral("segment1"));
    QVERIFY(third && second);
    scene->setProperty("mode3", 0);
    after->forceActiveFocus(Qt::OtherFocusReason);
    third->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Right);
    settle();
    if (scene->property("mode3").toInt() != 1 || !third->hasActiveFocus() || second->hasActiveFocus())
        bad << QStringLiteral("three segments: Right from a non-current segment: mode %1, focus stayed %2")
                   .arg(scene->property("mode3").toInt()).arg(third->hasActiveFocus());
    scene->setProperty("mode3", 2);
    settle();
    QTest::keyClick(m_window, Qt::Key_Right); // the last one: no wrap
    settle();
    if (scene->property("mode3").toInt() != 2)
        bad << QStringLiteral("three segments: Right on the last segment wrapped to %1").arg(scene->property("mode3").toInt());
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));
    after->forceActiveFocus();
    settle();
}

// The switch's colours follow every look and scheme while it is shown (the
// face stays the UI face, 13 px, in all three looks: mock.css .seg); the
// hover states: the other segment ctlHover + Theme.text, the selected one
// accentHover.
void AppChromeTest::segmentedSwitchFollowsTheTheme()
{
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
import UnabaraTheme
Item {
    id: scene
    width: 300
    height: 50
    property int mode: 0
    property alias sw: sw
    SegmentedSwitch {
        id: sw
        x: 10
        y: 10
        model: [ { text: "Edit" }, { text: "Render" } ]
        currentIndex: scene.mode
        onActivated: (index) => scene.mode = index
    }
}
)", QStringLiteral("app_chrome_test_segmented_theme_scene.qml")));
    QVERIFY(scene);
    auto* sw = scene->property("sw").value<QQuickItem*>();
    QVERIFY(sw);
    QQuickItem* seg0 = namedItem(sw, QStringLiteral("segment0"));
    QQuickItem* seg1 = namedItem(sw, QStringLiteral("segment1"));
    QVERIFY(seg0 && seg1);
    QQuickItem* text0 = namedItem(seg0, QStringLiteral("segmentText"));
    QQuickItem* text1 = namedItem(seg1, QStringLiteral("segmentText"));
    QQuickItem* ground0 = namedItem(seg0, QStringLiteral("segmentGround"));
    QQuickItem* ground1 = namedItem(seg1, QStringLiteral("segmentGround"));
    QVERIFY(text0 && text1 && ground0 && ground1);
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    QStringList bad;
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const auto token = [&](const char* name) { return hex(m_theme->property(name)); };
        const QImage shot = m_window->grabWindow();
        const QFont f = text1->property("font").value<QFont>();
        if (QFontInfo(f).family() != QLatin1String("DejaVu Sans") || f.pixelSize() != 13)
            bad << tag + QStringLiteral("face %1 %2").arg(QFontInfo(f).family()).arg(f.pixelSize());
        const struct { QString got; QString want; const char* what; } checks[] = {
            { hex(ground0->property("color")), token("accent"), "selected ground" },
            { hexAt(shot, seg0, QPointF(5, 13)), token("accent"), "selected ground, painted" },
            { hex(text0->property("color")), token("textOnAccent"), "selected text" },
            { hex(ground1->property("color")), token("ctl"), "other ground" },
            { hexAt(shot, seg1, QPointF(5, 13)), token("ctl"), "other ground, painted" },
            { hex(text1->property("color")), token("dim"), "other text" },
            { hexAt(shot, sw, QPointF(1 + seg0->width(), 14)), token("ctlBorder"), "divider, painted" },
        };
        for (const auto& c : checks)
            if (c.got != c.want)
                bad << tag + QLatin1String(c.what) + QStringLiteral(" %1, want %2").arg(c.got, c.want);
        if (inkPixels(shot, text1, QColor(token("dim"))) == 0)
            bad << tag + QStringLiteral("no dim ink on the other segment");
        // Hover, on each segment.
        for (QQuickItem* seg : { seg1, seg0 }) {
            QTest::mouseMove(m_window, sceneCenter(seg).toPoint() + QPoint(2, 0));
            QTest::mouseMove(m_window, sceneCenter(seg).toPoint());
            settle();
            const bool on = seg == seg0;
            const QString ground = hex((on ? ground0 : ground1)->property("color"));
            const QString want = token(on ? "accentHover" : "ctlHover");
            if (ground != want || hexAt(m_window->grabWindow(), seg, QPointF(5, 13)) != want)
                bad << tag + QStringLiteral("hovered %1 ground %2, want %3").arg(on ? "selected" : "other", ground, want);
            if (!on && hex(text1->property("color")) != token("text"))
                bad << tag + QStringLiteral("hovered other text %1").arg(hex(text1->property("color")));
            QTest::mouseMove(m_window, away);
            settle();
        }
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));
}

// The real OverlayCanvas.qml: the 42 px strip on the window ground with its
// rule, the switch drives `mode` and shows an outside write, the Render
// page's click path still returns to Edit, the grid tools show in Edit
// mode only, both pages and the no-dive state stand on Theme.canvas, and
// the no-dive card's button asks for an import.
void AppChromeTest::overlayCanvasModeStripAndGround()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QQmlContext context(m_engine->rootContext());
    QScopedPointer<QObject> config(create("import QtQuick\nQtObject {\n"
                                          "    property int unitSystem: 0\n"
                                          "    function sectionExpanded(k, d) { return d }\n"
                                          "    function setSectionExpanded(k, e) {}\n}\n"));
    QVERIFY(config);
    context.setContextProperty(QStringLiteral("config"), config.data());
    QScopedPointer<QQuickItem> canvas(createScene(QByteArray("import QtQuick\n"
        "OverlayCanvas {\n"
        "    width: 900\n"
        "    height: 500\n"
        "    tabActive: true\n"
        "    timeline: QtObject { property real currentTime: 0 }\n"
        "    cellModel: ListModel { function updateFromGenerator(g, d, t) {} }\n"
        "    generator: ") + kGeneratorStub + "\n}\n",
        QStringLiteral("app_chrome_test_canvas_scene.qml"), &context));
    QVERIFY(canvas);
    QQuickItem* strip = namedItem(canvas.data(), QStringLiteral("modeStrip"));
    QQuickItem* rule = namedItem(canvas.data(), QStringLiteral("modeStripRule"));
    QQuickItem* sw = namedItem(canvas.data(), QStringLiteral("modeSwitch"));
    QQuickItem* empty = namedItem(canvas.data(), QStringLiteral("noDiveState"));
    QQuickItem* grid = namedItem(canvas.data(), QStringLiteral("gridSpacingBox"));
    QQuickItem* renderPage = namedItem(canvas.data(), QStringLiteral("renderPage"));
    QQuickItem* renderClick = namedItem(canvas.data(), QStringLiteral("renderClickArea"));
    QVERIFY(strip && rule && sw && empty && grid && renderPage && renderClick);
    QQuickItem* seg0 = namedItem(sw, QStringLiteral("segment0"));
    QQuickItem* seg1 = namedItem(sw, QStringLiteral("segment1"));
    QVERIFY(seg0 && seg1);
    const QString bg = hex(m_theme->property("bg"));
    const QString canvasGround = hex(m_theme->property("canvas"));
    const QString accent = hex(m_theme->property("accent"));
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    settle();

    // The strip: 42 px including its rule, the switch 12 px in, 7 px down.
    QCOMPARE(strip->height(), 42.0);
    QCOMPARE(hex(strip->property("color")), bg);
    QCOMPARE(rule->y(), 41.0);
    QCOMPARE(rule->height(), 1.0);
    QCOMPARE(hex(rule->property("color")), hex(m_theme->property("border")));
    QCOMPARE(sw->mapToItem(strip, QPointF(0, 0)), QPointF(12, 7));
    QCOMPARE(seg0->property("text").toString(), QStringLiteral("Edit"));
    QCOMPARE(seg1->property("text").toString(), QStringLiteral("Render"));

    // No dive: the empty state on the canvas ground; its button imports.
    QVERIFY(empty->isVisible());
    QCOMPARE(hex(empty->property("color")), canvasGround);
    QCOMPARE(empty->property("title").toString(), QStringLiteral("No Dive Data Loaded"));
    QQuickItem* action = namedItem(empty, QStringLiteral("emptyAction"));
    QVERIFY(action && action->isVisible());
    QCOMPARE(action->property("text").toString(), QStringLiteral("Import Dive Log"));
    QSignalSpy importRequested(canvas.data(), SIGNAL(importRequested()));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(action).toPoint());
    settle();
    QCOMPARE(importRequested.count(), 1);
    QImage shot = m_window->grabWindow();
    QCOMPARE(hexAt(shot, canvas.data(), QPointF(20, 60)), canvasGround);
    QCOMPARE(hexAt(shot, canvas.data(), QPointF(850, 20)), bg);
    QCOMPARE(hexAt(shot, canvas.data(), QPointF(850, 41)), hex(m_theme->property("border")));

    // A dive: Edit page on the canvas ground, the grid tools shown.
    QObject dive;
    canvas->setProperty("dive", QVariant::fromValue<QObject*>(&dive));
    settle();
    QVERIFY(!empty->isVisible());
    QCOMPARE(canvas->property("mode").toInt(), 0);
    QVERIFY(grid->isVisible());
    QQuickItem* snapCheck = nullptr;
    QQuickItem* showGridCheck = nullptr;
    for (QQuickItem* it : descendants(strip)) {
        if (!it->inherits("QQuickCheckBox"))
            continue;
        if (it->property("text").toString() == QLatin1String("Snap to grid"))
            snapCheck = it;
        else if (it->property("text").toString() == QLatin1String("Show grid"))
            showGridCheck = it;
    }
    QVERIFY(snapCheck && showGridCheck);
    QVERIFY(snapCheck->isVisible() && showGridCheck->isVisible());
    shot = m_window->grabWindow();
    QCOMPARE(hexAt(shot, canvas.data(), QPointF(450, 300)), canvasGround);
    QCOMPARE(hexAt(shot, seg0, QPointF(5, 13)), accent);

    // The switch drives mode: Render page, grid tools hidden.
    const int before = StubOverlayProvider::requests.load();
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(seg1).toPoint());
    settle();
    QCOMPARE(canvas->property("mode").toInt(), 1);
    QVERIFY(renderPage->isVisible());
    QVERIFY(!grid->isVisible());
    QVERIFY2(!snapCheck->isVisible() && !showGridCheck->isVisible(), "an Edit-mode tool is shown in Render mode");
    QTRY_VERIFY2(StubOverlayProvider::requests.load() > before, "Render mode asked the provider for nothing");
    QCOMPARE(hex(renderPage->property("color")), canvasGround);
    QTest::mouseMove(m_window, away);
    settle();
    shot = m_window->grabWindow();
    QCOMPARE(hexAt(shot, canvas.data(), QPointF(450, 300)), canvasGround);
    QCOMPARE(hexAt(shot, seg1, QPointF(5, 13)), accent);

    // An outside write is shown.
    QVERIFY(canvas->setProperty("mode", 0));
    settle();
    QCOMPARE(hexAt(m_window->grabWindow(), seg0, QPointF(5, 13)), accent);
    QVERIFY(grid->isVisible());

    // The Render page's click goes back to Edit (the imperative write that
    // used to target the TabBar).
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(seg1).toPoint());
    QTest::qWait(100);
    QCOMPARE(canvas->property("mode").toInt(), 1);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(renderClick).toPoint());
    settle();
    QCOMPARE(canvas->property("mode").toInt(), 0);
    QTest::mouseMove(m_window, away);
    settle();
    QCOMPARE(hexAt(m_window->grabWindow(), seg0, QPointF(5, 13)), accent);
    // ...and nothing broke: outside writes and clicks still go through.
    QVERIFY(canvas->setProperty("mode", 1));
    settle();
    QCOMPARE(hexAt(m_window->grabWindow(), seg1, QPointF(5, 13)), accent);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(seg0).toPoint());
    settle();
    QCOMPARE(canvas->property("mode").toInt(), 0);

    // The grid-spacing box (a plain `value:` binding) keeps the SpinBox
    // contract the Profile Editor's eight boxes are held to.
    QObject* generator = canvas->property("generator").value<QObject*>();
    QVERIFY(generator);
    const QStringList spinFails = spinBoxContract(grid, generator, "gridSpacing", 25, 40, 60, canvas.data(), nullptr);
    QVERIFY2(spinFails.isEmpty(), qPrintable(spinFails.join(QLatin1Char('\n'))));
    canvas->setProperty("dive", QVariant());
    settle();
}

// The real OverlayCanvas.qml at RUNTIME, where
// overlayCanvasCatchesUpWhenItsTabShows only reads the source: a cursor move
// refreshes the shown canvas and nothing while its tab is hidden; showing
// the tab again refreshes the cell model (Edit) and re-renders (Render) —
// the latter although renderDirty is clean after the last render, which is
// the hole the committed fix closed. And the Render page's click: focus
// FIRST (a value half-typed in an editor SpinBox commits to the cell it was
// typed for), then back to Edit with the clicked cell selected.
void AppChromeTest::overlayCanvasRefreshesOnlyWhileShown()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QQmlContext context(m_engine->rootContext());
    QScopedPointer<QObject> config(create("import QtQuick\nQtObject {\n"
                                          "    property int unitSystem: 0\n"
                                          "    function sectionExpanded(k, d) { return d }\n"
                                          "    function setSectionExpanded(k, e) {}\n}\n"));
    QVERIFY(config);
    context.setContextProperty(QStringLiteral("config"), config.data());
    QScopedPointer<QQuickItem> scene(createScene(QByteArray("import QtQuick\nimport QtQuick.Controls\n"
        "Item {\n"
        "    id: scene\n"
        "    width: 900\n"
        "    height: 540\n"
        "    property alias canvas: canvas\n"
        "    property alias spin: spin\n"
        "    property alias clock: clock\n"
        "    property int updates: 0\n"
        "    property var log: []\n"
        "    QtObject { id: clock; property real currentTime: 0 }\n"
        "    ListModel { id: cells; function updateFromGenerator(g, d, t) { scene.updates++ } }\n"
        "    OverlayCanvas {\n"
        "        id: canvas\n"
        "        width: 900\n"
        "        height: 500\n"
        "        tabActive: true\n"
        "        timeline: clock\n"
        "        cellModel: cells\n"
        "        generator: ") + kGeneratorStub + "\n"
        "    }\n"
        "    SpinBox { id: spin; x: 10; y: 506; from: 0; to: 99; value: 5\n"
        "              onValueModified: scene.log.push(canvas.generator.selectedCellId + \":\" + value) }\n"
        "}\n", QStringLiteral("app_chrome_test_canvas_refresh_scene.qml"), &context));
    QVERIFY(scene);
    auto* canvas = scene->property("canvas").value<QQuickItem*>();
    auto* spin = scene->property("spin").value<QQuickItem*>();
    QObject* clock = scene->property("clock").value<QObject*>();
    QVERIFY(canvas && spin && clock);
    QObject* generator = canvas->property("generator").value<QObject*>();
    QQuickItem* renderPage = namedItem(canvas, QStringLiteral("renderPage"));
    QQuickItem* renderClick = namedItem(canvas, QStringLiteral("renderClickArea"));
    QVERIFY(generator && renderPage && renderClick);
    QQuickItem* renderImage = nullptr;
    for (QQuickItem* child : renderPage->childItems())
        if (child->inherits("QQuickImage"))
            renderImage = child;
    QVERIFY(renderImage);
    const auto updates = [&] { return scene->property("updates").toInt(); };
    const auto requests = [] { return StubOverlayProvider::requests.load(); };
    QObject dive;
    canvas->setProperty("dive", QVariant::fromValue<QObject*>(&dive));
    settle();

    // Edit mode, tab shown: a cursor move refreshes the cell model.
    int u = updates();
    clock->setProperty("currentTime", 10.0);
    QTRY_VERIFY2(updates() > u, "a cursor move does not refresh the shown canvas");
    // Hidden: a cursor move refreshes nothing.
    canvas->setProperty("tabActive", false);
    settle();
    u = updates();
    int r = requests();
    clock->setProperty("currentTime", 20.0);
    QTest::qWait(150);
    QVERIFY2(updates() == u, "the cell model refreshed while the tab was hidden");
    QCOMPARE(requests(), r);
    // Shown again: the cell model catches up.
    canvas->setProperty("tabActive", true);
    QTRY_VERIFY2(updates() > u, "showing the tab does not refresh the cell model");

    // Render mode: rendered once shown, nothing while hidden, again on show.
    canvas->setProperty("mode", 1);
    QTRY_VERIFY2(requests() > r, "Render mode asked the provider for nothing");
    QTRY_VERIFY(renderImage->property("paintedWidth").toReal() > 0);
    QTest::qWait(150); // past the 40 ms debounce: renderDirty is clean now
    QCOMPARE(canvas->property("renderDirty").toBool(), false);
    canvas->setProperty("tabActive", false);
    settle();
    r = requests();
    u = updates();
    clock->setProperty("currentTime", 30.0);
    QTest::qWait(150);
    QVERIFY2(requests() == r, "the overlay rendered while the tab was hidden");
    QVERIFY2(updates() == u, "the cell model refreshed while the tab was hidden (Render mode)");
    canvas->setProperty("tabActive", true);
    QTRY_VERIFY2(requests() > r, "showing the tab in Render mode does not re-render");
    QTRY_VERIFY2(updates() > u, "showing the tab in Render mode does not refresh the cell model");
    QTest::qWait(150);
    QTRY_VERIFY(renderImage->property("paintedWidth").toReal() > 0);

    // The Render click, with a value half-typed for the cell "time".
    generator->setProperty("selectedCellId", QStringLiteral("time"));
    generator->setProperty("hitId", QStringLiteral("depth"));
    spin->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(spin->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_4);
    QTest::keyClick(m_window, Qt::Key_2);
    settle();
    QCOMPARE(scene->property("log").toStringList(), QStringList());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(renderClick).toPoint());
    settle();
    QCOMPARE(scene->property("log").toStringList(), QStringList({ QStringLiteral("time:42") }));
    QCOMPARE(canvas->property("mode").toInt(), 0);
    QCOMPARE(generator->property("selectedCellId").toString(), QStringLiteral("depth"));
    generator->setProperty("selectedCellId", QString());
    canvas->setProperty("dive", QVariant());
    settle();
}

// Edit and Render show the same template art: both pages give it the same
// box (the canvas minus one margin), so it has one size and one place and a
// mode switch moves nothing. Render used to inset it by 10 px, Edit by 0:
// the art jumped by about 2.4 % on every switch.
void AppChromeTest::overlayCanvasShowsTheArtAtOneSizeInBothModes()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QQmlContext context(m_engine->rootContext());
    QScopedPointer<QObject> config(create("import QtQuick\nQtObject {\n"
                                          "    property int unitSystem: 0\n"
                                          "    function sectionExpanded(k, d) { return d }\n"
                                          "    function setSectionExpanded(k, e) {}\n}\n"));
    QVERIFY(config);
    context.setContextProperty(QStringLiteral("config"), config.data());
    QScopedPointer<QQuickItem> canvas(createScene(QByteArray("import QtQuick\n"
        "OverlayCanvas {\n"
        "    width: 900\n"
        "    height: 500\n"
        "    tabActive: true\n"
        "    timeline: QtObject { property real currentTime: 0 }\n"
        "    cellModel: ListModel { function updateFromGenerator(g, d, t) {} }\n"
        "    generator: ") + kGeneratorStub + "\n}\n",
        QStringLiteral("app_chrome_test_canvas_art_scene.qml"), &context));
    QVERIFY(canvas);
    QObject dive;
    canvas->setProperty("dive", QVariant::fromValue<QObject*>(&dive));
    settle();
    QQuickItem* editArt = namedItem(canvas.data(), QStringLiteral("editArt"));
    QQuickItem* renderArt = namedItem(canvas.data(), QStringLiteral("renderArt"));
    QVERIFY(editArt && renderArt);
    const auto box = [&](QQuickItem* art) {
        return art->mapRectToItem(canvas.data(), QRectF(0, 0, art->width(), art->height()));
    };
    const QRectF edit = box(editArt);
    canvas->setProperty("mode", 1);
    settle();
    const QRectF render = box(renderArt);
    QVERIFY2(edit.width() > 100 && edit.height() > 100, "the Edit page has no size");
    QCOMPARE(render, edit);
    // Both are PreserveAspectFit pictures of the same file in that box.
    QCOMPARE(editArt->property("fillMode").toInt(), renderArt->property("fillMode").toInt());
    // The box: the canvas area under the 42 px strip, 10 px in on each side
    // (room for the resize handles of a cell at the art's edge).
    QCOMPARE(edit, QRectF(10, 52, 880, 438));
}

// SidePanel inside a SplitView, as main.qml uses it on tabs 0 and 1: the
// title bar (42 px with its rule, heading role at titlePx, chevron 12 px
// from the right end, ctlHover under the mouse), no frame of its own,
// collapse to the 40 px strip with the chevron at the same place, a
// dragged width restored on expand, the minimum held, a title click that
// takes no focus (a half-typed value stays pending), ensureItemVisible.
void AppChromeTest::sidePanelCollapsesAndRestores()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> split(createScene(R"(import QtQuick
import QtQuick.Controls
import UnabaraTheme
SplitView {
    id: split
    width: 1000
    height: 500
    orientation: Qt.Horizontal
    property alias panel: panel
    property alias spin: spin
    property alias target: target
    property alias filler: filler
    property int committed: 0
    Rectangle { SplitView.fillWidth: true; SplitView.minimumWidth: 400; color: Theme.canvas }
    SidePanel {
        id: panel
        title: "Overlay Editor"
        showTip: "Show the overlay editor"
        hideTip: "Hide the overlay editor"
        initialWidth: 420
        minimumExpandedWidth: 300
        Column {
            width: panel.availableWidth
            spacing: 10
            SpinBox { id: spin; from: 0; to: 100; value: 24; onValueModified: split.committed++ }
            Item { id: filler; width: 10; height: 900 }
            Rectangle { id: target; width: 50; height: 20; color: Theme.accent }
        }
    }
}
)", QStringLiteral("app_chrome_test_sidepanel_scene.qml")));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* spin = split->property("spin").value<QQuickItem*>();
    auto* target = split->property("target").value<QQuickItem*>();
    QVERIFY(panel && spin && target);
    QQuickItem* bar = namedItem(panel, QStringLiteral("sidePanelTitleBar"));
    QQuickItem* ground = namedItem(panel, QStringLiteral("sidePanelTitleGround"));
    QQuickItem* title = namedItem(panel, QStringLiteral("sidePanelTitle"));
    QQuickItem* chevron = namedItem(panel, QStringLiteral("sidePanelChevron"));
    QQuickItem* rule = namedItem(panel, QStringLiteral("sidePanelTitleRule"));
    QQuickItem* scroll = namedItem(panel, QStringLiteral("sidePanelScroll"));
    QVERIFY(bar && ground && title && chevron && rule && scroll);
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    settle();

    // Frame and title bar.
    QCOMPARE(panel->width(), 420.0);
    QCOMPARE(bar->height(), 42.0);
    QCOMPARE(rule->y(), 41.0);
    QCOMPARE(title->x(), 14.0);
    QCOMPARE(chevron->width(), 16.0);
    QCOMPARE(chevron->x(), 420.0 - 12 - 16);
    QCOMPARE(chevron->property("name").toString(), QStringLiteral("chevron-right"));
    QCOMPARE(chevron->rotation(), 0.0);
    QCOMPARE(scroll->property("rightPadding").toReal(), 0.0);
    QCOMPARE(scroll->property("availableWidth").toReal(), 420.0);
    QCOMPARE(panel->property("availableWidth").toReal(), 420.0);
    QCOMPARE(scroll->y(), 42.0);
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const HeadRole role = headRoleFor(QLatin1String(step.look));
        const QFont font = title->property("font").value<QFont>();
        QVERIFY2(QFontInfo(font).family() == QLatin1String(role.family), qPrintable(tag + QFontInfo(font).family()));
        QVERIFY2(font.pixelSize() == role.titlePx, qPrintable(tag + QString::number(font.pixelSize())));
        QVERIFY2(int(font.weight()) == role.weight, qPrintable(tag + QString::number(int(font.weight()))));
        QVERIFY2((font.capitalization() == QFont::AllUppercase) == role.caps, qPrintable(tag));
        QVERIFY2(qAbs(font.letterSpacing() - role.spacing) < 0.02, qPrintable(tag));
        QCOMPARE(hex(title->property("color")), hex(m_theme->property("text")));
        QCOMPARE(hex(chevron->property("color")), hex(m_theme->property("dim")));
        QCOMPARE(hex(panel->property("color")), hex(m_theme->property("panel")));
        QCOMPARE(hex(rule->property("color")), hex(m_theme->property("border")));
        const QImage shot = m_window->grabWindow();
        // The panel's first column is its own ground: the SplitView handle,
        // left of it, is the only rule.
        QVERIFY2(hexAt(shot, panel, QPointF(0, 200)) == hex(m_theme->property("panel")), qPrintable(tag + QStringLiteral("frame column")));
        QVERIFY2(hexAt(shot, panel, QPointF(0, 20)) == hex(m_theme->property("panel")), qPrintable(tag + QStringLiteral("title column")));
        QVERIFY2(hexAt(shot, panel, QPointF(200, 41)) == hex(m_theme->property("border")), qPrintable(tag + QStringLiteral("title rule")));
        QVERIFY2(inkPixels(shot, title, QColor(hex(m_theme->property("text")))) > 0, qPrintable(tag + QStringLiteral("no title ink")));
        // Under the mouse.
        QTest::mouseMove(m_window, sceneCenter(bar).toPoint() + QPoint(2, 0));
        QTest::mouseMove(m_window, sceneCenter(bar).toPoint());
        settle();
        QVERIFY2(hex(ground->property("color")) == hex(m_theme->property("ctlHover")), qPrintable(tag + QStringLiteral("hover")));
        QVERIFY2(hex(chevron->property("color")) == hex(m_theme->property("text")), qPrintable(tag + QStringLiteral("hover chevron")));
        QTest::mouseMove(m_window, away);
        settle();
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // The tooltip strings follow the state.
    QQmlExpression tipText(qmlContext(bar), bar, QStringLiteral("ToolTip.text"));
    QCOMPARE(tipText.evaluate().toString(), QStringLiteral("Hide the overlay editor"));
    QQmlExpression tipDelay(qmlContext(bar), bar, QStringLiteral("ToolTip.delay"));
    QCOMPARE(tipDelay.evaluate().toInt(), 500);

    // A half-typed value, then a collapse by the title bar: nothing takes
    // the focus or commits.
    spin->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(spin->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_7);
    QTest::keyClick(m_window, Qt::Key_7);
    settle();
    const QPointF chevronAt = chevron->mapToScene(QPointF(8, 8));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(bar).toPoint());
    settle();
    QCOMPARE(panel->property("collapsed").toBool(), true);
    QCOMPARE(panel->width(), 40.0);
    QVERIFY(!scroll->isVisible());
    QVERIFY(!title->isVisible());
    QCOMPARE(chevron->rotation(), 180.0);
    QCOMPARE(chevron->mapToScene(QPointF(8, 8)), chevronAt); // same pointer position
    QCOMPARE(tipText.evaluate().toString(), QStringLiteral("Show the overlay editor"));
    QVERIFY2(spin->hasActiveFocus(), "the title bar took the focus");
    QCOMPARE(split->property("committed").toInt(), 0);
    // Expand from the strip.
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, chevronAt.toPoint());
    settle();
    QCOMPARE(panel->property("collapsed").toBool(), false);
    QCOMPARE(panel->width(), 420.0);
    QCOMPARE(split->property("committed").toInt(), 0);
    QCOMPARE(spin->property("value").toInt(), 24);
    QCOMPARE(spin->property("contentItem").value<QObject*>()->property("text").toString(), QStringLiteral("77"));
    QTest::keyClick(m_window, Qt::Key_Escape);

    // A dragged width survives collapse + expand; the minimum holds.
    QQuickItem* handle = nullptr;
    QObject* content = split->property("contentItem").value<QObject*>();
    for (QQuickItem* child : split->childItems())
        if (child != content && child->isVisible())
            handle = child;
    QVERIFY(handle);
    const auto drag = [&](int dx) {
        const QPoint from = sceneCenter(handle).toPoint();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 4; ++i)
            QTest::mouseMove(m_window, from + QPoint(dx * i / 4, 0));
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, from + QPoint(dx, 0));
        settle();
    };
    drag(-80);
    QCOMPARE(panel->width(), 500.0);
    panel->setProperty("collapsed", true);
    settle();
    QCOMPARE(panel->width(), 40.0);
    // Collapsed, the strip cannot be dragged wider (the maximum follows).
    drag(-200);
    QCOMPARE(panel->width(), 40.0);
    panel->setProperty("collapsed", false);
    settle();
    QCOMPARE(panel->width(), 500.0);
    drag(400);
    QCOMPARE(panel->width(), 300.0);
    panel->setProperty("collapsed", true);
    settle();
    panel->setProperty("collapsed", false);
    settle();
    QCOMPARE(panel->width(), 300.0);

    // ensureItemVisible: an item in the middle of the content lands 8 px
    // under the viewport's top (measured in the CONTENT, not in the panel:
    // the 42 px title bar is not part of it)...
    auto* filler = split->property("filler").value<QQuickItem*>();
    QObject* flickable = scroll->property("contentItem").value<QObject*>();
    QVERIFY(filler && flickable);
    QCOMPARE(flickable->property("contentY").toReal(), 0.0);
    QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(filler)));
    settle();
    QCOMPARE(filler->mapToItem(scroll, QPointF(0, 0)).y(), 8.0);
    // ...and the last one ends up inside the viewport without scrolling
    // past the end of the content.
    QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(target)));
    settle();
    const QPointF inView = target->mapToItem(scroll, QPointF(0, 0));
    QVERIFY2(inView.y() >= 0 && inView.y() + target->height() <= scroll->height(),
             qPrintable(QStringLiteral("target at y %1 in a %2 px view").arg(inView.y()).arg(scroll->height())));
    QCOMPARE(flickable->property("contentY").toReal(),
             flickable->property("contentHeight").toReal() - flickable->property("height").toReal());
    spin->window()->contentItem()->forceActiveFocus();
    settle();
}

// EmptyState: the canvas ground, a panel card with a 1 px border, the title
// in the heading role at titlePx, the hint dim at 12 px and wrapping, the
// primary button only with an action text.
void AppChromeTest::emptyStateWithAndWithoutAction()
{
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
Item {
    width: 900
    height: 300
    property alias withAction: a
    property alias without: b
    property int actions: 0
    EmptyState { id: a; x: 0; width: 600; height: 300; title: "No Dive Data Loaded"; actionText: "Import Dive Log"; onAction: parent.actions++ }
    EmptyState { id: b; x: 610; width: 220; height: 300; title: "No Dive Data Loaded"; hint: "Import a dive log to see the profile" }
}
)", QStringLiteral("app_chrome_test_empty_scene.qml")));
    QVERIFY(scene);
    auto* a = scene->property("withAction").value<QQuickItem*>();
    auto* b = scene->property("without").value<QQuickItem*>();
    QVERIFY(a && b);
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const HeadRole role = headRoleFor(QLatin1String(step.look));
        const QImage shot = m_window->grabWindow();
        for (QQuickItem* state : { a, b }) {
            QQuickItem* card = namedItem(state, QStringLiteral("emptyCard"));
            QQuickItem* title = namedItem(state, QStringLiteral("emptyTitle"));
            QVERIFY(card && title);
            QCOMPARE(hex(state->property("color")), hex(m_theme->property("canvas")));
            QCOMPARE(hex(card->property("color")), hex(m_theme->property("panel")));
            QCOMPARE(card->property("radius").toReal(), m_theme->property("radius").toReal());
            QObject* border = card->property("border").value<QObject*>();
            QCOMPARE(border->property("width").toReal(), 1.0);
            QCOMPARE(hex(border->property("color")), hex(m_theme->property("border")));
            const QFont font = title->property("font").value<QFont>();
            QVERIFY2(QFontInfo(font).family() == QLatin1String(role.family), qPrintable(tag + QFontInfo(font).family()));
            QVERIFY2(font.pixelSize() == role.titlePx && int(font.weight()) == role.weight, qPrintable(tag));
            QCOMPARE(hex(title->property("color")), hex(m_theme->property("text")));
            QVERIFY2(hexAt(shot, state, QPointF(4, 4)) == hex(m_theme->property("canvas")), qPrintable(tag + QStringLiteral("ground")));
            QVERIFY2(hexAt(shot, card, QPointF(card->width() / 2, 3)) == hex(m_theme->property("panel")), qPrintable(tag + QStringLiteral("card")));
            QVERIFY2(hexAt(shot, card, QPointF(card->width() / 2, 0)) == hex(m_theme->property("border")), qPrintable(tag + QStringLiteral("card edge")));
            // Centred.
            const QPointF c = card->mapToItem(state, QPointF(card->width() / 2, card->height() / 2));
            QVERIFY2(qAbs(c.x() - state->width() / 2) <= 0.5 && qAbs(c.y() - state->height() / 2) <= 0.5, qPrintable(tag + QStringLiteral("not centred")));
        }
        QQuickItem* hint = namedItem(b, QStringLiteral("emptyHint"));
        QVERIFY(hint);
        const QFont hf = hint->property("font").value<QFont>();
        QCOMPARE(QFontInfo(hf).family(), QStringLiteral("DejaVu Sans"));
        QCOMPARE(hf.pixelSize(), 12);
        QCOMPARE(hex(hint->property("color")), hex(m_theme->property("dim")));
    }
    // The button: only with an action text, primary, it emits action().
    QQuickItem* button = namedItem(a, QStringLiteral("emptyAction"));
    QQuickItem* noButton = namedItem(b, QStringLiteral("emptyAction"));
    QVERIFY(button && noButton);
    QVERIFY(button->isVisible());
    QVERIFY(!noButton->isVisible());
    QCOMPARE(button->property("highlighted").toBool(), true);
    QVERIFY(!namedItem(a, QStringLiteral("emptyHint"))->isVisible());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(button).toPoint());
    settle();
    QCOMPARE(scene->property("actions").toInt(), 1);
    // In a narrow area the hint wraps and the card stays inside.
    QQuickItem* hint = namedItem(b, QStringLiteral("emptyHint"));
    QVERIFY2(hint->property("lineCount").toInt() > 1, "the hint does not wrap in a 220 px area");
    QQuickItem* card = namedItem(b, QStringLiteral("emptyCard"));
    QVERIFY(card->x() >= 0 && card->x() + card->width() <= b->width());
}

// main.qml cannot be loaded here: source pins. Tabs 0 and 1 use the one
// SidePanel component under the ids the What's New "Show me" flow reads,
// with no frame border of their own; the Dive Profile placeholder is an
// EmptyState on the canvas ground; every outside reader names a member that
// exists.
void AppChromeTest::tabsZeroAndOneShareTheSidePanel()
{
    bool ok = false;
    const QString main = codeOfFile(QStringLiteral(APP_QML_DIR "/main.qml"), &ok);
    QVERIFY(ok);
    const QString panelCode = codeOfFile(QStringLiteral(APP_QML_DIR "/SidePanel.qml"), &ok);
    QVERIFY(ok);
    const QString editorCode = codeOfFile(QStringLiteral(APP_QML_DIR "/OverlayEditor.qml"), &ok);
    QVERIFY(ok);

    // The block of `SidePanel {` that holds `id: <id>`, braces matched.
    const auto panelBlock = [&](const QString& id) -> QString {
        for (qsizetype at = main.indexOf(QLatin1String("SidePanel {")); at >= 0;
             at = main.indexOf(QLatin1String("SidePanel {"), at + 1)) {
            const qsizetype open = main.indexOf(QLatin1Char('{'), at);
            int depth = 0;
            for (qsizetype i = open; i < main.size(); ++i) {
                if (main.at(i) == QLatin1Char('{'))
                    ++depth;
                else if (main.at(i) == QLatin1Char('}') && --depth == 0) {
                    const QString block = main.mid(at, i - at + 1);
                    if (block.contains(QStringLiteral("id: ") + id + QLatin1Char('\n')))
                        return block;
                    break;
                }
            }
        }
        return {};
    };
    const QString tab0 = panelBlock(QStringLiteral("overlayEditorPanel"));
    const QString tab1 = panelBlock(QStringLiteral("profileEditorPanel"));
    QVERIFY2(!tab0.isEmpty(), "tab 0's sidebar is not a SidePanel with id overlayEditorPanel");
    QVERIFY2(!tab1.isEmpty(), "tab 1's sidebar is not a SidePanel with id profileEditorPanel");
    // chunk 6: the Video Inspector is the third SidePanel (tab 2).
    const QString tab2 = panelBlock(QStringLiteral("videoInspectorPanel"));
    QVERIFY2(!tab2.isEmpty(), "tab 2's sidebar is not a SidePanel with id videoInspectorPanel");
    QCOMPARE(main.count(QLatin1String("SidePanel {")), 3);
    QVERIFY2(tab2.contains(QLatin1String("VideoInspector {")) && tab2.contains(QLatin1String("id: videoInspector\n")), qPrintable(tab2));
    QVERIFY2(tab2.contains(QLatin1String("title: qsTr(\"Video Inspector\")")), "tab 2's panel title changed");
    QVERIFY2(tab2.contains(QLatin1String("showTip: qsTr(\"Show the video inspector\")"))
                 && tab2.contains(QLatin1String("hideTip: qsTr(\"Hide the video inspector\")")), "tab 2's panel tips changed");
    QVERIFY2(tab2.contains(QLatin1String("initialWidth: 400")) && tab2.contains(QLatin1String("minimumExpandedWidth: 280")), "tab 2's widths changed");
    QVERIFY2(tab2.contains(QLatin1String("width: videoInspectorPanel.availableWidth")), "the video inspector is not sized by its panel");
    QVERIFY2(!tab2.contains(QLatin1String("border.width")) && !tab2.contains(QLatin1String("anchors.margins")), "tab 2's sidebar draws a frame of its own");
    QVERIFY2(!tab2.contains(QLatin1String("visible:")), "the Video Inspector is gated on something again");
    // the four inputs and the two outputs main.qml wires
    for (const char* line : { "videoClip: clipList.activeClip", "dive: mainWindow.currentDive",
                              "videoOffset: timelineView.timeline ? timelineView.timeline.videoOffset : 0",
                              "videoPositionSeconds: videoSyncPlayer.videoPositionSeconds",
                              "timelineView.timeline.videoOffset = offset", "onProfileApplied: function(profileName, clipCount)" })
        QVERIFY2(tab2.contains(QLatin1String(line)), line);
    // ...and the profile-applied toast names the profile
    static const QRegularExpression profileToast(QStringLiteral(
        R"re(toast\.show\(qsTr\("Applied camera profile \\"%1\\" to %n clip\(s\)\.", "", clipCount\)\s*\.arg\(profileName\)\))re"));
    QVERIFY2(tab2.count(profileToast) == 1, "the profile-applied toast no longer reads: Applied camera profile \"<name>\" to N clip(s).");
    // nothing of the hand-made frame is left
    for (const char* gone : { "videoInspectorScroll", "videoInspectorHeaderMouse", "function ensureItemVisible" })
        QVERIFY2(!main.contains(QLatin1String(gone)), gone);
    QVERIFY2(tab0.contains(QLatin1String("OverlayEditor {")) && tab0.contains(QLatin1String("id: overlayEditor\n")), qPrintable(tab0));
    QVERIFY2(tab1.contains(QLatin1String("ProfileEditor {")), qPrintable(tab1));
    QVERIFY2(tab0.contains(QLatin1String("initialWidth: 420")) && tab0.contains(QLatin1String("minimumExpandedWidth: 300")), "tab 0's widths changed");
    QVERIFY2(tab1.contains(QLatin1String("initialWidth: 400")) && tab1.contains(QLatin1String("minimumExpandedWidth: 280")), "tab 1's widths changed");
    for (const QString& block : { tab0, tab1, panelCode })
        QVERIFY2(!block.contains(QLatin1String("border.width")) && !block.contains(QLatin1String("anchors.margins")),
                 "a sidebar draws a frame of its own again (the SplitView handle is the one rule)");
    QVERIFY2(tab0.contains(QLatin1String("width: overlayEditorPanel.availableWidth")), "the overlay editor is not sized by its panel");
    QVERIFY2(tab1.contains(QLatin1String("width: profileEditorPanel.availableWidth")), "the profile editor is not sized by its panel");

    // The Dive Profile preview area: canvas ground, an EmptyState with
    // today's sentence, and the frame round the painted picture.
    const qsizetype area = main.indexOf(QLatin1String("id: profilePreviewArea"));
    QVERIFY(area > 0);
    const QString preview = main.mid(area, main.indexOf(QLatin1String("id: profileEditorPanel"), area) - area);
    QVERIFY2(preview.contains(QLatin1String("color: Theme.canvas")), "the profile preview is not on the canvas ground");
    static const QRegularExpression placeholder(QStringLiteral(
        "EmptyState \\{[^}]*title: qsTr\\(\"No Dive Data Loaded\"\\)[^}]*hint: qsTr\\(\"Import a dive log to see the profile\"\\)"));
    QVERIFY2(preview.contains(placeholder), "the Dive Profile placeholder is not the EmptyState");
    QVERIFY2(!preview.contains(QLatin1String("actionText")), "the Dive Profile placeholder gained a button");
    QVERIFY2(preview.contains(QLatin1String("id: profileImageFrame")) && preview.contains(QLatin1String("border.color: Theme.dim"))
                 && preview.contains(QLatin1String("paintedWidth")),
             "no dim frame round the painted profile picture");
    // (through profilePreviewFrame.visible = a dive is loaded: a second
    // binding on mainWindow.hasActiveDive would add one more teardown error.)
    QVERIFY2(preview.contains(QLatin1String("visible: profilePreviewFrame.visible && shown.paintedWidth > 0 && shown.paintedHeight > 0")),
             "the profile picture's frame is not shown with a dive and a painted picture");
    static const QRegularExpression frameDiveBinding(QStringLiteral(
        "id: profilePreviewFrame\\b[^}]*\\bvisible: mainWindow\\.hasActiveDive\\s*\\n"));
    QVERIFY2(preview.contains(frameDiveBinding), "the profile preview box is not tied to a loaded dive");
    // The frame follows where PreserveAspectFit really paints: the centring
    // offset truncated to a whole pixel (an untruncated centre left a 1-2 px
    // gap of canvas on the right and bottom; measured in the real app).
    QVERIFY2(preview.contains(QLatin1String("nearX: boxX + Math.trunc((profilePreviewImage.width - shown.paintedWidth) / 2)"))
                 && preview.contains(QLatin1String("nearY: boxY + Math.trunc((profilePreviewImage.height - shown.paintedHeight) / 2)")),
             "the profile frame no longer follows the truncated centring offset");
    static const QRegularExpression placeholderShown(QStringLiteral("EmptyState \\{[^}]*visible: !mainWindow\\.hasActiveDive\\s*\\n"));
    QVERIFY2(preview.contains(placeholderShown), "the Dive Profile placeholder is not shown exactly while there is no dive");
    // The canvas: refreshes only as tab 0, and its empty state's button
    // opens the import dialog.
    static const QRegularExpression canvasWiring(QStringLiteral(
        "OverlayCanvas \\{[^}]*tabActive: contentTabs\\.currentIndex === 0\\s*\\n[^}]*onImportRequested: importDiveLogFileDialog\\.open\\(\\)"));
    QVERIFY2(main.contains(canvasWiring), "the overlay canvas lost its tabActive binding or its Import wiring");

    // The readers outside the two blocks (What's New "Show me") name
    // members that exist.
    QVERIFY2(main.contains(QLatin1String("overlayEditorPanel.collapsed = false")), "Show me no longer expands the overlay editor");
    // The flash scrolls the panel itself, once the layout has settled
    // (showMeFlashWaitsForTheLayout): main.qml must hand it the panel, and
    // must not scroll or measure from Qt.callLater again.
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(item, overlayEditorPanel)")), "Show me no longer scrolls to its target");
    QVERIFY2(!main.contains(QLatin1String(".ensureItemVisible(")), "main.qml scrolls to a Show me target itself, before the layout");
    // Without a dive the timeline view is hidden: its pane is the target.
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(timelineArea)")), "Show me no longer flashes the timeline pane");
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(profileEditorPanel)")), "Show me no longer flashes the profile editor");
    QVERIFY2(main.contains(QLatin1String("overlayEditor.showMeTarget(target)")), "Show me no longer asks the editor for its target");
    QVERIFY2(!main.contains(QLatin1String("overlayEditorScroll")) && !main.contains(QLatin1String("profileEditorScroll")),
             "main.qml names a scroll view that no longer exists");
    QVERIFY2(panelCode.contains(QLatin1String("property bool collapsed")), "SidePanel has no `collapsed`");
    QVERIFY2(panelCode.contains(QLatin1String("function ensureItemVisible(item)")), "SidePanel has no ensureItemVisible()");
    QVERIFY2(panelCode.contains(QLatin1String("rightPadding: 0")), "the sidebar's scroll view keeps the style's lane");
    QVERIFY2(editorCode.contains(QLatin1String("function showMeTarget(")), "OverlayEditor has no showMeTarget()");
}

// ── chunk 5: the Overlay Editor, the Cells list, the edit canvas ──

namespace {

// A QML stand-in for every OverlayGenerator member OverlayEditor, CellsPanel
// and InteractiveOverlayPreview read. `customId` names the one cell with
// custom font / colour / shadow (the override badges).
const char kEditorGeneratorStub[] = R"QML(QtObject {
        property bool showDepth: true; property bool showTemperature: false; property bool showTime: true
        property bool showGas: false; property bool showCNS: false; property bool showMeanDepth: false
        property bool showMaxDepth: false; property bool showNDL: true; property bool showTTS: false
        property bool showStopDepth: false; property bool showStopTime: false
        property bool showPO2Cell1: false; property bool showPO2Cell2: false; property bool showPO2Cell3: false
        property bool showCompositePO2: false; property bool showCircuitMode: false; property bool showPressure: true
        property string selectedCellId: ""
        property string customId: ""
        // The same answer for a cell named here, but changed IN PLACE (no
        // notify): the real invokables are plain C++ calls a binding cannot
        // follow, so only the generator's signals can refresh their readers.
        property var quiet: ({ customId: "" })
        property bool snapToGrid: true; property int gridSpacing: 10; property bool showGrid: false
        property string templatePath: ""; property real templateWidth: 640; property real templateHeight: 120
        property font font: Qt.font({ pointSize: 12 })
        property color labelColor: "#ffffff"; property color valueColor: "#ffffff"
        property bool showLabel: true
        property bool shadowEnabled: false; property int shadowType: 0; property color shadowColor: "#000000"
        property int shadowSize: 2; property real shadowOpacity: 0.7
        property real backgroundOpacity: 1.0
        property bool hasPrimaryColor: false; property color primaryColor: "#000000"
        property bool hasSecondaryColor: false; property color secondaryColor: "#000000"
        signal cellsChanged(); signal cellLayoutChanged(); signal templateChanged()
        signal shadowChanged(); signal colorSchemeChanged()
        // As the real generator: ONE signal for the five shadow properties
        // (OverlayEditor refreshes its shadow rows from it, nothing else).
        onShadowEnabledChanged: shadowChanged()
        onShadowTypeChanged: shadowChanged()
        onShadowColorChanged: shadowChanged()
        onShadowSizeChanged: shadowChanged()
        onShadowOpacityChanged: shadowChanged()
        function cellDisplayName(id) { return "name:" + id }
        function getCellFont(id) { return font }
        function getCellLabelColor(id) { return labelColor }
        function getCellValueColor(id) { return valueColor }
        function getCellHasCustomFont(id) { return id === customId || id === quiet.customId }
        function getCellHasCustomLabelColor(id) { return id === customId || id === quiet.customId }
        function getCellHasCustomValueColor(id) { return false }
        function getCellShowLabel(id) { return true }
        function getCellHasCustomShowLabel(id) { return false }
        function getCellShadowEnabled(id) { return shadowEnabled }
        function getCellShadowType(id) { return 0 }
        function getCellShadowColor(id) { return shadowColor }
        function getCellShadowSize(id) { return 2 }
        function getCellShadowOpacity(id) { return 0.7 }
        function getCellHasCustomShadow(id) { return id === customId || id === quiet.customId }
        function getCellHAlign(id) { return 0 }
        function getCellVAlign(id) { return 0 }
        function getCellHasFixedSize(id) { return false }
        function setCellFont(id, f) {}
        function setCellShadow(id, e, t, c, s, o) {}
        function getAvailableTemplates() { return ["CCR Tek Rugged", "OC Tek"] }
        function indexOfTemplatePath(p) { return 0 }
        function getTemplatePath(i) { return "" }
        function loadTemplateFromFile(p) { return true }
        function refreshTemplateList() {}
        property var calls: []
        function clearColorScheme() { calls.push("clearColorScheme") }
        function resetCellFont(id) { calls.push("resetCellFont:" + id) }
        function resetCellLabelColor(id) { calls.push("resetCellLabelColor:" + id) }
        function resetCellValueColor(id) { calls.push("resetCellValueColor:" + id) }
        function resetCellShowLabel(id) { calls.push("resetCellShowLabel:" + id) }
        function resetCellShadow(id) { calls.push("resetCellShadow:" + id) }
        function cellCount() { return 1 }
        function initializeDefaultCellLayout(d) {}
        function adjustTankCellVisibility(d) {}
        function setCellTypeVisible(id, v) {}
        function setPressureCellsVisible(v, d) {}
    })QML";

// The real OverlayEditor as main.qml nests it: SplitView -> SidePanel ->
// its ScrollView -> the editor at the panel's available width.
QByteArray editorSceneQml()
{
    return QByteArray("import QtQuick\nimport QtQuick.Controls\nimport UnabaraTheme\n"
                      "SplitView {\n"
                      "    width: 1000\n"
                      "    height: 1000\n"
                      "    orientation: Qt.Horizontal\n"
                      "    property alias panel: panel\n"
                      "    property alias editor: editor\n"
                      "    function setPanelWidth(w) { panel.SplitView.preferredWidth = w }\n"
                      "    Rectangle { SplitView.fillWidth: true; SplitView.minimumWidth: 300; color: Theme.canvas }\n"
                      "    SidePanel {\n"
                      "        id: panel\n"
                      "        title: \"Overlay Editor\"\n"
                      "        initialWidth: 420\n"
                      "        minimumExpandedWidth: 300\n"
                      "        OverlayEditor {\n"
                      "            id: editor\n"
                      "            width: panel.availableWidth\n"
                      "            generator: ") + kEditorGeneratorStub + "\n"
           "        }\n"
           "    }\n"
           "}\n";
}

} // namespace

// The `config` OverlayEditor and CollapsibleSection read (the C++ ConfigStub
// has no section store): a child context of the engine's, made once.
QQmlContext* AppChromeTest::editorContext()
{
    if (!m_editorContext) {
        m_editorConfig = create("import QtQuick\nQtObject {\n"
                                "    property int unitSystem: 0\n"
                                "    property string activeTemplatePath: \"\"\n"
                                "    property string templateDirectory: \"\"\n"
                                "    property var recentColors: []\n"
                                "    function addRecentColor(c) { recentColors = [String(c)].concat(recentColors) }\n"
                                "    function sectionExpanded(k, d) { return d }\n"
                                "    function setSectionExpanded(k, e) {}\n}\n");
        if (m_editorConfig)
            m_editorConfig->setParent(this);
        m_editorContext = new QQmlContext(m_engine->rootContext(), this);
        m_editorContext->setContextProperty(QStringLiteral("config"), m_editorConfig);
    }
    return m_editorContext;
}

// The editor scene, every section opened (they start collapsed).
QQuickItem* AppChromeTest::createEditorScene()
{
    QQuickItem* split = createScene(editorSceneQml(), QStringLiteral("app_chrome_test_editor_scene.qml"), editorContext());
    if (!split)
        return nullptr;
    auto* editor = split->property("editor").value<QQuickItem*>();
    for (QQuickItem* it : descendants(editor))
        if (it->property("settingsKey").isValid() && it->property("expanded").isValid())
            QMetaObject::invokeMethod(it, "expandNow");
    settle();
    return split;
}

// Tab and Shift+Tab walk every control of the editor, also the ones scrolled
// out of the sidebar's view: the panel must follow, or the user types into
// something they cannot see. Only keyboard focus scrolls (a click lands on
// a control that is in view already; moving the content under the pointer
// during a press would be a bug of its own).
void AppChromeTest::sidePanelFollowsKeyboardFocus()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    split->setHeight(420);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    editor->property("generator").value<QObject*>()->setProperty("selectedCellId", QStringLiteral("depth"));
    settle();
    QQuickItem* scroll = namedItem(panel, QStringLiteral("sidePanelScroll"));
    QVERIFY(scroll);
    auto* flickable = scroll->property("contentItem").value<QQuickItem*>();
    QVERIFY(flickable);
    QVERIFY2(flickable->property("contentHeight").toReal() > 3 * flickable->height(), "the editor does not overflow the panel");
    const auto sceneRect = [](QQuickItem* it) { return it->mapRectToScene(QRectF(0, 0, it->width(), it->height())); };
    // The control that holds the focus: the active focus item, or the
    // control it belongs to (a SpinBox's text field).
    const auto focused = [&]() -> QQuickItem* {
        for (QQuickItem* it = m_window->activeFocusItem(); it; it = it->parentItem()) {
            if (it == editor)
                return nullptr;
            if (it->property("focusReason").isValid())
                return editor->isAncestorOf(it) ? it : nullptr;
        }
        return nullptr;
    };
    const auto inView = [&](QQuickItem* control) {
        return sceneRect(scroll).contains(sceneRect(control));
    };
    const auto describe = [&](QQuickItem* control) {
        const QRectF r = sceneRect(control);
        const QRectF v = sceneRect(scroll);
        return QStringLiteral("%1 \"%2\" y %3..%4, view y %5..%6, contentY %7")
                .arg(QString::fromLatin1(control->metaObject()->className()),
                     control->property("text").toString())
                .arg(r.top()).arg(r.bottom()).arg(v.top()).arg(v.bottom())
                .arg(flickable->property("contentY").toReal());
    };

    // Start on the first tab stop of the editor, as Tab would reach it.
    QQuickItem* first = nullptr;
    for (QQuickItem* it : descendants(editor))
        if (!first && it->isVisible() && it->activeFocusOnTab() && it->property("focusReason").isValid()
                && it->isEnabled())
            first = it;
    QVERIFY(first);
    first->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QCOMPARE(focused(), first);

    // Forward through the whole editor.
    QList<QQuickItem*> stops { first };
    for (int i = 0; i < 80; ++i) {
        QTest::keyClick(m_window, Qt::Key_Tab);
        settle();
        QQuickItem* control = focused();
        if (!control)
            break;                      // left the editor
        stops << control;
        QVERIFY2(inView(control), qPrintable(QStringLiteral("Tab %1: not in view: ").arg(i + 1) + describe(control)));
    }
    QVERIFY2(stops.size() >= 15, qPrintable(QString::number(stops.size())));
    QVERIFY2(flickable->property("contentY").toReal() > flickable->height(), "the panel never scrolled");

    // And back: the last stop again, then Shift+Tab up to the first.
    stops.last()->forceActiveFocus(Qt::BacktabFocusReason);
    settle();
    for (int i = stops.size() - 2; i >= 0; --i) {
        QTest::keyClick(m_window, Qt::Key_Backtab);
        settle();
        QQuickItem* control = focused();
        QVERIFY2(control, qPrintable(QStringLiteral("Shift+Tab left the editor at stop %1").arg(i)));
        QVERIFY2(inView(control), qPrintable(QStringLiteral("Shift+Tab to stop %1: not in view: ").arg(i) + describe(control)));
    }
    QCOMPARE(focused(), first);

    // A control already in view: Tab onto it moves nothing.
    const qreal before = flickable->property("contentY").toReal();
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY(focused() && inView(focused()));
    QCOMPARE(flickable->property("contentY").toReal(), before);

    // Focus that is not the keyboard's (a click, a script) scrolls nothing.
    flickable->setProperty("contentY", 0.0);
    settle();
    QVERIFY(!inView(stops.last()));
    stops.last()->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QCOMPARE(focused(), stops.last());
    QCOMPARE(flickable->property("contentY").toReal(), 0.0);
}

// What's New "Show me" reveals its target (tab, sidebar, section) and frames
// it in the same breath, so the frame must be placed AFTER the layout has
// taken the reveal in. Measured too early (Qt.callLater runs before the
// layout pass): a control in a section that was closed lay beyond the OLD
// scroll range, so the panel could not reach it and the frame was drawn
// outside the sidebar; and a panel on a tab that had never been shown was
// framed at its unlaid-out size, a thin line.
void AppChromeTest::showMeFlashWaitsForTheLayout()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> scene(createScene(QByteArray(
        "import QtQuick\nimport QtQuick.Controls\nimport QtQuick.Layouts\nimport UnabaraTheme\n"
        "Item {\n"
        "    width: 1000\n"
        "    height: 200\n"
        "    property alias panel: panel\n"
        "    property alias editor: editor\n"
        "    property alias secondPanel: secondPanel\n"
        "    property alias flash: flash\n"
        "    function showMe(name) {\n"
        "        var item = editor.showMeTarget(name)\n"
        "        flash.flash(item, panel)\n"
        "        return item\n"
        "    }\n"
        "    function showSecondTab() {\n"
        "        tabs.currentIndex = 1\n"
        "        flash.flash(secondPanel)\n"
        "    }\n"
        "    property alias grower: grower\n"
        "    function showGrowing() {\n"
        "        grow.start()\n"
        "        flash.flash(grower)\n"
        "    }\n"
        "    StackLayout {\n"
        "        id: tabs\n"
        "        anchors.fill: parent\n"
        "        SplitView {\n"
        "            orientation: Qt.Horizontal\n"
        "            Rectangle { SplitView.fillWidth: true; SplitView.minimumWidth: 300; color: Theme.canvas }\n"
        "            SidePanel {\n"
        "                id: panel\n"
        "                title: \"Overlay Editor\"\n"
        "                initialWidth: 420\n"
        "                minimumExpandedWidth: 300\n"
        "                OverlayEditor {\n"
        "                    id: editor\n"
        "                    width: panel.availableWidth\n"
        "                    generator: ") + kEditorGeneratorStub + "\n"
        "                }\n"
        "            }\n"
        "        }\n"
        "        SplitView {\n"
        "            orientation: Qt.Horizontal\n"
        "            Rectangle { SplitView.fillWidth: true; SplitView.minimumWidth: 300; color: Theme.canvas }\n"
        "            SidePanel { id: secondPanel; title: \"Profile Editor\"; initialWidth: 400; Item { implicitHeight: 100 } }\n"
        "        }\n"
        "    }\n"
        "    Rectangle {\n"
        "        id: grower\n"
        "        x: 20; y: 20; width: 100; height: 10\n"
        "        color: Theme.accent\n"
        "        NumberAnimation on height { id: grow; running: false; from: 10; to: 150; duration: 300 }\n"
        "    }\n"
        "    ShowMeFlash { id: flash }\n"
        "}\n", QStringLiteral("app_chrome_test_showme_scene.qml"), editorContext()));
    QVERIFY(scene);
    auto* panel = scene->property("panel").value<QQuickItem*>();
    auto* secondPanel = scene->property("secondPanel").value<QQuickItem*>();
    auto* flash = scene->property("flash").value<QQuickItem*>();
    QVERIFY(panel && secondPanel && flash);
    settle();
    QQuickItem* scroll = namedItem(panel, QStringLiteral("sidePanelScroll"));
    QVERIFY(scroll);
    const auto sceneRect = [](QQuickItem* it) { return it->mapRectToScene(QRectF(0, 0, it->width(), it->height())); };
    // The frame: the target's rectangle grown by 3 px, cut at the window.
    const auto frameOf = [&](QQuickItem* target) {
        return sceneRect(target).adjusted(-3, -3, 3, 3)
                .intersected(QRectF(0, 0, m_window->width(), m_window->height()));
    };

    // What the app's event loop does between a click and the next frame:
    // queued calls (Qt.callLater) run, the layout pass has not. A flash that
    // measures from a queued call has measured by the end of this.
    const auto queuedCallsOnly = [] {
        for (int i = 0; i < 4; ++i)
            QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    };

    // Every section closed, a short window: the Template selector lies
    // beyond the scroll range the panel has before its section opens.
    QVariant shown;
    QVERIFY(QMetaObject::invokeMethod(scene.data(), "showMe", Q_RETURN_ARG(QVariant, shown),
                                      Q_ARG(QVariant, QStringLiteral("template_selector"))));
    auto* selector = shown.value<QQuickItem*>();
    QVERIFY(selector);
    queuedCallsOnly();
    QTRY_VERIFY(flash->isVisible());
    const QRectF view = sceneRect(scroll);
    const QRectF target = sceneRect(selector);
    QVERIFY2(view.contains(target),
             qPrintable(QStringLiteral("the selector (y %1..%2) is not inside the sidebar's view (y %3..%4)")
                            .arg(target.top()).arg(target.bottom()).arg(view.top()).arg(view.bottom())));
    QCOMPARE(sceneRect(flash), frameOf(selector));
    QTRY_VERIFY_WITH_TIMEOUT(!flash->isVisible(), 4000);

    // A panel on a tab shown for the first time: framed at its laid-out
    // size (the whole height of the scene), not as a line.
    QVERIFY(QMetaObject::invokeMethod(scene.data(), "showSecondTab"));
    queuedCallsOnly();
    QTRY_VERIFY(flash->isVisible());
    QCOMPARE(secondPanel->height(), 200.0);
    QCOMPARE(sceneRect(flash), frameOf(secondPanel));
    QTRY_VERIFY_WITH_TIMEOUT(!flash->isVisible(), 4000);

    // A target still changing size when it is revealed (a section whose
    // content arrives over several frames, a slide): framed where it ends
    // up, not where the first frame found it.
    auto* grower = scene->property("grower").value<QQuickItem*>();
    QVERIFY(grower);
    QVERIFY(QMetaObject::invokeMethod(scene.data(), "showGrowing"));
    QTRY_VERIFY(flash->isVisible());
    QCOMPARE(grower->height(), 150.0);
    QCOMPARE(sceneRect(flash), frameOf(grower));
    QTRY_VERIFY_WITH_TIMEOUT(!flash->isVisible(), 4000);
}

// Every "showMe" target the release notes name is one main.qml's handler
// knows: an unknown name closes the notes and shows nothing. And the three
// Video-tab targets go where their entries point — the clip strip, and the
// Sync and Colour sections of the Video Inspector (opened, scrolled to and
// framed like the overlay editor's sections). Both are on the Video tab
// with or without a dive, so the targets need no fallback.
void AppChromeTest::showMeTargetsOfTheReleaseNotesAreHandled()
{
    QFile notes(QStringLiteral(APP_QML_DIR "/../../../resources/whatsnew.json"));
    QVERIFY(notes.open(QIODevice::ReadOnly));
    const QString json = QString::fromUtf8(notes.readAll());
    bool ok = false;
    const QString main = codeOfFile(QStringLiteral(APP_QML_DIR "/main.qml"), &ok);
    QVERIFY(ok);
    const QString inspector = codeOfFile(QStringLiteral(APP_QML_DIR "/VideoInspector.qml"), &ok);
    QVERIFY(ok);

    static const QRegularExpression showMeRx(QStringLiteral("\"showMe\":\\s*\"([^\"]*)\""));
    QStringList targets;
    for (QRegularExpressionMatchIterator it = showMeRx.globalMatch(json); it.hasNext();) {
        const QString name = it.next().captured(1);
        if (!name.isEmpty() && !targets.contains(name))
            targets << name;
    }
    QVERIFY2(targets.size() >= 10, qPrintable(targets.join(QLatin1Char(' '))));
    QStringList unhandled;
    for (const QString& name : std::as_const(targets))
        if (!main.contains(QStringLiteral("case \"%1\":").arg(name)))
            unhandled << name;
    QVERIFY2(unhandled.isEmpty(), qPrintable(QStringLiteral("main.qml has no case for: ") + unhandled.join(QStringLiteral(", "))));

    // Which entry points where.
    const auto targetOf = [&json](const QString& title) {
        const qsizetype at = json.indexOf(QStringLiteral("\"title\": \"%1\"").arg(title));
        if (at < 0)
            return QString();
        return showMeRx.match(json, at).captured(1);
    };
    QCOMPARE(targetOf(QStringLiteral("Multiple videos per dive")), QStringLiteral("clip_strip"));
    QCOMPARE(targetOf(QStringLiteral("Underwater colour correction, linked to your depth")), QStringLiteral("video_colour_section"));
    QCOMPARE(targetOf(QStringLiteral("Your video sync is remembered")), QStringLiteral("video_sync_section"));

    // The wiring in main.qml and the Video Inspector's side of it.
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(clipStrip)")), "the clip strip target is gone");
    // The strip and the inspector are shown without a dive too (their
    // blocks carry no dive gate); only ADDING a video needs a dive, and the
    // strip's "+" says so instead of opening the file dialog.
    static const QRegularExpression stripBlock(QStringLiteral("ClipStrip \\{[^}]*\\}"));
    const QString strip = stripBlock.match(main).captured(0);
    QVERIFY2(strip.contains(QLatin1String("id: clipStrip")), "no ClipStrip block");
    QVERIFY2(!strip.contains(QLatin1String("visible:")), "the clip strip is gated again");
    QVERIFY2(strip.contains(QLatin1String("diveLoaded: mainWindow.hasActiveDive")), "the clip strip no longer knows whether a dive is loaded");
    const qsizetype panelAt = main.indexOf(QLatin1String("id: videoInspectorPanel"));
    QVERIFY(panelAt > 0);
    // (the panel block itself is pinned in tabsZeroAndOneShareTheSidePanel: no `visible:` in it.)
    QVERIFY2(main.contains(QLatin1String("toast.show(qsTr(\"Import a dive log before adding videos.\"))")), "no gate left on adding a video");
    QCOMPARE(main.count(QLatin1String("importVideoFileDialog.open()")), 2);     // the Import menu (disabled without a dive), the strip's gated "+"
    const QString stripCode = codeOfFile(QStringLiteral(APP_QML_DIR "/ClipStrip.qml"), &ok);
    QVERIFY(ok);
    QVERIFY2(stripCode.contains(QLatin1String("property bool diveLoaded")), "ClipStrip has no diveLoaded");
    QVERIFY2(main.contains(QLatin1String("videoInspector.showMeTarget(target)")), "Show me no longer asks the Video Inspector for its target");
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(section, videoInspectorPanel)")), "Show me no longer scrolls the Video Inspector");
    QVERIFY2(main.contains(QLatin1String("videoInspectorPanel.collapsed = false")), "Show me no longer expands the Video Inspector");
    QVERIFY2(inspector.contains(QLatin1String("function showMeTarget(")), "VideoInspector has no showMeTarget()");
    for (const char* name : { "video_sync_section", "video_colour_section" })
        QVERIFY2(inspector.contains(QStringLiteral("case \"%1\":").arg(QLatin1String(name))), name);
}

// EmptyState's "Quick import": the recently opened dives as link rows under
// the button — a caption, then per dive its name in the accent colour over
// a dim detail line. A click, or Space on the focused row, asks for that
// dive; a dive whose file is gone is listed but cannot be chosen. No list,
// no caption (the card is then exactly the one tested above).
void AppChromeTest::emptyStateQuickImportList()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
Item {
    width: 900
    height: 520
    property alias state: a
    property alias bare: b
    property var chosen: []
    EmptyState {
        id: a; x: 0; width: 600; height: 520
        title: "No Dive Data Loaded"; actionText: "Import Dive Log"
        recentItems: [
            { name: "Dive #443", detail: "Monastery Beach · 2/28/26 9:14 AM · 2026-02-28-Monastery_Beach.ssrf", available: true },
            { name: "", detail: "old.uddf", available: true },
            { name: "Dive #7", detail: "a very long site name that goes on and on and on and on and on and on · gone-with-a-very-long-file-name-indeed.ssrf", available: false }
        ]
        onRecentChosen: function(index) { parent.chosen = parent.chosen.concat([index]) }
    }
    EmptyState { id: b; x: 610; width: 280; height: 520; title: "No Dive Data Loaded"; actionText: "Import Dive Log" }
}
)", QStringLiteral("app_chrome_test_empty_recent_scene.qml")));
    QVERIFY(scene);
    auto* state = scene->property("state").value<QQuickItem*>();
    auto* bare = scene->property("bare").value<QQuickItem*>();
    QVERIFY(state && bare);
    settle();
    QQuickItem* card = namedItem(state, QStringLiteral("emptyCard"));
    QQuickItem* button = namedItem(state, QStringLiteral("emptyAction"));
    QQuickItem* caption = namedItem(state, QStringLiteral("emptyRecentCaption"));
    QVERIFY(card && button && caption);
    const QList<QQuickItem*> rows = namedItems(state, QStringLiteral("emptyRecentRow"));
    QCOMPARE(rows.size(), 3);

    // Without a list: no caption, no row, and the card of the plain state.
    QVERIFY(namedItems(bare, QStringLiteral("emptyRecentRow")).isEmpty());
    QVERIFY(!namedItem(bare, QStringLiteral("emptyRecentCaption"))->isVisible());
    QVERIFY(namedItem(bare, QStringLiteral("emptyCard"))->height() < card->height());

    // Layout: caption under the button, rows under the caption in list
    // order, everything inside the card, the card inside the area and
    // still centred.
    QVERIFY(caption->isVisible());
    QCOMPARE(caption->property("text").toString(), QStringLiteral("Quick import"));
    const auto top = [&](QQuickItem* it) { return it->mapToItem(state, QPointF(0, 0)).y(); };
    QVERIFY(top(caption) >= top(button) + button->height());
    qreal previousBottom = top(caption) + caption->height();
    const QRectF cardRect = card->mapRectToItem(state, QRectF(0, 0, card->width(), card->height()));
    for (QQuickItem* row : rows) {
        QVERIFY(row->isVisible());
        QVERIFY2(top(row) >= previousBottom, "rows overlap");
        previousBottom = top(row) + row->height();
        QVERIFY2(cardRect.contains(row->mapRectToItem(state, QRectF(0, 0, row->width(), row->height()))), "a row leaves the card");
    }
    QVERIFY(cardRect.left() >= 0 && cardRect.right() <= state->width() && cardRect.top() >= 0 && cardRect.bottom() <= state->height());
    QVERIFY(qAbs(cardRect.center().x() - state->width() / 2) <= 0.5 && qAbs(cardRect.center().y() - state->height() / 2) <= 0.5);
    QVERIFY2(card->width() <= 560, qPrintable(QStringLiteral("a long detail widens the card to %1").arg(card->width())));

    // Texts: the name (or "Unnamed dive"), the detail, "file not found".
    const auto textOf = [&](QQuickItem* row, const char* name) {
        return namedItem(row, QLatin1String(name))->property("text").toString();
    };
    QCOMPARE(textOf(rows.at(0), "emptyRecentName"), QStringLiteral("Dive #443"));
    QCOMPARE(textOf(rows.at(0), "emptyRecentDetail"), QStringLiteral("Monastery Beach · 2/28/26 9:14 AM · 2026-02-28-Monastery_Beach.ssrf"));
    QCOMPARE(textOf(rows.at(1), "emptyRecentName"), QStringLiteral("Unnamed dive"));
    QVERIFY(textOf(rows.at(2), "emptyRecentDetail").startsWith(QStringLiteral("File not found")));
    QVERIFY2(namedItem(rows.at(2), QStringLiteral("emptyRecentDetail"))->property("truncated").toBool(), "the long detail is not elided");
    QVERIFY(rows.at(0)->isEnabled() && rows.at(1)->isEnabled());
    QVERIFY(!rows.at(2)->isEnabled());

    // Looks, in every look and scheme: a link (accent) over a dim line, a
    // dive that cannot be opened in dim, its detail saying the file is
    // gone.
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        QVERIFY2(hex(caption->property("color")) == hex(m_theme->property("dim")), qPrintable(tag + QStringLiteral("caption")));
        QVERIFY2(hex(namedItem(rows.at(0), QStringLiteral("emptyRecentName"))->property("color")) == hex(m_theme->property("accent")),
                 qPrintable(tag + QStringLiteral("name")));
        QVERIFY2(hex(namedItem(rows.at(0), QStringLiteral("emptyRecentDetail"))->property("color")) == hex(m_theme->property("dim")),
                 qPrintable(tag + QStringLiteral("detail")));
        // A dive whose file is gone is information, not a disabled control:
        // both its lines in dim (>= 4.5:1; in off they were 2.01-2.81).
        QVERIFY2(hex(namedItem(rows.at(2), QStringLiteral("emptyRecentName"))->property("color")) == hex(m_theme->property("dim")),
                 qPrintable(tag + QStringLiteral("unavailable name")));
        QVERIFY2(hex(namedItem(rows.at(2), QStringLiteral("emptyRecentDetail"))->property("color")) == hex(m_theme->property("dim")),
                 qPrintable(tag + QStringLiteral("unavailable detail")));
        QVERIFY2(contrastRatio(m_theme->property("dim").value<QColor>(), m_theme->property("panel").value<QColor>()) >= 4.5,
                 qPrintable(tag + QStringLiteral("dim on panel")));
        QVERIFY2(!namedItem(rows.at(2), QStringLiteral("emptyRecentName"))->property("font").value<QFont>().underline(),
                 qPrintable(tag + QStringLiteral("unavailable name underlined")));
        const QFont nf = namedItem(rows.at(0), QStringLiteral("emptyRecentName"))->property("font").value<QFont>();
        QVERIFY2(QFontInfo(nf).family() == QLatin1String("DejaVu Sans") && nf.pixelSize() == 13, qPrintable(tag + QStringLiteral("name font")));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // Under the pointer (chunk 8) the name is Theme.text, underlined: the
    // accent on the hover ground was 3.31:1 in blue dark. Pressed too
    // (a press released outside the row chooses nothing).
    {
        QQuickItem* name0 = namedItem(rows.at(0), QStringLiteral("emptyRecentName"));
        const QPoint over = sceneCenter(rows.at(0)).toPoint();
        const QPoint away(m_window->width() - 4, m_window->height() - 4);
        QTest::mouseMove(m_window, over);
        settle();
        QVERIFY(rows.at(0)->property("hovered").toBool());
        QCOMPARE(hex(name0->property("color")), hex(m_theme->property("text")));
        QVERIFY(name0->property("font").value<QFont>().underline());
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, over);
        settle();
        QVERIFY(rows.at(0)->property("down").toBool());
        QCOMPARE(hex(name0->property("color")), hex(m_theme->property("text")));
        QTest::mouseMove(m_window, away);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, away);
        settle();
        QCOMPARE(hex(name0->property("color")), hex(m_theme->property("accent")));
        QVERIFY(!name0->property("font").value<QFont>().underline());
        QVERIFY(scene->property("chosen").toList().isEmpty());
        m_window->contentItem()->forceActiveFocus();
        settle();
    }

    // A click asks for that dive; the unavailable one answers nothing.
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(rows.at(1)).toPoint());
    settle();
    // QVariantList { QVariant(..) }, never QVariantList({ 1 }): with one int
    // in the braces MSVC picks QList(qsizetype) — a list of ONE INVALID
    // QVariant — where GCC builds [1]; the expected value then depends on
    // the compiler (this slot's first Windows run failed on exactly that).
    QCOMPARE(scene->property("chosen").toList(), (QVariantList { QVariant(1) }));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(rows.at(2)).toPoint());
    settle();
    QCOMPARE(scene->property("chosen").toList(), (QVariantList { QVariant(1) }));

    // Keyboard: Tab from the button reaches the rows in order and skips the
    // unavailable one; Space chooses; the focused row shows it.
    button->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY(rows.at(0)->hasActiveFocus());
    QVERIFY2(namedItem(rows.at(0), QStringLiteral("emptyRecentFocus"))->isVisible(), "no focus look on the focused row");
    QVERIFY(!namedItem(rows.at(1), QStringLiteral("emptyRecentFocus"))->isVisible());
    QTest::keyClick(m_window, Qt::Key_Space);
    settle();
    QCOMPARE(scene->property("chosen").toList(), (QVariantList { QVariant(1), QVariant(0) }));
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY(rows.at(1)->hasActiveFocus());
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QVERIFY(!rows.at(2)->hasActiveFocus());
    m_window->contentItem()->forceActiveFocus();
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
    settle();

    // A low area (the canvas of a 960x600 window is 273 px high): the card
    // stays inside it, showing the newest rows that fit; with room for none
    // the caption goes too. A tall area shows all five.
    QVariantList five;
    for (int i = 1; i <= 5; ++i)
        five << QVariantMap { { QStringLiteral("name"), QStringLiteral("Dive #%1").arg(i) },
                              { QStringLiteral("detail"), QStringLiteral("file%1.ssrf").arg(i) },
                              { QStringLiteral("available"), true } };
    state->setProperty("recentItems", five);
    settle();
    const auto shownRows = [&] {
        QStringList names;
        for (QQuickItem* row : namedItems(state, QStringLiteral("emptyRecentRow")))
            if (row->isVisible())
                names << namedItem(row, QStringLiteral("emptyRecentName"))->property("text").toString();
        return names;
    };
    const auto cardInside = [&] {
        const QRectF r = card->mapRectToItem(state, QRectF(0, 0, card->width(), card->height()));
        return r.top() >= 0 && r.bottom() <= state->height() && r.left() >= 0 && r.right() <= state->width();
    };
    QCOMPARE(shownRows().size(), 5);
    QVERIFY(cardInside());
    state->setHeight(273);
    settle();
    const QStringList low = shownRows();
    QVERIFY2(!low.isEmpty() && low.size() < 5, qPrintable(low.join(QLatin1Char(' '))));
    QCOMPARE(low.first(), QStringLiteral("Dive #1"));           // the newest stay
    QVERIFY2(cardInside(), "the card leaves a 273 px area");
    QVERIFY(caption->isVisible());
    state->setHeight(150);
    settle();
    QCOMPARE(shownRows().size(), 0);
    QVERIFY(!caption->isVisible());
    QVERIFY2(cardInside(), "the card leaves a 150 px area");
    QVERIFY(button->isVisible());
    state->setHeight(520);
    settle();
    QCOMPARE(shownRows().size(), 5);
}

// main.qml and main.cpp cannot be loaded here: source pins for the recent
// dives. Every dive that becomes current is recorded (main.cpp); the last
// one is reopened at start-up, once the whole UI exists and before the
// What's New notes can open; both no-dive cards list the recent dives; and
// a dive of the list is loaded through LogParser::reopenDive, whose failure
// is a toast (never the import error dialog: this runs at start-up).
void AppChromeTest::recentDivesAreWiredIn()
{
    bool ok = false;
    const QString main = codeOfFile(QStringLiteral(APP_QML_DIR "/main.qml"), &ok);
    QVERIFY(ok);
    QFile cppFile(QStringLiteral(APP_QML_DIR "/../../main.cpp"));
    QVERIFY(cppFile.open(QIODevice::ReadOnly));
    const QString cpp = QString::fromUtf8(cppFile.readAll());

    static const QRegularExpression record(QStringLiteral(
        "connect\\(&mainWindow, &MainWindow::currentDiveChanged, &mainWindow, \\[&mainWindow\\]\\(\\) \\{\\s*"
        "Config \\*config = Config::instance\\(\\);\\s*config->"
        "setRecentDives\\(RecentDives::withEntry\\(config->recentDives\\(\\),\\s*"
        "RecentDives::entryFor\\(mainWindow\\.currentDive\\(\\)\\)\\)\\);"));
    QVERIFY2(cpp.contains(record), "main.cpp no longer records the current dive in the recent list");

    // The window's own Component.onCompleted (it starts with the FFmpeg check).
    const qsizetype completed = main.indexOf(QLatin1String("if (!videoExporter.isFFmpegAvailable())"));
    QVERIFY(completed > 0);
    const qsizetype reopen = main.indexOf(QLatin1String("window.openRecentDive(config.recentDives[0])"), completed);
    const qsizetype notes = main.indexOf(QLatin1String("whatsNewDialog.open()"), completed);
    QVERIFY2(reopen > completed, "the last dive is no longer reopened at start-up");
    QVERIFY2(notes > reopen, "the last dive is reopened after the notes may have opened");
    // ... unless the Settings tab's switch says no, or the list is empty.
    QVERIFY2(main.contains(QLatin1String("if (config.reopenLastDiveOnStartup && config.recentDives.length > 0)\n            window.openRecentDive(config.recentDives[0])")),
             "the reopen lost its guard: the Settings switch, and an empty list");
    const QString settings = codeOfFile(QStringLiteral(APP_QML_DIR "/SettingsPanel.qml"), &ok);
    QVERIFY(ok);
    static const QRegularExpression reopenSwitch(QStringLiteral(
        "CheckBox \\{\\s*text: qsTr\\(\"Reopen the last dive at startup\"\\)\\s*"
        "checked: config \\? config\\.reopenLastDiveOnStartup : true\\s*"
        "onToggled: \\{\\s*if \\(config\\)\\s*config\\.reopenLastDiveOnStartup = checked\\s*\\}\\s*\\}"));
    QVERIFY2(settings.contains(reopenSwitch), "the Settings tab has no switch for the reopen at startup");

    static const QRegularExpression open(QStringLiteral(
        "function openRecentDive\\(entry\\) \\{[^}]*"
        "var tried = !logParser\\.busy\\s*"
        "if \\(logParser\\.reopenDive\\(entry\\.path, entry\\.diveKey, entry\\.diveNumber\\)\\)\\s*return true\\s*"
        "toast\\.show\\(logParser\\.lastError\\)\\s*if \\(tried\\)\\s*mainWindow\\.forgetRecentDive\\(entry\\)\\s*"
        "mainWindow\\.forgetMissingRecentDives\\(\\)\\s*return false\\s*\\}"));
    QVERIFY2(main.contains(open), "openRecentDive() changed: it must reopen the entry's dive; a failure is a toast, the entry that failed leaves the list (main_window_test; not when the parser was busy and never tried it) and so do the entries whose file is gone");

    // Entries whose file is gone leave the list at start-up too — AFTER the
    // reopen: a last dive that is gone is said once (the toast) and nothing
    // is opened in its place, never the next dive of the list.
    const qsizetype forget = main.indexOf(QLatin1String("mainWindow.forgetMissingRecentDives()"), completed);
    QVERIFY2(forget > reopen, "the list is cleaned before the reopen: the next dive would be opened in place of a missing one");
    QVERIFY2(notes > forget, "the list is no longer cleaned at start-up");
    QCOMPARE(main.count(QLatin1String("mainWindow.forgetMissingRecentDives()")), 2);
    QFile windowFile(QStringLiteral(APP_QML_DIR "/../main_window.cpp"));
    QVERIFY(windowFile.open(QIODevice::ReadOnly));
    static const QRegularExpression forgetRx(QStringLiteral(
        "void MainWindow::forgetMissingRecentDives\\(\\)\\s*\\{\\s*Config \\*config = Config::instance\\(\\);\\s*"
        "config->setRecentDives\\(RecentDives::withoutMissing\\(config->recentDives\\(\\)\\)\\);\\s*\\}"));
    QVERIFY2(QString::fromUtf8(windowFile.readAll()).contains(forgetRx), "MainWindow::forgetMissingRecentDives() no longer cleans Config's list");
    QVERIFY2(main.contains(QLatin1String("readonly property var recentDiveItems: mainWindow.describeRecentDives(config.recentDives)")),
             "the Quick import items no longer follow config.recentDives");
    // Both cards: tab 0's (through OverlayCanvas) and tab 1's. The load is
    // deferred (Qt.callLater): it changes the list, which destroys the row
    // whose click handler is still running.
    QCOMPARE(main.count(QLatin1String("Qt.callLater(window.openRecentDive, window.recentDiveItems[index])")), 2);
    QVERIFY2(!main.contains(QLatin1String("window.openRecentDive(window.recentDiveItems[index])")), "a recent dive is loaded from inside its own row's handler");

    // The Import menu lists them too, under a separator: one item per
    // recent dive after the two import commands, disabled when the file is
    // gone, loading the dive the same deferred way.
    const qsizetype menuAt = main.indexOf(QLatin1String("id: importMenu"));
    QVERIFY(menuAt > 0);
    const QString menu = main.mid(menuAt, main.indexOf(QLatin1String("ToolButton {"), menuAt) - menuAt);
    QVERIFY2(menu.contains(QLatin1String("model: window.recentDiveItems")), "the Import menu does not list the recent dives");
    QVERIFY2(menu.contains(QLatin1String("importMenu.insertItem(index + 3, object)")), "the recent dives are not inserted after the separator");
    QVERIFY2(menu.contains(QLatin1String("importMenu.removeItem(object)")), "stale recent-dive items are never removed from the menu");
    QVERIFY2(menu.contains(QLatin1String("enabled: modelData.available === true")), "a dive whose file is gone can be chosen in the menu");
    QVERIFY2(menu.contains(QLatin1String("onTriggered: Qt.callLater(window.openRecentDive, modelData)")), "the menu item does not load its dive (deferred)");
    QVERIFY2(menu.indexOf(QLatin1String("MenuSeparator")) > menu.indexOf(QLatin1String("importVideoFileDialog.open()")),
             "no separator between the import commands and the recent dives");
    QVERIFY2(menu.contains(QLatin1String("visible: window.recentDiveItems.length > 0")), "the separator shows with an empty list");
    QVERIFY(main.contains(QLatin1String("recentDives: window.recentDiveItems")));
    QVERIFY(main.contains(QLatin1String("recentItems: window.recentDiveItems")));
    const QString canvas = codeOfFile(QStringLiteral(APP_QML_DIR "/OverlayCanvas.qml"), &ok);
    QVERIFY(ok);
    QVERIFY(canvas.contains(QLatin1String("recentItems: root.recentDives")));
    QVERIFY(canvas.contains(QLatin1String("onRecentChosen: function(index) { root.recentDiveRequested(index) }")));
}

// The Select Dive dialog (DiveSelectionDialog.qml, source pins; its runtime
// contract is in settings_chrome_test). Its
// rows painted their own ground, and the hover colour — the dialog's ground —
// won over the selection: a click on a row showed nothing until the pointer
// left it. The selected row is now the style's `highlighted` row (accent
// ground, text on accent), which wins over hover; the rows paint no ground
// of their own; and the list is clipped to its frame (a long log scrolled
// over the dialog's text).
void AppChromeTest::selectDiveDialogShowsTheSelectedRow()
{
    bool ok = false;
    const QString file = codeOfFile(QStringLiteral(APP_QML_DIR "/DiveSelectionDialog.qml"), &ok);
    QVERIFY(ok);
    const qsizetype at = file.indexOf(QLatin1String("id: diveSelectionDialog"));
    QVERIFY(at > 0);
    const QString dialog = file.mid(at);
    QVERIFY2(dialog.contains(QLatin1String("highlighted: listView.currentIndex === index")), "the selected row is not the highlighted one");
    QVERIFY2(!dialog.contains(QLatin1String("hovered ?")), "a row paints its own hover ground again (it hid the selection)");
    QVERIFY2(!dialog.contains(QLatin1String("Rectangle {")), "a row paints its own ground again");
    QCOMPARE(dialog.count(QLatin1String("highlighted ? Theme.textOnAccent : Theme.text")), 2);      // both text lines
    static const QRegularExpression clipped(QStringLiteral("ListView \\{\\s*id: listView\\s*model: diveSelectionDialog\\.diveList\\s*clip: true"));
    QVERIFY2(dialog.contains(clipped), "the dive list is not clipped to its frame");
}

// The Select Dive dialog's date: the long JS form ("Saturday, August 13, 2022
// 11:31:00 AM Pacific Standard Time", in the SYSTEM's zone) pushed the dive
// site off the row. It is now the text MainWindow gives with each dive —
// RecentDives::dateLabel(), the one short form the Quick import list uses
// too, in the dive's own zone — and QML formats no date itself.
void AppChromeTest::selectDiveDialogDatesAreShort()
{
    bool ok = false;
    const QString file = codeOfFile(QStringLiteral(APP_QML_DIR "/DiveSelectionDialog.qml"), &ok);
    QVERIFY(ok);
    const qsizetype at = file.indexOf(QLatin1String("id: diveSelectionDialog"));
    QVERIFY(at > 0);
    const QString dialog = file.mid(at);
    QVERIFY2(dialog.contains(QLatin1String("var info = modelData.startText ? modelData.startText : \"\"")), "the row no longer shows the date MainWindow gives");
    QVERIFY2(!dialog.contains(QLatin1String("toLocale")) && !dialog.contains(QLatin1String("new Date(")), "the dialog formats a date itself again");
    QFile windowFile(QStringLiteral(APP_QML_DIR "/../main_window.cpp"));
    QVERIFY(windowFile.open(QIODevice::ReadOnly));
    QVERIFY2(QString::fromUtf8(windowFile.readAll()).contains(QLatin1String("diveMap[\"startText\"] = RecentDives::dateLabel(dive->startTime());")),
             "MainWindow no longer gives the dialog a date text");
}

// The six reset / clear buttons stacked `opacity: enabled ? 1.0 : 0.3` on
// the style's own disabled look (glyph 1.2:1 on the panel): disabled, they
// must carry no opacity of their own.
void AppChromeTest::overlayEditorResetButtonsHaveNoOwnOpacity()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(editor);
    const QStringList names = { QStringLiteral("resetFontButton"), QStringLiteral("resetLabelColorButton"),
                                QStringLiteral("resetDataColorButton"), QStringLiteral("resetShowLabelButton"),
                                QStringLiteral("resetShadowButton"), QStringLiteral("clearSchemeButton") };
    QStringList bad;
    for (const QString& name : names) {
        QQuickItem* button = namedItem(editor, name);
        if (!button) {
            bad << name + QStringLiteral(" missing");
            continue;
        }
        // The default state: nothing selected, no colour scheme.
        if (button->isEnabled())
            bad << name + QStringLiteral(" enabled with nothing to reset");
        if (button->opacity() != 1.0)
            bad << name + QStringLiteral(" opacity ") + QString::number(button->opacity());
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QStringLiteral("; "))));
}

// The Template buttons (no icons, Save primary): one row when the three fit
// at their implicit widths, else two with Save alone on the first; at no
// sidebar width between the 300 px minimum and 440 px is any button
// narrower than its implicit width (its label would elide).
void AppChromeTest::overlayEditorTemplateButtonsNeverElide()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QQuickItem* actions = namedItem(editor, QStringLiteral("templateActions"));
    QQuickItem* save = namedItem(editor, QStringLiteral("saveTemplateButton"));
    QQuickItem* load = namedItem(editor, QStringLiteral("loadTemplateButton"));
    QQuickItem* reset = namedItem(editor, QStringLiteral("resetLayoutButton"));
    QVERIFY(actions && save && load && reset);
    QCOMPARE(save->property("highlighted").toBool(), true);
    QCOMPARE(load->property("highlighted").toBool(), false);
    QCOMPARE(reset->property("highlighted").toBool(), false);
    for (QQuickItem* b : { save, load, reset }) {
        QQmlExpression iconName(qmlContext(b), b, QStringLiteral("icon.name + icon.source"));
        QVERIFY2(iconName.evaluate().toString().isEmpty(), qPrintable(b->objectName() + QStringLiteral(" has an icon")));
    }

    const auto setWidth = [&](int w) {
        QMetaObject::invokeMethod(split.data(), "setPanelWidth", Q_ARG(QVariant, w));
        for (int i = 0; i < 40 && panel->width() != w; ++i)
            QTest::qWait(5);
        // The nested layouts settle in the next polish.
        QTest::qWait(20);
    };
    QStringList narrow;
    int oneRowWidths = 0;
    for (int w = 300; w <= 440; ++w) {
        setWidth(w);
        if (panel->width() != w) {
            narrow << QStringLiteral("panel %1 stayed %2").arg(w).arg(panel->width());
            continue;
        }
        for (QQuickItem* b : { save, load, reset })
            if (b->width() < b->implicitWidth() - 0.01)
                narrow << QStringLiteral("panel %1: %2 %3 < %4").arg(w).arg(b->objectName()).arg(b->width()).arg(b->implicitWidth());
        const bool oneRow = save->y() == load->y() && load->y() == reset->y();
        if (!oneRow && !(load->y() == reset->y() && save->y() < load->y()))
            narrow << QStringLiteral("panel %1: neither one row nor Save above Load + Reset").arg(w);
        oneRowWidths += oneRow;
    }
    QVERIFY2(narrow.isEmpty(), qPrintable(narrow.mid(0, 12).join(QLatin1Char('\n'))));
    QVERIFY2(oneRowWidths > 0 && oneRowWidths < 141, qPrintable(QString::number(oneRowWidths)));
    setWidth(420);
    QVERIFY2(save->y() == load->y() && load->y() == reset->y(), "not one row at the 420 px default");
    setWidth(300);
    QVERIFY2(save->y() < load->y(), "one row at the 300 px minimum");
    QCOMPARE(save->width(), actions->width());
}

// The rows of every section grid (mock .row): the label in a fixed 112 px
// column, Theme.dim, no trailing colon, 10 px to the control, 8 px between
// rows, every row at least one control high; the hints dim at 12 px; the
// readout in the number face, right-aligned in 44 px; all of it live across
// every look / scheme switch, the look-only ones included.
void AppChromeTest::overlayEditorRowsFollowTheMock()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    QQuickItem* layoutHint = namedItem(editor, QStringLiteral("layoutHint"));
    QQuickItem* schemeHint = namedItem(editor, QStringLiteral("schemeHint"));
    QQuickItem* readout = namedItem(editor, QStringLiteral("opacityReadout"));
    QVERIFY(layoutHint && schemeHint && readout);
    QCOMPARE(layoutHint->property("text").toString(), QStringLiteral("Select a cell to edit its layout."));
    QCOMPARE(readout->property("text").toString(), QStringLiteral("100%"));

    // Every label column of every grid is a RowLabel at x 0, the control
    // column 10 px after it.
    QList<QQuickItem*> grids;
    for (QQuickItem* it : descendants(editor))
        if (it->inherits("QQuickGridLayout") && it->objectName() != QLatin1String("templateActions"))
            grids << it;
    QVERIFY2(grids.size() == 4, qPrintable(QString::number(grids.size())));
    QStringList bad;
    int labels = 0;
    for (QQuickItem* grid : grids) {
        if (grid->property("columnSpacing").toReal() != 10 || grid->property("rowSpacing").toReal() != 8)
            bad << QStringLiteral("grid spacing %1 / %2").arg(grid->property("columnSpacing").toReal())
                       .arg(grid->property("rowSpacing").toReal());
        for (QQuickItem* child : grid->childItems()) {
            if (!child->isVisible() || child->x() != 0 || child->width() > 200)
                continue;
            if (child->objectName() != QLatin1String("rowLabel"))
                bad << QStringLiteral("first column holds a %1 (%2)").arg(QString::fromLatin1(child->metaObject()->className()),
                                                                             child->property("text").toString());
        }
    }
    const QList<QQuickItem*> rowLabels = namedItems(editor, QStringLiteral("rowLabel"));
    QVERIFY2(rowLabels.size() == 20, qPrintable(QString::number(rowLabels.size())));
    const qreal column = rowLabels.first()->mapToItem(editor, QPointF(0, 0)).x();
    for (QQuickItem* label : rowLabels) {
        const QString text = label->property("text").toString();
        if (text.endsWith(QLatin1Char(':')))
            bad << text + QStringLiteral(" keeps its colon");
        if (label->width() != 112)
            bad << QStringLiteral("%1: width %2").arg(text).arg(label->width());
        if (label->height() < 28)
            bad << QStringLiteral("%1: row %2 px high").arg(text).arg(label->height());
        if (label->mapToItem(editor, QPointF(0, 0)).x() != column)
            bad << QStringLiteral("%1: column at x %2, not %3").arg(text).arg(label->mapToItem(editor, QPointF(0, 0)).x()).arg(column);
        if (label->property("lineCount").toInt() > 1 && text != QLatin1String("Background Image")
                && text != QLatin1String("Background Opacity"))
            bad << text + QStringLiteral(" wraps");
        if (label->property("verticalAlignment").toInt() != int(Qt::AlignVCenter))
            bad << text + QStringLiteral(" is not centred on its row");
        // The control right of it starts 10 px further.
        bool control = false;
        for (QQuickItem* sibling : label->parentItem()->childItems())
            control = control || (sibling->isVisible() && qAbs(sibling->x() - 122) < 0.01
                                  && sibling->y() < label->y() + label->height() && sibling->y() + sibling->height() > label->y());
        if (!control)
            bad << text + QStringLiteral(": no control 10 px after the label");
        ++labels;
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));
    QCOMPARE(column, 14.0);
    QQuickItem* templateLabel = nullptr;
    for (QQuickItem* label : rowLabels)
        if (label->property("text").toString() == QLatin1String("Template"))
            templateLabel = label;
    QVERIFY(templateLabel);

    // Colours and faces in every combination. A cell selected (and a dive)
    // so every row is enabled.
    QObject dive;
    editor->setProperty("dive", QVariant::fromValue<QObject*>(&dive));
    const auto checkLook = [&](const QString& tag, bool selection) {
        QStringList fails;
        const QString dim = hex(m_theme->property("dim"));
        for (QQuickItem* label : rowLabels) {
            if (!label->isEnabled())
                continue;
            if (hex(label->property("color")) != dim)
                fails << label->property("text").toString() + QStringLiteral(" ") + hex(label->property("color"));
            const QFont f = label->property("font").value<QFont>();
            if (f.bold())
                fails << label->property("text").toString() + QStringLiteral(" bold");
        }
        for (QQuickItem* hint : selection ? QList<QQuickItem*>{ schemeHint } : QList<QQuickItem*>{ schemeHint, layoutHint }) {
            if (hex(hint->property("color")) != dim)
                fails << hint->objectName() + QStringLiteral(" colour ") + hex(hint->property("color"));
            if (hint->property("font").value<QFont>().pixelSize() != 12)
                fails << hint->objectName() + QStringLiteral(" size");
            if (hint->opacity() != 1.0)
                fails << hint->objectName() + QStringLiteral(" opacity");
            if (hint->property("wrapMode").toInt() != int(QTextOption::WordWrap))
                fails << hint->objectName() + QStringLiteral(" does not wrap");
        }
        if (selection && hex(layoutHint->property("color")) != hex(m_theme->property("text")))
            fails << QStringLiteral("selected-cell line ") + hex(layoutHint->property("color"));
        const QFont rf = readout->property("font").value<QFont>();
        if (QFontInfo(rf).family() != m_theme->property("numFamily").toString() || rf.pixelSize() != m_theme->property("numPx").toInt())
            fails << QStringLiteral("readout %1 %2").arg(QFontInfo(rf).family()).arg(rf.pixelSize());
        if (readout->width() != 44 || readout->property("horizontalAlignment").toInt() != Qt::AlignRight)
            fails << QStringLiteral("readout column %1").arg(readout->width());
        // Painted: the label ink is the dim colour (scroll the Template rows
        // into view first).
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(templateLabel)));
        settle();
        const QImage shot = m_window->grabWindow();
        if (inkPixels(shot, templateLabel, QColor(dim), 30) == 0)
            fails << QStringLiteral("no dim ink on the Template label");
        QVERIFY2(fails.isEmpty(), qPrintable(tag + fails.join(QStringLiteral("; "))));
    };
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        generator->setProperty("selectedCellId", QString());
        settle();
        checkLook(tag + QStringLiteral("no selection: "), false);
        generator->setProperty("selectedCellId", QStringLiteral("depth"));
        settle();
        for (QQuickItem* label : rowLabels)
            QVERIFY2(label->isEnabled(), qPrintable(tag + label->property("text").toString() + QStringLiteral(" disabled")));
        checkLook(tag + QStringLiteral("depth selected: "), true);
    }
    generator->setProperty("selectedCellId", QString());
    editor->setProperty("dive", QVariant());
    settle();
}

// The five colour swatches (mock .swatch): 44 x 28, a 1 px Theme.ctlBorder
// outline WHATEVER the colour (white on a light panel, the dimmed disabled
// shadow colour, the unset scheme colours), Theme.sunken when unset with the
// "not set" hint beside the swatch, dim at 12 px; the accent outline under
// keyboard focus.
void AppChromeTest::overlayEditorSwatchesAlwaysOutlined()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    const QList<QQuickItem*> swatches = namedItems(editor, QStringLiteral("swatch"));
    QCOMPARE(swatches.size(), 5);
    const QList<QQuickItem*> hints = namedItems(editor, QStringLiteral("swatchHint"));
    QCOMPARE(hints.size(), 2);
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);

    const auto check = [&](const QString& tag, bool schemeSet) {
        QStringList fails;
        const QString frame = hex(m_theme->property("ctlBorder"));
        for (int i = 0; i < swatches.size(); ++i) {
            QQuickItem* s = swatches.at(i);
            const QString which = tag + QStringLiteral("swatch %1: ").arg(i);
            QQuickItem* fill = namedItem(s, QStringLiteral("swatchFill"));
            QQuickItem* outline = namedItem(s, QStringLiteral("swatchOutline"));
            if (!fill || !outline) {
                fails << which + QStringLiteral("parts missing");
                continue;
            }
            if (fill->position() != QPointF(0, 0) || fill->size() != s->size()
                    || outline->position() != QPointF(0, 0) || outline->size() != s->size())
                fails << which + QStringLiteral("the fill / the outline does not cover the swatch");
            if (s->width() != 44 || s->height() != 28)
                fails << which + QStringLiteral("%1 x %2").arg(s->width()).arg(s->height());
            QObject* border = outline->property("border").value<QObject*>();
            if (border->property("width").toReal() != 1.0 || hex(border->property("color")) != frame || outline->opacity() != 1.0)
                fails << which + QStringLiteral("outline %1 %2").arg(border->property("width").toReal()).arg(hex(border->property("color")));
            if (outline->property("radius").toReal() != m_theme->property("radius").toReal())
                fails << which + QStringLiteral("radius");
            // The shadow colour (third swatch) is disabled with the shadow:
            // its colour is dimmed, no other one.
            if (fill->opacity() != (i == 2 ? 0.3 : 1.0))
                fails << which + QStringLiteral("fill opacity %1").arg(fill->opacity());
            // Painted: the outline in the middle of the top and left edges.
            QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(s)));
            settle();
            const QImage shot = m_window->grabWindow();
            for (const QPointF& at : { QPointF(22, 0.5), QPointF(0.5, 14), QPointF(43.5, 14), QPointF(22, 27.5) })
                if (hexAt(shot, s, at) != frame)
                    fails << which + QStringLiteral("painted edge %1,%2 = %3").arg(at.x()).arg(at.y()).arg(hexAt(shot, s, at));
            // Left-aligned in the control column.
            if (qAbs(s->mapToItem(editor, QPointF(0, 0)).x() - (14 + 112 + 10)) > 0.01)
                fails << which + QStringLiteral("at x %1").arg(s->mapToItem(editor, QPointF(0, 0)).x());
        }
        // The two scheme swatches (the last two in tree order).
        for (int i = 3; i < 5; ++i) {
            const bool unset = swatches.at(i)->property("unset").toBool();
            if (unset == schemeSet)
                fails << tag + QStringLiteral("scheme swatch %1 unset=%2").arg(i).arg(unset);
            QQuickItem* hint = hints.at(i - 3);
            if (hint->isVisible() != !schemeSet)
                fails << tag + QStringLiteral("hint %1 visible=%2").arg(i).arg(hint->isVisible());
            if (!schemeSet) {
                if (hex(namedItem(swatches.at(i), QStringLiteral("swatchFill"))->property("color")) != hex(m_theme->property("sunken")))
                    fails << tag + QStringLiteral("unset fill is not sunken");
                if (hint->property("text").toString() != QLatin1String("not set") || hex(hint->property("color")) != hex(m_theme->property("dim"))
                        || hint->property("font").value<QFont>().pixelSize() != 12)
                    fails << tag + QStringLiteral("hint look");
                if (hint->mapToItem(editor, QPointF(0, 0)).x() < swatches.at(i)->mapToItem(editor, QPointF(44, 0)).x())
                    fails << tag + QStringLiteral("hint not beside the swatch");
            }
        }
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));
    };
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        generator->setProperty("hasPrimaryColor", false);
        generator->setProperty("hasSecondaryColor", false);
        settle();
        check(tag + QStringLiteral("no scheme: "), false);
        generator->setProperty("primaryColor", QColor(Qt::white));
        generator->setProperty("secondaryColor", QColor(Qt::red));
        generator->setProperty("hasPrimaryColor", true);
        generator->setProperty("hasSecondaryColor", true);
        settle();
        check(tag + QStringLiteral("scheme set: "), true);
    }
    generator->setProperty("hasPrimaryColor", false);
    generator->setProperty("hasSecondaryColor", false);
    settle();

    // Keyboard focus on a swatch's button: the outline turns to the accent
    // (the style's focused-button border, which the swatch covers).
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    for (QQuickItem* s : swatches) {
        QQuickItem* button = s->parentItem();
        QObject* border = namedItem(s, QStringLiteral("swatchOutline"))->property("border").value<QObject*>();
        if (!button->isEnabled())
            continue;
        button->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY2(button->property("visualFocus").toBool(), "no keyboard focus on the swatch button");
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("accent")));
        button->setFocus(false);
        settle();
        QVERIFY(!button->hasActiveFocus());
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("ctlBorder")));
    }

    // Under the mouse and while pressed the outline answers too. The swatch
    // covers the whole button, i.e. the style's hover and pressed grounds:
    // without this a colour button gives no feedback at all.
    {
        QQuickItem* s = swatches.first();
        QQuickItem* button = s->parentItem();
        QVERIFY(button->isEnabled());
        QObject* border = namedItem(s, QStringLiteral("swatchOutline"))->property("border").value<QObject*>();
        const QPoint at = sceneCenter(button).toPoint();
        const QPoint away(m_window->width() - 4, m_window->height() - 4);
        QTest::mouseMove(m_window, away);
        settle();
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("ctlBorder")));
        QTest::mouseMove(m_window, at + QPoint(2, 0));
        QTest::mouseMove(m_window, at);
        QTRY_VERIFY2(button->property("hovered").toBool(), "the pointer did not reach the swatch button");
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("dim")));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
        QTRY_VERIFY(button->property("down").toBool());
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("text")));
        // Released outside: no click, so no colour dialog.
        QTest::mouseMove(m_window, away);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, away);
        settle();
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("ctlBorder")));
    }
    // Every swatch of the two editors is told about its button's pointer
    // state (a site that forgets it is silent at runtime).
    for (const char* file : { "/OverlayEditor.qml", "/ProfileEditor.qml" }) {
        bool ok = false;
        const QString code = codeOfFile(QStringLiteral(APP_QML_DIR) + QLatin1String(file), &ok);
        QVERIFY(ok);
        static const QRegularExpression wired(QStringLiteral(
            "Swatch\\s*\\{[^}]*keyboardFocus:\\s*(\\w+)\\.visualFocus[^}]*hovered:\\s*\\1\\.hovered[^}]*down:\\s*\\1\\.down[^}]*\\}"));
        int sites = 0;
        for (auto it = wired.globalMatch(code); it.hasNext(); it.next())
            ++sites;
        QCOMPARE(code.count(QLatin1String("Swatch {")), 5);
        QVERIFY2(sites == 5, qPrintable(QStringLiteral("%1: %2 of 5 swatches pass hovered / down").arg(QLatin1String(file)).arg(sites)));
    }
}

// A restyle must not DISCONNECT a control: the reset buttons are enabled
// exactly for what the selected cell overrides and reset that; the clear
// button clears a scheme of one colour too; the Size box and the two
// opacity sliders write through to the generator; every dialog button still
// opens its dialog (source pin: a dialog cannot be driven here).
void AppChromeTest::overlayEditorControlsStillApply()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    QObject dive;
    editor->setProperty("dive", QVariant::fromValue<QObject*>(&dive));
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    const auto show = [&](QQuickItem* it) {
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(it)));
        settle();
    };
    const auto click = [&](QQuickItem* it) {
        show(it);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(it).toPoint());
        settle();
        QTest::mouseMove(m_window, away);
        settle();
    };
    const auto calls = [&] { return generator->property("calls").toStringList(); };

    // "depth" overrides font, label colour and shadow (the stub's customId);
    // "time" overrides nothing.
    const QStringList resets = { QStringLiteral("resetFontButton"), QStringLiteral("resetLabelColorButton"),
                                 QStringLiteral("resetDataColorButton"), QStringLiteral("resetShowLabelButton"),
                                 QStringLiteral("resetShadowButton") };
    const QStringList custom = { QStringLiteral("resetFontButton"), QStringLiteral("resetLabelColorButton"),
                                 QStringLiteral("resetShadowButton") };
    const auto customShown = [&](const QString& when) {
        QStringList wrong;
        for (const QString& name : resets) {
            QQuickItem* button = namedItem(editor, name);
            if (!button || button->isEnabled() != custom.contains(name))
                wrong << name;
        }
        return wrong.isEmpty() ? QString() : when + QStringLiteral(": wrong enabled state of ") + wrong.join(QStringLiteral(", "));
    };
    generator->setProperty("customId", QStringLiteral("depth"));
    // From NO selection straight to the cell with overrides: the editor
    // shows that cell's state at once. (The check holds whatever the
    // declaration order of hasSelection / selectedCellId — the editor's
    // other readers of hasSelection refresh it first:
    // overlayEditorSelectionDeclarationOrder stays that order's only guard.)
    generator->setProperty("selectedCellId", QStringLiteral("depth"));
    settle();
    QCOMPARE(customShown(QStringLiteral("depth selected from no selection")), QString());
    generator->setProperty("selectedCellId", QStringLiteral("time"));
    settle();
    for (const QString& name : resets)
        QVERIFY2(!namedItem(editor, name)->isEnabled(), qPrintable(name + QStringLiteral(" enabled on a cell that overrides nothing")));
    generator->setProperty("selectedCellId", QStringLiteral("depth"));
    settle();
    QCOMPARE(customShown(QStringLiteral("depth selected after time")), QString());
    for (const QString& name : custom)
        click(namedItem(editor, name));
    QCOMPARE(calls(), QStringList({ QStringLiteral("resetCellFont:depth"), QStringLiteral("resetCellLabelColor:depth"),
                                    QStringLiteral("resetCellShadow:depth") }));

    // The colour scheme's clear button: enabled with ONE colour set too.
    QQuickItem* clear = namedItem(editor, QStringLiteral("clearSchemeButton"));
    QVERIFY(clear && !clear->isEnabled());
    generator->setProperty("hasPrimaryColor", true);
    settle();
    QVERIFY2(clear->isEnabled(), "a scheme with only the primary colour cannot be cleared");
    click(clear);
    QCOMPARE(calls().last(), QStringLiteral("clearColorScheme"));
    generator->setProperty("hasPrimaryColor", false);

    // "All cells": the edits write the generator's global values.
    generator->setProperty("selectedCellId", QString());
    settle();
    QQuickItem* size = firstOfClass(rowControl(editor, QStringLiteral("Size")), "QQuickSpinBox");
    QVERIFY2(size, "no SpinBox on the Text section's Size row");
    show(size);
    size->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(m_window, Qt::Key_2);
    QTest::keyClick(m_window, Qt::Key_0);
    settle();
    QCOMPARE(generator->property("font").value<QFont>().pointSize(), 12);
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QCOMPARE(generator->property("font").value<QFont>().pointSize(), 20);
    QCOMPARE(size->property("value").toInt(), 20);

    generator->setProperty("shadowEnabled", true);
    settle();
    QQuickItem* shadowOpacity = firstOfClass(rowControl(editor, QStringLiteral("Shadow opacity")), "QQuickSlider");
    QVERIFY2(shadowOpacity && shadowOpacity->isEnabled(), "no enabled Slider on the Shadow opacity row");
    show(shadowOpacity);
    shadowOpacity->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Left);
    settle();
    QVERIFY2(generator->property("shadowOpacity").toDouble() < 0.7 - 0.01,
             qPrintable(QStringLiteral("shadow opacity still %1").arg(generator->property("shadowOpacity").toDouble())));
    QCOMPARE(generator->property("shadowEnabled").toBool(), true);

    QQuickItem* background = firstOfClass(rowControl(editor, QStringLiteral("Background Opacity")), "QQuickSlider");
    QQuickItem* readout = namedItem(editor, QStringLiteral("opacityReadout"));
    QVERIFY2(background && readout, "no Slider on the Background Opacity row");
    show(background);
    background->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Left);
    settle();
    QVERIFY2(qAbs(generator->property("backgroundOpacity").toDouble() - 0.99) < 0.001,
             qPrintable(QStringLiteral("background opacity %1").arg(generator->property("backgroundOpacity").toDouble())));
    QCOMPARE(readout->property("text").toString(), QStringLiteral("99%"));

    // Each dialog button opens its own dialog.
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/OverlayEditor.qml"), &ok);
    QVERIFY(ok);
    for (const char* dialog : { "backgroundImageDialog", "saveTemplateDialog", "loadTemplateDialog" })
        QVERIFY2(code.count(QStringLiteral("onClicked: %1.open()").arg(QLatin1String(dialog))) == 1, dialog);
    // The colour dialogs open through openColorDialog() alone (which colour
    // each one opens on: overlayEditorColorDialogsOpenOnTheCurrentColor).
    for (const char* dialog : { "labelColorDialog", "valueColorDialog", "shadowColorDialog",
                                "primaryColorDialog", "secondaryColorDialog" }) {
        QVERIFY2(code.count(QStringLiteral("onClicked: root.openColorDialog(%1,").arg(QLatin1String(dialog))) == 1, dialog);
        QVERIFY2(!code.contains(QStringLiteral("%1.open()").arg(QLatin1String(dialog))), dialog);
    }

    generator->setProperty("shadowEnabled", false);
    generator->setProperty("customId", QString());
    editor->setProperty("dive", QVariant());
    panel->window()->contentItem()->forceActiveFocus();
    settle();
}

// A colour dialog opens on the colour it is about to change. The dialog
// object keeps whatever it was left on: nothing at all for the template's
// scheme colours (the template is loaded before the editor exists, so no
// signal ever told the dialog — it opened on white), or the colour of a
// pick the user cancelled. So every swatch sets the dialog when it opens it.
void AppChromeTest::overlayEditorColorDialogsOpenOnTheCurrentColor()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createEditorScene());
    QVERIFY(split);
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    // As after a start: the generator already holds the template's scheme,
    // and colorSchemeChanged is not emitted again.
    generator->setProperty("primaryColor", QColor(QStringLiteral("#ffb000")));
    generator->setProperty("hasPrimaryColor", true);
    generator->setProperty("secondaryColor", QColor(QStringLiteral("#ffe9a8")));
    generator->setProperty("hasSecondaryColor", true);
    generator->setProperty("labelColor", QColor(QStringLiteral("#3182bc")));
    generator->setProperty("valueColor", QColor(QStringLiteral("#f0f0f0")));
    generator->setProperty("shadowColor", QColor(QStringLiteral("#202020")));
    generator->setProperty("shadowEnabled", true);
    settle();

    struct Row { const char* label; const char* dialog; const char* color; };
    static const Row rows[] = {
        { "Primary Color", "primaryColorDialog", "#ffb000" },
        { "Secondary Color", "secondaryColorDialog", "#ffe9a8" },
        { "Label color", "labelColorDialog", "#3182bc" },
        { "Data color", "valueColorDialog", "#f0f0f0" },
        { "Shadow color", "shadowColorDialog", "#202020" },
    };
    for (const Row& row : rows) {
        const QString tag = QLatin1String(row.label) + QStringLiteral(": ");
        QQuickItem* button = firstOfClass(rowControl(editor, QLatin1String(row.label)), "QQuickButton");
        QVERIFY2(button, qPrintable(tag + QStringLiteral("no swatch button")));
        QObject* dialog = editor->findChild<QObject*>(QLatin1String(row.dialog));
        QVERIFY2(dialog, qPrintable(tag + QStringLiteral("no dialog")));
        // First open.
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
        QTRY_VERIFY2(dialog->property("visible").toBool(), qPrintable(tag + QStringLiteral("the dialog did not open")));
        QVERIFY2(hex(dialog->property("selectedColor")) == QLatin1String(row.color),
                 qPrintable(tag + QStringLiteral("first open on ") + hex(dialog->property("selectedColor"))));
        // Left on another colour (a pick, then Cancel), opened again.
        dialog->setProperty("selectedColor", QColor(QStringLiteral("#123456")));
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
        QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY2(hex(dialog->property("selectedColor")) == QLatin1String(row.color),
                 qPrintable(tag + QStringLiteral("after a cancelled pick it opens on ") + hex(dialog->property("selectedColor"))));
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
    // No scheme: the two scheme dialogs open on the template's own text
    // colours (label for the primary, data for the secondary).
    generator->setProperty("hasPrimaryColor", false);
    generator->setProperty("hasSecondaryColor", false);
    settle();
    for (const Row& row : { Row{ "Primary Color", "primaryColorDialog", "#3182bc" },
                            Row{ "Secondary Color", "secondaryColorDialog", "#f0f0f0" } }) {
        QQuickItem* button = firstOfClass(rowControl(editor, QLatin1String(row.label)), "QQuickButton");
        QObject* dialog = editor->findChild<QObject*>(QLatin1String(row.dialog));
        QVERIFY(button && dialog);
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
        QTRY_VERIFY(dialog->property("visible").toBool());
        QCOMPARE(hex(dialog->property("selectedColor")), QLatin1String(row.color));
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
}

// The Cells list (proto 6 A): on a selected row the ticked eye box stays
// readable (>= 3:1 against the row, measured on painted pixels, in the four
// palettes); the selected row differs from a hovered one; a hidden cell's
// name is Theme.dim, a group caption too; the badges carry a dim ring; a
// row click still takes the focus first, so a half-typed SpinBox value
// commits to the cell it was typed for.
void AppChromeTest::cellsListSelectionKeepsTheEyeBox()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(QByteArray("import QtQuick\nimport QtQuick.Controls\nimport UnabaraTheme\n"
        "Rectangle {\n"
        "    id: scene\n"
        "    width: 420\n"
        "    height: 900\n"
        "    color: Theme.panel\n"
        "    property alias spin: spin\n"
        "    property alias cells: cells\n"
        "    property var log: []\n"
        "    SpinBox { id: spin; x: 14; y: 4; from: 0; to: 99; value: 5\n"
        "              onValueModified: scene.log.push(cells.generator.selectedCellId + \":\" + value) }\n"
        "    CellsPanel {\n"
        "        id: cells\n"
        "        x: 14\n"
        "        y: 40\n"
        "        width: 392\n"
        "        cellModel: ListModel { ListElement { cellId: \"tank_0\"; visible: true; tankIndex: 0 } }\n"
        "        generator: ") + kEditorGeneratorStub + "\n"
        "    }\n"
        "}\n", QStringLiteral("app_chrome_test_cells_scene.qml")));
    QVERIFY(scene);
    auto* cells = scene->property("cells").value<QQuickItem*>();
    auto* spin = scene->property("spin").value<QQuickItem*>();
    QVERIFY(cells && spin);
    QObject* generator = cells->property("generator").value<QObject*>();
    QVERIFY(generator);
    const auto row = [&](const QString& id) -> QQuickItem* {
        for (QQuickItem* r : namedItems(cells, QStringLiteral("cellRow")))
            if (r->property("cellId").toString() == id && r->isVisible())
                return r;
        return nullptr;
    };
    QQuickItem* depth = row(QStringLiteral("depth"));
    QQuickItem* time = row(QStringLiteral("time"));
    QQuickItem* temperature = row(QStringLiteral("temperature"));
    QVERIFY(depth && time && temperature);
    QQuickItem* eye = namedItem(depth, QStringLiteral("cellRowEye"));
    QVERIFY(eye);
    auto* box = eye->property("indicator").value<QQuickItem*>();
    QVERIFY(box);
    QCOMPARE(eye->property("checked").toBool(), true);
    QQuickItem* bar = namedItem(depth, QStringLiteral("cellRowBar"));
    QVERIFY(bar);
    const QList<QQuickItem*> captions = namedItems(cells, QStringLiteral("cellGroupCaption"));
    QCOMPARE(captions.size(), 4);
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    generator->setProperty("customId", QStringLiteral("depth"));
    generator->setProperty("selectedCellId", QStringLiteral("depth"));
    QMetaObject::invokeMethod(generator, "cellsChanged");
    settle();
    const QList<QQuickItem*> badges = namedItems(depth, QStringLiteral("cellRowBadge"));
    QCOMPARE(badges.size(), 3);

    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        QTest::mouseMove(m_window, away);
        settle();
        QImage shot = m_window->grabWindow();
        const QColor selectedGround = shot.pixelColor(depth->mapToScene(QPointF(depth->width() / 2, 2)).toPoint());
        const QColor boxFill = shot.pixelColor(box->mapToScene(QPointF(3, 3)).toPoint());
        const double ratio = contrastRatio(boxFill, selectedGround);
        qInfo().noquote() << tag + QStringLiteral("eye box %1 on the selected row %2: %3:1")
                                       .arg(boxFill.name(), selectedGround.name()).arg(ratio, 0, 'f', 2);
        QVERIFY2(ratio >= 3.0, qPrintable(tag + QStringLiteral("eye box %1 on row %2: %3:1")
                                              .arg(boxFill.name(), selectedGround.name()).arg(ratio, 0, 'f', 2)));
        QVERIFY2(hexAt(shot, bar, QPointF(1.5, bar->height() / 2)) == hex(m_theme->property("accent")),
                 qPrintable(tag + QStringLiteral("no accent bar: ") + hexAt(shot, bar, QPointF(1.5, bar->height() / 2))));
        QCOMPARE(hex(namedItem(depth, QStringLiteral("cellRowName"))->property("color")), hex(m_theme->property("text")));
        // Hidden cell, captions, badges.
        QVERIFY2(hex(namedItem(temperature, QStringLiteral("cellRowName"))->property("color")) == hex(m_theme->property("dim")),
                 qPrintable(tag + QStringLiteral("hidden name")));
        QVERIFY2(namedItem(temperature, QStringLiteral("cellRowName"))->opacity() == 1.0, qPrintable(tag + QStringLiteral("hidden name opacity")));
        QVERIFY2(inkPixels(shot, namedItem(temperature, QStringLiteral("cellRowName")), QColor(hex(m_theme->property("dim"))), 30) > 0,
                 qPrintable(tag + QStringLiteral("no dim ink on the hidden name")));
        for (QQuickItem* caption : captions) {
            QVERIFY2(hex(caption->property("color")) == hex(m_theme->property("dim")) && caption->opacity() == 1.0,
                     qPrintable(tag + caption->property("text").toString()));
            const QFont f = caption->property("font").value<QFont>();
            QVERIFY2(f.pixelSize() == 11 && f.bold(), qPrintable(tag + caption->property("text").toString()));
        }
        for (QQuickItem* badge : badges) {
            QVERIFY(badge->isVisible());
            QObject* border = badge->property("border").value<QObject*>();
            QVERIFY2(border->property("width").toReal() == 1.0 && hex(border->property("color")) == hex(m_theme->property("dim")),
                     qPrintable(tag + QStringLiteral("badge ring")));
            // Chunk 8: the badge reads >= 3:1 on the selected row.
            const QColor badgeInk = badge->property("color").value<QColor>();
            QVERIFY2(contrastRatio(badgeInk, selectedGround) >= 3.0,
                     qPrintable(tag + QStringLiteral("badge %1 on the selected row %2: %3:1").arg(badgeInk.name(), selectedGround.name())
                                          .arg(contrastRatio(badgeInk, selectedGround), 0, 'f', 2)));
        }
        // Hovered (not selected): ctlHover, no bar, unlike the selected row.
        QTest::mouseMove(m_window, sceneCenter(time).toPoint() + QPoint(60, 1));
        QTest::mouseMove(m_window, sceneCenter(time).toPoint() + QPoint(60, 0));
        settle();
        shot = m_window->grabWindow();
        const QColor hoverGround = shot.pixelColor(time->mapToScene(QPointF(time->width() / 2, 2)).toPoint());
        QVERIFY2(hoverGround.name() == hex(m_theme->property("ctlHover")), qPrintable(tag + QStringLiteral("hover ") + hoverGround.name()));
        QVERIFY2(hoverGround != selectedGround, qPrintable(tag + QStringLiteral("selected looks hovered")));
        QVERIFY2(!namedItem(time, QStringLiteral("cellRowBar"))->isVisible(), qPrintable(tag + QStringLiteral("bar on a hovered row")));
        QTest::mouseMove(m_window, away);
        settle();
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // A half-typed Size, then a click on another row: the value commits to
    // the cell it was typed for, then the selection moves.
    spin->forceActiveFocus(Qt::MouseFocusReason);
    settle();
    QMetaObject::invokeMethod(spin->property("contentItem").value<QObject*>(), "selectAll");
    QTest::keyClick(m_window, Qt::Key_4);
    QTest::keyClick(m_window, Qt::Key_2);
    settle();
    QCOMPARE(scene->property("log").toStringList(), QStringList());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(time).toPoint() + QPoint(60, 0));
    settle();
    QCOMPARE(scene->property("log").toStringList(), QStringList({ QStringLiteral("depth:42") }));
    QCOMPARE(generator->property("selectedCellId").toString(), QStringLiteral("time"));
    // A second click on the selected row clears the selection.
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(time).toPoint() + QPoint(60, 0));
    settle();
    QCOMPARE(generator->property("selectedCellId").toString(), QString());
    QTest::mouseMove(m_window, away);
    settle();

    // The badges repeat the canvas dots' colours, in their order.
    QCOMPARE(hex(badges.at(0)->property("color")), QStringLiteral("#00ffff")); // font: cyan
    QCOMPARE(hex(badges.at(1)->property("color")), QStringLiteral("#ff00ff")); // colour: magenta
    QCOMPARE(hex(badges.at(2)->property("color")), QStringLiteral("#ffa500")); // shadow: orange
    // A hidden cell's row selects nothing.
    QCOMPARE(generator->property("showTemperature").toBool(), false);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(temperature).toPoint() + QPoint(60, 0));
    settle();
    QCOMPARE(generator->property("selectedCellId").toString(), QString());
    // The eye box writes the generator's flag, and still shows an outside
    // change after it was clicked.
    QQuickItem* timeEye = namedItem(time, QStringLiteral("cellRowEye"));
    QVERIFY(timeEye && timeEye->property("checked").toBool());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier,
                      sceneCenter(timeEye->property("indicator").value<QQuickItem*>()).toPoint());
    settle();
    QCOMPARE(generator->property("showTime").toBool(), false);
    QCOMPARE(timeEye->property("checked").toBool(), false);
    generator->setProperty("showTime", true);
    settle();
    QCOMPARE(timeEye->property("checked").toBool(), true);
    QTest::mouseMove(m_window, away);
    settle();
}

// A per-cell font or colour override reaches the generator through
// setCellFont / setCellLabelColor / setCellValueColor, which emit
// cellLayoutChanged and nothing else: the row's badges must follow that
// signal (they used to wait for the next cellsChanged or selection change).
void AppChromeTest::cellsListBadgesFollowACellOverride()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> scene(createScene(QByteArray("import QtQuick\nimport QtQuick.Controls\nimport UnabaraTheme\n"
        "Rectangle {\n"
        "    width: 420\n"
        "    height: 900\n"
        "    color: Theme.panel\n"
        "    property alias cells: cells\n"
        "    CellsPanel {\n"
        "        id: cells\n"
        "        x: 14\n"
        "        y: 40\n"
        "        width: 392\n"
        "        cellModel: ListModel { ListElement { cellId: \"tank_0\"; visible: true; tankIndex: 0 } }\n"
        "        generator: ") + kEditorGeneratorStub + "\n"
        "    }\n"
        "}\n", QStringLiteral("app_chrome_test_cells_badges_scene.qml")));
    QVERIFY(scene);
    auto* cells = scene->property("cells").value<QQuickItem*>();
    QVERIFY(cells);
    QObject* generator = cells->property("generator").value<QObject*>();
    QVERIFY(generator);
    QQuickItem* depth = nullptr;
    for (QQuickItem* r : namedItems(cells, QStringLiteral("cellRow")))
        if (r->property("cellId").toString() == QStringLiteral("depth") && r->isVisible())
            depth = r;
    QVERIFY(depth);
    const auto shown = [&] {
        int n = 0;
        for (QQuickItem* badge : namedItems(depth, QStringLiteral("cellRowBadge")))
            n += badge->isVisible() ? 1 : 0;
        return n;
    };
    settle();
    QCOMPARE(shown(), 0);
    // What the real setters do: change the cell silently (`quiet` is changed
    // in place, so no binding sees it), then emit cellLayoutChanged.
    QJSValue quiet = generator->property("quiet").value<QJSValue>();
    QVERIFY(quiet.isObject());
    quiet.setProperty(QStringLiteral("customId"), QStringLiteral("depth"));
    settle();
    QCOMPARE(shown(), 0);
    QMetaObject::invokeMethod(generator, "cellLayoutChanged");
    settle();
    QCOMPARE(shown(), 3);
    // Their colours are the badge tokens (darker shades in light: the
    // canvas dots' cyan / magenta / orange were 1.19-2.98:1 on a light
    // panel), >= 3:1 on the panel in both schemes.
    for (const char* scheme : { "light", "dark" }) {
        setLookAndScheme(QStringLiteral("unabara"), QLatin1String(scheme));
        QStringList want;
        for (const char* token : { "badgeFont", "badgeColor", "badgeShadow" })
            want << hex(m_theme->property(token));
        QStringList got;
        for (QQuickItem* badge : namedItems(depth, QStringLiteral("cellRowBadge")))
            got << hex(badge->property("color"));
        QCOMPARE(got, want);
        for (const QString& c : got)
            QVERIFY2(contrastRatio(QColor(c), m_theme->property("panel").value<QColor>()) >= 3.0,
                     qPrintable(QLatin1String(scheme) + QLatin1Char(' ') + c));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    // ... and back (the reset invokables emit cellsChanged).
    quiet.setProperty(QStringLiteral("customId"), QString());
    QMetaObject::invokeMethod(generator, "cellsChanged");
    settle();
    QCOMPARE(shown(), 0);
}

// The template font scale shared with the C++ renderer (overlay_gen.cpp
// getScaledFontSize(font, 1.8)): at scale 1 a 50 pt cell font is drawn at
// 90 and a size-5 shadow at 9 px — a factor of 1.75 (88) or 1.8 x 1.03 (93)
// cannot pass, which a small font at a small scale could (Math.round hides
// it). Plus the two statements pinned to their end.
void AppChromeTest::overlayCellFontFactorIsTheRenderers()
{
    bool ok = false;
    QStringList statements;
    for (const SourceLine& line : readSource(QStringLiteral(APP_QML_DIR "/InteractiveOverlayPreview.qml"), &ok))
        statements << line.code.trimmed();
    QVERIFY(ok);
    QCOMPARE(statements.count(QStringLiteral("var scaledSize = f.pointSize * 1.8 * scaleX")), 1);
    QCOMPARE(statements.count(QStringLiteral("pointSize: Math.max(1, Math.round(scaledSize)),")), 1);
    QCOMPARE(statements.count(QStringLiteral("return Math.max(1, model.shadowSize * 1.8 * scaleX)")), 1);

    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    const QString art = QDir(QStringLiteral(APP_QML_DIR "/../../../resources/images/DC_Faces")).absoluteFilePath(QStringLiteral("unabara_round_ocean.png"));
    QVERIFY(QFile::exists(art));
    QScopedPointer<QQuickItem> preview(createScene(QByteArray("import QtQuick\nimport UnabaraTheme\n"
        "InteractiveOverlayPreview {\n"
        "    width: 800\n"
        "    height: 400\n"
        "    dive: QtObject {}\n"
        "    cellModel: ListModel { id: cells }\n"
        "    generator: ") + kEditorGeneratorStub + "\n"
        "    Component.onCompleted: {\n"
        "        generator.templatePath = \"" + art.toUtf8() + "\"\n"
        "        cells.append({ cellId: \"depth\", cellType: 0, visible: true,\n"
        "                       font: { family: Theme.uiFamily, pointSize: 50, bold: false, italic: false },\n"
        "                       labelColor: \"#ffffff\", valueColor: \"#ffffff\", displayText: \"DEPTH\\n12.3 m\",\n"
        "                       calculatedSize: { width: 100, height: 40 }, hasCustomFont: false,\n"
        "                       hasCustomLabelColor: false, hasCustomValueColor: false, shadowEnabled: true,\n"
        "                       shadowType: 0, shadowColor: \"#000000\", shadowOpacity: 0.7, shadowSize: 5,\n"
        "                       hasCustomShadow: false, hAlign: 0, vAlign: 0, hasFixedSize: false,\n"
        "                       fixedSize: { width: 0, height: 0 }, position: { x: 0.2, y: 0.3 }, tankIndex: -1 })\n"
        "    }\n"
        "}\n",
        QStringLiteral("app_chrome_test_factor_scene.qml")));
    QVERIFY(preview);
    QObject* repeater = preview->property("cellRepeater").value<QObject*>();
    QVERIFY(repeater);
    QQuickItem* cell = nullptr;
    for (int i = 0; i < 100 && !cell; ++i) {
        QTest::qWait(20);
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem*, cell), Q_ARG(int, 0));
        if (cell && cell->parentItem()->width() <= 0)
            cell = nullptr;
    }
    QVERIFY2(cell, "no cell in a sized container (the background art did not load?)");
    // Scale exactly 1: the template is as wide as the container.
    QObject* generator = preview->property("generator").value<QObject*>();
    generator->setProperty("templateWidth", cell->parentItem()->width());
    generator->setProperty("templateHeight", cell->parentItem()->height());
    settle();
    QCOMPARE(cell->property("cellFont").value<QFont>().pointSize(), 90);
    QCOMPARE(cell->property("shadowPx").toReal(), 9.0);
}

// The Edit canvas's cell borders (selection, overlap) are edit chrome ON
// TOP of the cell: drawn as the cell's own border they lay under its 50 %
// black plate, and lime showed as #007f00, red as #7f0000.
void AppChromeTest::overlayCellBordersPaintOverThePlate()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    const QString art = QDir(QStringLiteral(APP_QML_DIR "/../../../resources/images/DC_Faces")).absoluteFilePath(QStringLiteral("unabara_round_ocean.png"));
    QVERIFY(QFile::exists(art));
    const QByteArray cellFields(", cellType: 0, visible: true,\n"
        "                       font: { family: Theme.uiFamily, pointSize: 20, bold: false, italic: false },\n"
        "                       labelColor: \"#ffffff\", valueColor: \"#ffffff\", displayText: \"DEPTH\\n12.3 m\",\n"
        "                       calculatedSize: { width: 100, height: 40 }, hasCustomFont: false,\n"
        "                       hasCustomLabelColor: false, hasCustomValueColor: false, shadowEnabled: false,\n"
        "                       shadowType: 0, shadowColor: \"#000000\", shadowOpacity: 0.7, shadowSize: 2,\n"
        "                       hasCustomShadow: false, hAlign: 0, vAlign: 0, hasFixedSize: false,\n"
        "                       fixedSize: { width: 0, height: 0 }, tankIndex: -1");
    QScopedPointer<QQuickItem> preview(createScene(QByteArray("import QtQuick\nimport UnabaraTheme\n"
        "InteractiveOverlayPreview {\n"
        "    width: 800\n"
        "    height: 400\n"
        "    dive: QtObject {}\n"
        "    cellModel: ListModel { id: cells }\n"
        "    generator: ") + kEditorGeneratorStub + "\n"
        "    Component.onCompleted: {\n"
        "        generator.templatePath = \"" + art.toUtf8() + "\"\n"
        "        cells.append({ cellId: \"depth\"" + cellFields + ", position: { x: 0.2, y: 0.3 } })\n"
        "        cells.append({ cellId: \"time\"" + cellFields + ", position: { x: 0.2, y: 0.3 } })\n"
        "    }\n"
        "}\n",
        QStringLiteral("app_chrome_test_borders_scene.qml")));
    QVERIFY(preview);
    QObject* repeater = preview->property("cellRepeater").value<QObject*>();
    QVERIFY(repeater);
    // Two cells on top of each other: both flagged as overlapping, `time`
    // (the later delegate) on top.
    QQuickItem* time = nullptr;
    for (int i = 0; i < 100 && !time; ++i) {
        QTest::qWait(20);
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem*, time), Q_ARG(int, 1));
        if (time && time->parentItem()->width() <= 0)
            time = nullptr;
    }
    QVERIFY2(time, "no cells in a sized container (the background art did not load?)");
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
    // On the bottom edge, a quarter along and one pixel in: inside the 3 px
    // border, under the plate (rounded at the corners only), and clear of
    // the resize handles a selected cell carries at corners and mid-edges.
    const auto edge = [&] {
        QTest::qWait(350);              // the 150 ms border transition
        const QImage shot = m_window->grabWindow();
        return hexAt(shot, time, QPointF(time->width() / 4, time->height() - 1.5));
    };
    QTRY_VERIFY(time->property("overlapping").toBool());
    QCOMPARE(edge(), QStringLiteral("#ff0000"));      // red, not #7f0000
    // Selected wins over overlapping.
    preview->setProperty("selectedCellId", QStringLiteral("time"));
    QCOMPARE(edge(), QStringLiteral("#00ff00"));      // lime, not #007f00

    // Two tones (chunk 8): the lime frame has a 1 px Theme.chromeShade
    // companion just outside it, so that on white art (lime 1.37:1) or
    // black art one of the two reads >= 3:1 against the art. The shade
    // takes no input and leaves the cell's box alone. (The `depth` cell
    // under `time` is overlapping: its red frame's shade lies under this
    // one, so the shade pixel is two shades deep here.)
    QTemporaryDir grounds;
    QVERIFY(grounds.isValid());
    QObject* generator = preview->property("generator").value<QObject*>();
    for (const QColor ground : { QColor(Qt::white), QColor(Qt::black) }) {
        const QString file = grounds.filePath(ground.name().mid(1) + QStringLiteral(".png"));
        QImage img(400, 200, QImage::Format_RGB32);
        img.fill(ground);
        QVERIFY(img.save(file));
        generator->setProperty("templatePath", file);
        // The art is loaded asynchronously and the cell is then laid out
        // again over it: wait for the picture to be there — the art under
        // the cell, the frame on its edge, no frame colour outside it —
        // not for a fixed time.
        // (The cell's size follows the art: its width is read anew each
        // time.)
        QTRY_VERIFY([&] {
            const QImage now = m_window->grabWindow();
            const QPointF x(time->width() / 4, 0);
            return QColor(hexAt(now, time, x + QPointF(0, time->height() + 6.5))) == ground
                   && QColor(hexAt(now, time, x + QPointF(0, time->height() - 1.5))) == QColor(Qt::green)
                   && QColor(hexAt(now, time, x + QPointF(0, time->height() + 0.5))) != QColor(Qt::green);
        }());
        settle();
        const QImage shot = m_window->grabWindow();
        const QPointF at(time->width() / 4, 0);
        const QColor line(hexAt(shot, time, at + QPointF(0, time->height() - 1.5)));
        const QColor shade(hexAt(shot, time, at + QPointF(0, time->height() + 0.5)));
        const QColor art(hexAt(shot, time, at + QPointF(0, time->height() + 6.5)));
        const QString tag = ground.name() + QStringLiteral(" art: lime ") + line.name() + QStringLiteral(" shade ")
                            + shade.name() + QStringLiteral(" ground ") + art.name();
        qInfo("%s: %.2f / %.2f", qPrintable(tag), contrastRatio(line, art), contrastRatio(shade, art));
        QCOMPARE(art, ground);
        QCOMPARE(line, QColor(Qt::green));
        QVERIFY2(std::max(contrastRatio(line, art), contrastRatio(shade, art)) >= 3.0, qPrintable(tag));
        if (ground == QColor(Qt::white))
            QVERIFY2(contrastRatio(shade, art) >= 3.0, qPrintable(tag + QStringLiteral(": no dark second tone")));
    }
    // The shade sits 1 px outside the cell's box (the box itself is the
    // cell's: its size follows the art, never the chrome).
    QQuickItem* shadeItem = namedItem(time, QStringLiteral("cellFrameShade"));
    QVERIFY2(shadeItem, "no cellFrameShade item");
    QCOMPARE(shadeItem->mapRectToItem(time, QRectF(0, 0, shadeItem->width(), shadeItem->height())),
             QRectF(-1, -1, time->width() + 2, time->height() + 2));
    QCOMPARE(shadeItem->acceptedMouseButtons(), Qt::NoButton);
    QVERIFY(shadeItem->childItems().isEmpty());
}

// The C++ renderer's cell box is the text plus 8 TEMPLATE pixels, the text
// 4 in (overlay_gen.cpp cellGeometry). The Edit canvas shows the template
// scaled down, so its boxes take that padding scaled too: with a fixed 8
// screen pixels every box was too big on a small canvas, and cells that do
// not touch in the render were flagged as overlapping (960x600 window).
void AppChromeTest::overlayCellPaddingScalesWithTheView()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    const QString art = QDir(QStringLiteral(APP_QML_DIR "/../../../resources/images/DC_Faces")).absoluteFilePath(QStringLiteral("unabara_round_ocean.png"));
    QVERIFY(QFile::exists(art));
    const QByteArray cellFields(", cellType: 0, visible: true,\n"
        "                       font: { family: Theme.uiFamily, pointSize: 40, bold: false, italic: false },\n"
        "                       labelColor: \"#ffffff\", valueColor: \"#ffffff\", displayText: \"DEPTH\\n12.3 m\",\n"
        "                       calculatedSize: { width: 100, height: 40 }, hasCustomFont: false,\n"
        "                       hasCustomLabelColor: false, hasCustomValueColor: false, shadowEnabled: false,\n"
        "                       shadowType: 0, shadowColor: \"#000000\", shadowOpacity: 0.7, shadowSize: 2,\n"
        "                       hasCustomShadow: false, hAlign: 0, vAlign: 0, hasFixedSize: false,\n"
        "                       fixedSize: { width: 0, height: 0 }, tankIndex: -1");
    QScopedPointer<QQuickItem> preview(createScene(QByteArray("import QtQuick\nimport UnabaraTheme\n"
        "InteractiveOverlayPreview {\n"
        "    width: 800\n"
        "    height: 400\n"
        "    dive: QtObject {}\n"
        "    cellModel: ListModel { id: cells }\n"
        "    generator: ") + kEditorGeneratorStub + "\n"
        "    Component.onCompleted: {\n"
        "        generator.templatePath = \"" + art.toUtf8() + "\"\n"
        "        cells.append({ cellId: \"depth\"" + cellFields + ", position: { x: 0.2, y: 0.1 } })\n"
        "    }\n"
        "    function addBelow(y) { cells.append({ cellId: \"time\"" + cellFields + ", position: { x: 0.2, y: y } }) }\n"
        "}\n",
        QStringLiteral("app_chrome_test_padding_scene.qml")));
    QVERIFY(preview);
    QObject* repeater = preview->property("cellRepeater").value<QObject*>();
    QVERIFY(repeater);
    QQuickItem* depth = nullptr;
    for (int i = 0; i < 100 && !depth; ++i) {
        QTest::qWait(20);
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem*, depth), Q_ARG(int, 0));
        if (depth && depth->parentItem()->width() <= 0)
            depth = nullptr;
    }
    QVERIFY2(depth, "no cell in a sized container (the background art did not load?)");
    QQuickItem* container = depth->parentItem();
    QQuickItem* text = namedItem(depth, QStringLiteral("cellText"));
    QVERIFY(text);
    QObject* generator = preview->property("generator").value<QObject*>();

    // Scale 1 (the template is as large as the container): the renderer's
    // own numbers.
    generator->setProperty("templateWidth", container->width());
    generator->setProperty("templateHeight", container->height());
    settle();
    QCOMPARE(depth->width(), text->width() + 8);
    QCOMPARE(depth->height(), text->height() + 8);
    QCOMPARE(text->position(), QPointF(4, 4));

    // Scale 1/4: 2 px of padding, the text 1 px in.
    generator->setProperty("templateWidth", container->width() * 4);
    generator->setProperty("templateHeight", container->height() * 4);
    settle();
    QCOMPARE(depth->width(), text->width() + 2);
    QCOMPARE(depth->height(), text->height() + 2);
    QCOMPARE(text->position(), QPointF(1, 1));

    // A second cell one screen pixel under the first one's box: 4 template
    // pixels apart in the render, so not overlapping here either.
    const int runsBefore = preview->property("detectOverlapsCount").toInt();
    const qreal below = depth->y() + text->height() + 2 + 1;
    QMetaObject::invokeMethod(preview.data(), "addBelow", Q_ARG(QVariant, below / container->height()));
    QQuickItem* time = nullptr;
    for (int i = 0; i < 100 && !time; ++i) {
        QTest::qWait(20);
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem*, time), Q_ARG(int, 1));
    }
    QVERIFY(time);
    QTRY_VERIFY(preview->property("detectOverlapsCount").toInt() > runsBefore);
    settle();
    QVERIFY2(qAbs(time->y() - below) < 0.01, qPrintable(QString::number(time->y())));
    QVERIFY(!depth->property("overlapping").toBool());
    QVERIFY(!time->property("overlapping").toBool());
}

// OverlayEditor's onSelectedCellIdChanged re-runs getters that test the
// sibling binding hasSelection. Declared BEFORE selectedCellId it always
// holds the new value there. Swapped, a bare component reads the OLD value
// (a newly selected cell would show the GLOBAL values); in the real file the
// swap was measured harmless on Qt 6.8.3 and 6.10.3, because other readers of
// hasSelection happen to refresh it first — nothing to rely on, and no
// runtime test can see the swap. So the order is pinned at the source, with
// its comment.
void AppChromeTest::overlayEditorSelectionDeclarationOrder()
{
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/OverlayEditor.qml"), &ok);
    QVERIFY(ok);
    const qsizetype hasSelection = code.indexOf(QLatin1String("property bool hasSelection:"));
    const qsizetype selectedCellId = code.indexOf(QLatin1String("property string selectedCellId:"));
    QVERIFY(hasSelection > 0 && selectedCellId > 0);
    QCOMPARE(code.count(QLatin1String("property bool hasSelection:")), 1);
    QCOMPARE(code.count(QLatin1String("property string selectedCellId:")), 1);
    QVERIFY2(hasSelection < selectedCellId, "hasSelection must be declared before selectedCellId");
    QFile raw(QStringLiteral(APP_QML_DIR "/OverlayEditor.qml"));
    QVERIFY(raw.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY2(QString::fromUtf8(raw.readAll()).contains(QLatin1String("KEEP THIS ORDER")), "the order comment is gone");
}

// The QML generator stubs stand in for OverlayGenerator (linked in through
// unabara_testlib, never constructed): every member a stub declares must
// exist on the real class — a renamed property, signal or invokable would
// otherwise leave these tests green against an editor that no longer works.
// And the one behaviour the editor stub copies: the five shadow properties
// share ONE notify signal, shadowChanged (OverlayEditor listens to it).
void AppChromeTest::overlayGeneratorStubsMatchTheRealGenerator()
{
    const QMetaObject& real = OverlayGenerator::staticMetaObject;
    const auto hasMethod = [&real](const QString& name, bool wantSignal) {
        for (int i = 0; i < real.methodCount(); ++i) {
            const QMetaMethod m = real.method(i);
            if (QString::fromLatin1(m.name()) == name && (m.methodType() == QMetaMethod::Signal) == wantSignal)
                return true;
        }
        return false;
    };
    // Test-only members: which cell carries overrides, which cell a Render
    // click hits, the calls a test reads back.
    static const QStringList testOnly = { QStringLiteral("customId"), QStringLiteral("quiet"), QStringLiteral("hitId"),
                                          QStringLiteral("calls") };
    static const QRegularExpression propertyRx(QStringLiteral("\\bproperty \\w+ (\\w+)"));
    static const QRegularExpression signalRx(QStringLiteral("\\bsignal (\\w+)\\("));
    static const QRegularExpression functionRx(QStringLiteral("\\bfunction (\\w+)\\("));
    QStringList missing;
    int members = 0;
    for (const char* stub : { kGeneratorStub, kEditorGeneratorStub }) {
        const QString text = QString::fromUtf8(stub);
        for (QRegularExpressionMatchIterator it = propertyRx.globalMatch(text); it.hasNext(); ++members) {
            const QString name = it.next().captured(1);
            if (!testOnly.contains(name) && real.indexOfProperty(name.toLatin1().constData()) < 0)
                missing << QStringLiteral("property ") + name;
        }
        for (QRegularExpressionMatchIterator it = signalRx.globalMatch(text); it.hasNext(); ++members) {
            const QString name = it.next().captured(1);
            if (!hasMethod(name, true))
                missing << QStringLiteral("signal ") + name;
        }
        for (QRegularExpressionMatchIterator it = functionRx.globalMatch(text); it.hasNext(); ++members) {
            const QString name = it.next().captured(1);
            if (!hasMethod(name, false))
                missing << QStringLiteral("invokable ") + name;
        }
    }
    QVERIFY2(members > 100, qPrintable(QString::number(members)));
    QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("not on the real OverlayGenerator: ") + missing.join(QStringLiteral(", "))));
    for (const char* name : { "shadowEnabled", "shadowType", "shadowColor", "shadowSize", "shadowOpacity" }) {
        const int index = real.indexOfProperty(name);
        QVERIFY2(index >= 0, name);
        QCOMPARE(QByteArray(real.property(index).notifySignal().name()), QByteArray("shadowChanged"));
    }
}

// ── chunk 5: the Profile Editor ─────────────────────────────────

namespace {

// A QML stand-in for the ProfileGenerator members ProfileEditor reads:
// plain notifying properties (their initial values are the editor's own
// fallbacks), and the one invokable.
const char kProfileGeneratorStub[] = R"QML(QtObject {
        property color backgroundColor: "#000000"; property real backgroundOpacity: 0.0
        property color curveColor: "#800080"; property int curveWidth: 2
        property color decoZoneColor: "#ff0000"; property real decoZoneOpacity: 0.35
        property color indicatorColor: "#00ff00"; property int indicatorMode: 0
        property int indicatorRadius: 8; property int pulsePeriodMs: 2000
        property int outputWidth: 1920; property int outputHeight: 400
        property bool gridEnabled: false; property int gridDepthInterval: 10
        property int gridTimeInterval: 600; property color gridColor: "#b4b4b4"
        property real gridOpacity: 0.5; property int gridLineWidth: 1; property bool gridShowLabels: true
        function applyColorScheme(p, s) {}
    })QML";

// The real ProfileEditor as main.qml nests it on tab 1: SplitView ->
// SidePanel -> its ScrollView -> the editor at the panel's available width.
// The canvas stand-in takes the focus away from a field (`sink`).
QByteArray profileSceneQml()
{
    return QByteArray("import QtQuick\nimport QtQuick.Controls\nimport UnabaraTheme\n"
                      "SplitView {\n"
                      "    width: 1000\n"
                      "    height: 1000\n"
                      "    orientation: Qt.Horizontal\n"
                      "    property alias panel: panel\n"
                      "    property alias editor: editor\n"
                      "    property alias sink: sink\n"
                      "    Rectangle { id: sink; SplitView.fillWidth: true; SplitView.minimumWidth: 300; color: Theme.canvas }\n"
                      "    SidePanel {\n"
                      "        id: panel\n"
                      "        title: \"Profile Editor\"\n"
                      "        initialWidth: 400\n"
                      "        minimumExpandedWidth: 280\n"
                      "        ProfileEditor {\n"
                      "            id: editor\n"
                      "            width: panel.availableWidth\n"
                      "            generator: ") + kProfileGeneratorStub + "\n"
           "        }\n"
           "    }\n"
           "}\n";
}

// The eight plain `value:` SpinBoxes: objectName, generator property, two
// typed values and an outside one (inside from..to, steps respected).
struct ProfileSpin {
    const char* name;
    const char* prop;
    int typedEnter;
    int typedFocus;
    int outside;
};
const ProfileSpin kProfileSpins[] = {
    { "curveWidthSpin", "curveWidth", 7, 9, 12 },
    { "radiusSpin", "indicatorRadius", 11, 13, 20 },
    { "pulseSpin", "pulsePeriodMs", 3000, 4500, 6000 },
    { "widthSpin", "outputWidth", 1280, 960, 2560 },
    { "heightSpin", "outputHeight", 720, 480, 1080 },
    { "gridDepthIntervalSpin", "gridDepthInterval", 5, 15, 25 },
    { "gridTimeIntervalSpin", "gridTimeInterval", 300, 900, 1200 },
    { "gridLineWidthSpin", "gridLineWidth", 3, 5, 7 },
};

} // namespace

QQmlContext* AppChromeTest::profileContext()
{
    if (!m_profileContext) {
        m_overlayGeneratorStub = create("import QtQuick\nQtObject {\n"
                                        "    property bool hasColorScheme: false\n"
                                        "    property color labelColor: \"#ffffff\"\n"
                                        "    property color valueColor: \"#ffffff\"\n"
                                        "    property color shadowColor: \"#000000\"\n"
                                        "    property bool hasPrimaryColor: false\n"
                                        "    property bool hasSecondaryColor: false\n"
                                        "    property color primaryColor: \"#000000\"\n"
                                        "    property color secondaryColor: \"#000000\"\n}\n");
        if (m_overlayGeneratorStub)
            m_overlayGeneratorStub->setParent(this);
        m_profileContext = new QQmlContext(editorContext(), this);
        m_profileContext->setContextProperty(QStringLiteral("overlayGenerator"), m_overlayGeneratorStub);
    }
    return m_profileContext;
}

QQuickItem* AppChromeTest::createProfileScene()
{
    QQuickItem* split = createScene(profileSceneQml(), QStringLiteral("app_chrome_test_profile_scene.qml"), profileContext());
    if (!split)
        return nullptr;
    auto* editor = split->property("editor").value<QQuickItem*>();
    for (QQuickItem* it : descendants(editor))
        if (it->property("settingsKey").isValid() && it->property("expanded").isValid())
            QMetaObject::invokeMethod(it, "expandNow");
    settle();
    return split;
}

QStringList AppChromeTest::spinBoxContract(QQuickItem* box, QObject* source, const char* prop, int typedEnter,
                                           int typedFocus, int outside, QQuickItem* sink, QQuickItem* panel)
{
    const QString tag = box->objectName() + QStringLiteral(": ");
    if (!box->isVisible() || !box->isEnabled())
        return { tag + QStringLiteral("not visible and enabled: the contract would not be exercised") };
    if (panel) {
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(box)));
        settle();
    }
    QStringList fails;
    const int start = source->property(prop).toInt();
    const QMetaObject* mo = source->metaObject();
    QSignalSpy modified(box, SIGNAL(valueModified()));
    QSignalSpy changed(source, mo->property(mo->indexOfProperty(prop)).notifySignal());
    QObject* field = box->property("contentItem").value<QObject*>();
    const auto shownDigits = [&]() {
        QString t = field->property("text").toString();
        t.remove(QRegularExpression(QStringLiteral("[^0-9]")));
        return t;
    };
    // `writes`: how often the source changed (the box's commits, plus the
    // test's own outside write once it happened).
    const auto state = [&](const QString& step, int value, int modifiedCount, int writes) {
        if (box->property("value").toInt() != value || source->property(prop).toInt() != value
                || modified.count() != modifiedCount || changed.count() != writes)
            fails << tag + step + QStringLiteral(": box %1, source %2, valueModified x%3, source changed x%4 (want %5, x%6, x%7)")
                                      .arg(box->property("value").toInt()).arg(source->property(prop).toInt())
                                      .arg(modified.count()).arg(changed.count()).arg(value).arg(modifiedCount).arg(writes);
    };
    const auto type = [&](int value) {
        box->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const QChar ch : QString::number(value)) // keyClicks() exists for QWidget only
            QTest::keyClick(m_window, ch.toLatin1());
        settle();
    };
    if (box->property("value").toInt() != start)
        fails << tag + QStringLiteral("shows %1, the source holds %2").arg(box->property("value").toInt()).arg(start);

    // Typed, not committed: nothing applied. Then Enter: exactly once.
    type(typedEnter);
    if (shownDigits() != QString::number(typedEnter))
        fails << tag + QStringLiteral("typing did not reach the field (%1)").arg(field->property("text").toString());
    state(QStringLiteral("typed"), start, 0, 0);
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    state(QStringLiteral("Enter"), typedEnter, 1, 1);
    // Typed, then the focus leaves: exactly once more.
    type(typedFocus);
    state(QStringLiteral("typed again"), typedEnter, 1, 1);
    sink->forceActiveFocus();
    settle();
    if (box->hasActiveFocus())
        fails << tag + QStringLiteral("kept the focus");
    state(QStringLiteral("focus loss"), typedFocus, 2, 2);
    // From outside: shown (value and text), nothing re-applied.
    source->setProperty(prop, outside);
    settle();
    if (box->property("value").toInt() != outside || shownDigits() != QString::number(outside) || modified.count() != 2)
        fails << tag + QStringLiteral("outside change to %1: box %2, text '%3', valueModified x%4")
                           .arg(outside).arg(box->property("value").toInt()).arg(field->property("text").toString())
                           .arg(modified.count());
    // The wheel over the box changes nothing (and the notches did land).
    WheelCounter counter;
    box->installEventFilter(&counter);
    sendWheelAt(sceneCenter(box), QPoint(0, 120));
    sendWheelAt(sceneCenter(box), QPoint(0, -120));
    box->removeEventFilter(&counter);
    if (counter.count == 0)
        fails << tag + QStringLiteral("no wheel event reached the box");
    state(QStringLiteral("wheel"), outside, 2, 3);
    source->setProperty(prop, start);
    settle();
    return fails;
}

// The rows of every Profile Editor grid in tab 0's vocabulary: the label in
// the fixed 112 px RowLabel column (Theme.dim, Theme.off while disabled,
// regular weight, no trailing colon; a long one wraps), 10 px to the
// control, 8 px between rows, every row at least one control high; the
// template-colours hint dim at 12 px; the opacity readouts in the number
// face right-aligned in 44 px with their toFixed(2) format; the grid units
// dim in the number face. Live across every look / scheme switch, the
// look-only ones included, with the grid off and on.
void AppChromeTest::profileEditorRowsFollowTheMock()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createProfileScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    QQuickItem* pulseBox = namedItem(editor, QStringLiteral("pulseSpin"));
    QVERIFY(pulseBox);
    QVERIFY2(!pulseBox->isVisible(), "the pulse-period box shows in Static mode");
    generator->setProperty("indicatorMode", 1); // the pulse-period row shows
    settle();
    QVERIFY(pulseBox->isVisible());

    QList<QQuickItem*> grids;
    for (QQuickItem* it : descendants(editor))
        if (it->inherits("QQuickGridLayout"))
            grids << it;
    QCOMPARE(grids.size(), 7);
    const QList<QQuickItem*> rowLabels = namedItems(editor, QStringLiteral("rowLabel"));
    QStringList texts;
    for (QQuickItem* label : rowLabels)
        texts << label->property("text").toString();
    QCOMPARE(texts, QStringList({ QStringLiteral("Color"), QStringLiteral("Opacity"), QStringLiteral("Color"),
                                  QStringLiteral("Thickness (px)"), QStringLiteral("Color"), QStringLiteral("Opacity"),
                                  QStringLiteral("Color"), QStringLiteral("Mode"), QStringLiteral("Radius (px)"),
                                  QStringLiteral("Pulse period (ms)"), QStringLiteral("Width (px)"), QStringLiteral("Height (px)"),
                                  QStringLiteral("Depth interval"), QStringLiteral("Time interval"), QStringLiteral("Color"),
                                  QStringLiteral("Opacity"), QStringLiteral("Line width (px)") }));
    QStringList bad;
    for (QQuickItem* grid : grids) {
        if (grid->property("columnSpacing").toReal() != 10 || grid->property("rowSpacing").toReal() != 8)
            bad << QStringLiteral("grid spacing %1 / %2").arg(grid->property("columnSpacing").toReal())
                       .arg(grid->property("rowSpacing").toReal());
        bool hasRows = false;
        for (QQuickItem* child : grid->childItems())
            hasRows = hasRows || child->objectName() == QLatin1String("rowLabel");
        if (!hasRows)
            continue; // the Template Colors hint + button
        // Each row starts at x 0 with a RowLabel or a spanning check box,
        // one control high at least.
        for (QQuickItem* child : grid->childItems()) {
            if (!child->isVisible() || child->x() != 0)
                continue;
            const bool label = child->objectName() == QLatin1String("rowLabel");
            const bool check = child->objectName() == QLatin1String("gridEnabledCheck")
                               || child->objectName() == QLatin1String("gridShowLabelsCheck");
            if (!label && !check)
                bad << QStringLiteral("first column holds a %1").arg(QString::fromLatin1(child->metaObject()->className()));
            if (child->height() < 28)
                bad << QStringLiteral("%1: row %2 px high").arg(child->property("text").toString()).arg(child->height());
        }
    }
    const qreal column = rowLabels.first()->mapToItem(editor, QPointF(0, 0)).x();
    QQuickItem* thickness = nullptr;
    for (QQuickItem* label : rowLabels) {
        const QString text = label->property("text").toString();
        if (text == QLatin1String("Thickness (px)"))
            thickness = label;
        if (text.endsWith(QLatin1Char(':')))
            bad << text + QStringLiteral(" keeps its colon");
        if (label->width() != 112)
            bad << QStringLiteral("%1: width %2").arg(text).arg(label->width());
        if (label->height() < 28)
            bad << QStringLiteral("%1: row %2 px high").arg(text).arg(label->height());
        if (label->mapToItem(editor, QPointF(0, 0)).x() != column)
            bad << QStringLiteral("%1: column at x %2, not %3").arg(text).arg(label->mapToItem(editor, QPointF(0, 0)).x()).arg(column);
        if (label->property("wrapMode").toInt() != int(QTextOption::WordWrap))
            bad << text + QStringLiteral(" does not wrap");
        if (label->property("lineCount").toInt() > 1 && text != QLatin1String("Pulse period (ms)"))
            bad << text + QStringLiteral(" wraps");
        if (label->property("verticalAlignment").toInt() != int(Qt::AlignVCenter))
            bad << text + QStringLiteral(" is not centred on its row");
        bool control = false;
        for (QQuickItem* sibling : label->parentItem()->childItems())
            control = control || (sibling->isVisible() && qAbs(sibling->x() - 122) < 0.01
                                  && sibling->y() < label->y() + label->height() && sibling->y() + sibling->height() > label->y());
        if (!control)
            bad << text + QStringLiteral(": no control 10 px after the label");
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char('\n'))));
    QCOMPARE(column, 14.0);
    QVERIFY(thickness);

    QQuickItem* hint = namedItem(editor, QStringLiteral("profileSchemeHint"));
    QQuickItem* readouts[] = { namedItem(editor, QStringLiteral("bgOpacityReadout")),
                               namedItem(editor, QStringLiteral("decoOpacityReadout")),
                               namedItem(editor, QStringLiteral("gridOpacityReadout")) };
    QQuickItem* units[] = { namedItem(editor, QStringLiteral("gridDepthUnit")), namedItem(editor, QStringLiteral("gridTimeUnit")) };
    QVERIFY(hint && readouts[0] && readouts[1] && readouts[2] && units[0] && units[1]);
    QCOMPARE(units[0]->property("text").toString(), QStringLiteral("m"));
    QCOMPARE(units[1]->property("text").toString(), QStringLiteral("sec"));
    QCOMPARE(readouts[0]->property("text").toString(), QStringLiteral("0.00"));
    QCOMPARE(readouts[1]->property("text").toString(), QStringLiteral("0.35"));
    QCOMPARE(readouts[2]->property("text").toString(), QStringLiteral("0.50"));

    const auto checkLook = [&](const QString& tag, bool gridOn) {
        QStringList fails;
        const QString dim = hex(m_theme->property("dim"));
        const QString off = hex(m_theme->property("off"));
        const QString numFamily = m_theme->property("numFamily").toString();
        const int numPx = m_theme->property("numPx").toInt();
        for (QQuickItem* label : rowLabels) {
            const QString want = label->isEnabled() ? dim : off;
            if (hex(label->property("color")) != want)
                fails << label->property("text").toString() + QStringLiteral(" ") + hex(label->property("color"));
            if (label->property("font").value<QFont>().bold())
                fails << label->property("text").toString() + QStringLiteral(" bold");
        }
        int disabled = 0;
        for (QQuickItem* label : rowLabels)
            disabled += !label->isEnabled();
        if (disabled != (gridOn ? 0 : 5))
            fails << QStringLiteral("%1 labels disabled").arg(disabled);
        for (const char* name : { "gridDepthIntervalSpin", "gridTimeIntervalSpin", "gridLineWidthSpin", "gridShowLabelsCheck" }) {
            QQuickItem* control = namedItem(editor, QLatin1String(name));
            if (!control || control->isEnabled() != gridOn)
                fails << QLatin1String(name) + QStringLiteral(" enabled with the grid off (or missing)");
        }
        if (hex(hint->property("color")) != dim || hint->property("font").value<QFont>().pixelSize() != 12
                || hint->opacity() != 1.0 || hint->property("wrapMode").toInt() != int(QTextOption::WordWrap))
            fails << QStringLiteral("hint %1 %2 px, opacity %3").arg(hex(hint->property("color")))
                         .arg(hint->property("font").value<QFont>().pixelSize()).arg(hint->opacity());
        for (QQuickItem* r : readouts) {
            const QFont f = r->property("font").value<QFont>();
            if (QFontInfo(f).family() != numFamily || f.pixelSize() != numPx)
                fails << r->objectName() + QStringLiteral(" %1 %2").arg(QFontInfo(f).family()).arg(f.pixelSize());
            if (r->width() != 44 || r->property("horizontalAlignment").toInt() != Qt::AlignRight)
                fails << r->objectName() + QStringLiteral(" column %1").arg(r->width());
        }
        for (QQuickItem* u : units) {
            const QFont f = u->property("font").value<QFont>();
            if (QFontInfo(f).family() != numFamily || f.pixelSize() != numPx)
                fails << u->objectName() + QStringLiteral(" %1 %2").arg(QFontInfo(f).family()).arg(f.pixelSize());
            if (hex(u->property("color")) != (gridOn ? dim : off))
                fails << u->objectName() + QStringLiteral(" colour ") + hex(u->property("color"));
        }
        // Painted: the label ink is the dim colour.
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(thickness)));
        settle();
        if (inkPixels(m_window->grabWindow(), thickness, QColor(dim), 30) == 0)
            fails << QStringLiteral("no dim ink on the Thickness label");
        QVERIFY2(fails.isEmpty(), qPrintable(tag + fails.join(QStringLiteral("; "))));
    };
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        generator->setProperty("gridEnabled", false);
        settle();
        checkLook(tag + QStringLiteral("grid off: "), false);
        generator->setProperty("gridEnabled", true);
        settle();
        checkLook(tag + QStringLiteral("grid on: "), true);
    }
    generator->setProperty("gridEnabled", false);
    generator->setProperty("indicatorMode", 0);
    settle();
}

// The five colour swatches (mock .swatch): 44 x 28, left-aligned in the
// control column, a 1 px Theme.ctlBorder outline WHATEVER the colour —
// painted, with every swatch white and with every swatch the panel colour
// itself, in the four palettes and across the look-only switches; the
// disabled grid swatch keeps its outline; keyboard focus turns it accent.
void AppChromeTest::profileEditorSwatchesAlwaysOutlined()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> split(createProfileScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    const QList<QQuickItem*> swatches = namedItems(editor, QStringLiteral("swatch"));
    QCOMPARE(swatches.size(), 5);
    const char* colourProps[] = { "backgroundColor", "curveColor", "decoZoneColor", "indicatorColor", "gridColor" };
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    QTest::mouseMove(m_window, away);
    // Only the five sections with a swatch open: all five in view at once,
    // one grab per check.
    for (QQuickItem* it : descendants(editor)) {
        const QString key = it->property("settingsKey").toString();
        if (key == QLatin1String("profile_output_resolution") || key == QLatin1String("profile_template_colors"))
            it->setProperty("expanded", false);
    }
    QTest::qWait(250);
    QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(swatches.first())));
    settle();
    const QRectF viewport = panel->mapRectToScene(QRectF(0, 0, panel->width(), panel->height()));
    for (QQuickItem* s : swatches)
        QVERIFY2(viewport.contains(s->mapRectToScene(QRectF(0, 0, s->width(), s->height()))), "a swatch is out of view");

    const auto check = [&](const QString& tag) {
        QStringList fails;
        const QString frame = hex(m_theme->property("ctlBorder"));
        const QImage shot = m_window->grabWindow();
        for (int i = 0; i < swatches.size(); ++i) {
            QQuickItem* s = swatches.at(i);
            const QString which = tag + QStringLiteral("swatch %1 (%2): ").arg(i).arg(QLatin1String(colourProps[i]));
            QQuickItem* fill = namedItem(s, QStringLiteral("swatchFill"));
            QQuickItem* outline = namedItem(s, QStringLiteral("swatchOutline"));
            if (!fill || !outline) {
                fails << which + QStringLiteral("parts missing");
                continue;
            }
            if (fill->position() != QPointF(0, 0) || fill->size() != s->size()
                    || outline->position() != QPointF(0, 0) || outline->size() != s->size())
                fails << which + QStringLiteral("the fill / the outline does not cover the swatch");
            if (hex(fill->property("color")) != hex(generator->property(colourProps[i])))
                fails << which + QStringLiteral("fill %1").arg(hex(fill->property("color")));
            if (s->width() != 44 || s->height() != 28)
                fails << which + QStringLiteral("%1 x %2").arg(s->width()).arg(s->height());
            QObject* border = outline->property("border").value<QObject*>();
            if (border->property("width").toReal() != 1.0 || hex(border->property("color")) != frame || outline->opacity() != 1.0)
                fails << which + QStringLiteral("outline %1 %2").arg(border->property("width").toReal()).arg(hex(border->property("color")));
            if (outline->property("radius").toReal() != m_theme->property("radius").toReal())
                fails << which + QStringLiteral("radius");
            if (qAbs(s->mapToItem(editor, QPointF(0, 0)).x() - (14 + 112 + 10)) > 0.01)
                fails << which + QStringLiteral("at x %1").arg(s->mapToItem(editor, QPointF(0, 0)).x());
            for (const QPointF& at : { QPointF(22, 0.5), QPointF(0.5, 14), QPointF(43.5, 14), QPointF(22, 27.5) })
                if (hexAt(shot, s, at) != frame)
                    fails << which + QStringLiteral("painted edge %1,%2 = %3").arg(at.x()).arg(at.y()).arg(hexAt(shot, s, at));
        }
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));
    };
    const auto setAll = [&](const QColor& c) {
        for (const char* prop : colourProps)
            generator->setProperty(prop, c);
        settle();
    };
    generator->setProperty("gridEnabled", true);
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        setAll(Qt::white);
        check(tag + QStringLiteral("white: "));
        setAll(QColor(hex(m_theme->property("panel"))));
        check(tag + QStringLiteral("panel colour: "));
    }
    // Each swatch shows ITS colour (all five alike cannot tell).
    const QColor distinct[] = { QColor(0x10, 0x20, 0x30), QColor(0x40, 0x50, 0x60), QColor(0x70, 0x80, 0x90),
                                QColor(0xa0, 0xb0, 0xc0), QColor(0xd0, 0xe0, 0xf0) };
    for (int i = 0; i < 5; ++i)
        generator->setProperty(colourProps[i], distinct[i]);
    settle();
    check(QStringLiteral("five colours: "));
    for (int i = 0; i < 5; ++i)
        QCOMPARE(namedItem(swatches.at(i), QStringLiteral("swatchFill"))->opacity(), 1.0);
    // The grid swatch disabled with the grid: still outlined, its colour
    // (alone) dimmed.
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("light"));
    setAll(Qt::white);
    generator->setProperty("gridEnabled", false);
    settle();
    QVERIFY(!swatches.at(4)->parentItem()->isEnabled());
    check(QStringLiteral("grid off: "));
    for (int i = 0; i < 5; ++i)
        QCOMPARE(namedItem(swatches.at(i), QStringLiteral("swatchFill"))->opacity(), i == 4 ? 0.3 : 1.0);

    // Keyboard focus on a swatch's button: the accent outline.
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    generator->setProperty("gridEnabled", true);
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    for (QQuickItem* s : swatches) {
        QQuickItem* button = s->parentItem();
        QObject* border = namedItem(s, QStringLiteral("swatchOutline"))->property("border").value<QObject*>();
        QVERIFY(button->isEnabled());
        button->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY2(button->property("visualFocus").toBool(), "no keyboard focus on the swatch button");
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("accent")));
        button->setFocus(false);
        settle();
        QCOMPARE(hex(border->property("color")), hex(m_theme->property("ctlBorder")));
    }
    generator->setProperty("gridEnabled", false);
    settle();
}

// THE SPINBOX CONTRACT for the Profile Editor's eight plain `value:` boxes
// (the grid-spacing box of OverlayCanvas is held to it in
// overlayCanvasModeStripAndGround): see spinBoxContract().
void AppChromeTest::profileEditorSpinBoxesKeepTheirContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> split(createProfileScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    auto* sink = split->property("sink").value<QQuickItem*>();
    QVERIFY(panel && editor && sink);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    // Every box shown and enabled: the pulse period needs Pulsing, the three
    // grid boxes the grid.
    generator->setProperty("indicatorMode", 1);
    generator->setProperty("gridEnabled", true);
    settle();
    QStringList fails;
    int boxes = 0;
    for (const ProfileSpin& spin : kProfileSpins) {
        QQuickItem* box = namedItem(editor, QLatin1String(spin.name));
        if (!box) {
            fails << QLatin1String(spin.name) + QStringLiteral(" missing");
            continue;
        }
        fails << spinBoxContract(box, generator, spin.prop, spin.typedEnter, spin.typedFocus, spin.outside, sink, panel);
        ++boxes;
    }
    QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));
    QCOMPARE(boxes, 8);
    generator->setProperty("indicatorMode", 0);
    generator->setProperty("gridEnabled", false);
    settle();
}

// A restyle must not DISCONNECT a control (the eight SpinBoxes are held to
// their contract above): the three opacity sliders, the two grid check
// boxes and the mode combo write the generator; each colour swatch shows,
// hands to the dialog and gets back ONE and the same colour property
// (source pin: the dialog cannot be driven here).
void AppChromeTest::profileEditorControlsStillApply()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> split(createProfileScene());
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* editor = split->property("editor").value<QQuickItem*>();
    QVERIFY(panel && editor);
    QObject* generator = editor->property("generator").value<QObject*>();
    QVERIFY(generator);
    const QPoint away(m_window->width() - 4, m_window->height() - 4);
    const auto show = [&](QQuickItem* it) {
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(it)));
        settle();
    };
    generator->setProperty("gridEnabled", true);
    settle();

    // The opacity sliders, in section order: background, deco zone, grid.
    const struct {
        int nth;
        const char* prop;
        Qt::Key key;
    } sliders[] = { { 0, "backgroundOpacity", Qt::Key_Right }, { 1, "decoZoneOpacity", Qt::Key_Left },
                    { 2, "gridOpacity", Qt::Key_Left } };
    for (const auto& s : sliders) {
        QQuickItem* slider = firstOfClass(rowControl(editor, QStringLiteral("Opacity"), s.nth), "QQuickSlider");
        QVERIFY2(slider && slider->isEnabled(), s.prop);
        show(slider);
        const double before = generator->property(s.prop).toDouble();
        QCOMPARE(slider->property("value").toDouble(), before);
        slider->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QTest::keyClick(m_window, s.key);
        settle();
        const double after = generator->property(s.prop).toDouble();
        QVERIFY2(s.key == Qt::Key_Right ? after > before + 0.01 : after < before - 0.01,
                 qPrintable(QStringLiteral("%1: %2 -> %3").arg(QLatin1String(s.prop)).arg(before).arg(after)));
        // Only this one moved.
        for (const auto& other : sliders)
            if (other.nth > s.nth)
                QVERIFY2(generator->property(other.prop).toDouble() == (other.nth == 1 ? 0.35 : 0.5), other.prop);
    }

    // The mode combo: Down picks "Pulsing".
    QQuickItem* mode = firstOfClass(rowControl(editor, QStringLiteral("Mode")), "QQuickComboBox");
    QVERIFY2(mode, "no ComboBox on the Mode row");
    show(mode);
    QCOMPARE(generator->property("indicatorMode").toInt(), 0);
    mode->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_Down);
    settle();
    QCOMPARE(generator->property("indicatorMode").toInt(), 1);

    // The grid check boxes.
    const struct {
        const char* name;
        const char* prop;
    } checks[] = { { "gridShowLabelsCheck", "gridShowLabels" }, { "gridEnabledCheck", "gridEnabled" } };
    for (const auto& c : checks) {
        QQuickItem* box = namedItem(editor, QLatin1String(c.name));
        QVERIFY2(box && box->isEnabled(), c.name);
        show(box);
        QCOMPARE(generator->property(c.prop).toBool(), true);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier,
                          sceneCenter(box->property("indicator").value<QQuickItem*>()).toPoint());
        settle();
        QVERIFY2(!generator->property(c.prop).toBool(), c.name);
        QTest::mouseMove(m_window, away);
        settle();
    }

    // Each swatch: shows <x>Color, opens the dialog on <x>Color, and the
    // dialog's result is written to <x>Color.
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/ProfileEditor.qml"), &ok);
    QVERIFY(ok);
    static const QRegularExpression applies(QStringLiteral("case \"(\\w+)\":\\s*root\\.generator\\.(\\w+) = selectedColor"));
    QHash<QString, QString> written;
    for (QRegularExpressionMatchIterator it = applies.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        written.insert(m.captured(1), m.captured(2));
    }
    QCOMPARE(written.size(), 5);
    static const QRegularExpression swatch(QStringLiteral(
        "Swatch \\{\\s*fill: root\\.generator \\? root\\.generator\\.(\\w+) : (\"[^\"]+\")[^}]*\\}\\s*"
        "onClicked: \\{\\s*root\\.colorTarget = \"(\\w+)\"\\s*"
        "colorDialog\\.selectedColor = root\\.generator \\? root\\.generator\\.(\\w+) : (\"[^\"]+\")\\s*colorDialog\\.open\\(\\)"));
    QStringList wired;
    for (QRegularExpressionMatchIterator it = swatch.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        QVERIFY2(m.captured(1) == m.captured(4) && m.captured(2) == m.captured(5),
                 qPrintable(QStringLiteral("a swatch shows %1 and edits %2").arg(m.captured(1), m.captured(4))));
        QVERIFY2(written.value(m.captured(3)) == m.captured(1),
                 qPrintable(QStringLiteral("the %1 swatch's dialog result goes to %2").arg(m.captured(1), written.value(m.captured(3)))));
        wired << m.captured(1);
    }
    wired.sort();
    QCOMPARE(wired, QStringList({ QStringLiteral("backgroundColor"), QStringLiteral("curveColor"), QStringLiteral("decoZoneColor"),
                                  QStringLiteral("gridColor"), QStringLiteral("indicatorColor") }));

    generator->setProperty("indicatorMode", 0);
    generator->setProperty("gridEnabled", false);
    generator->setProperty("gridShowLabels", true);
    generator->setProperty("backgroundOpacity", 0.0);
    generator->setProperty("decoZoneOpacity", 0.35);
    generator->setProperty("gridOpacity", 0.5);
    panel->window()->contentItem()->forceActiveFocus();
    settle();
}

void AppChromeTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(AppChromeTest)
#include "app_chrome_test.moc"
