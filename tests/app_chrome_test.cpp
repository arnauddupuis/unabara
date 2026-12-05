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
//   6. no Qt/QML warning during the whole run.
//
// Set-up: the ui_style_test one (gallery window, our style, the Theme from
// ui_gallery.qrc), so a component loaded from a src/ui/qml SOURCE PATH shares
// the same Theme singleton. The core library (unabara_testlib) and
// timeline.cpp are linked in for Timeline / ClipListModel / DiveData; Config
// is linked too but NEVER constructed (TimelineView's `config` is a stub),
// and the settings store is isolated anyway.

#include <cmath>

#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFontInfo>
#include <QMetaMethod>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlProperty>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>

#include "settings_isolation.h"
#include "ui_gallery/gallery_support.h"

#include "include/core/clip_list_model.h"
#include "include/core/dive_data.h"
#include "include/core/video_clip.h"
#include "include/ui/timeline.h"

// timeline.cpp pokes these globals (null-guarded) to push the current time
// into the Quick image providers; stubbed as in timeline_facade_test.cpp.
#include "include/generators/overlay_image_provider.h"
#include "include/generators/profile_image_provider.h"
OverlayImageProvider* g_imageProvider = nullptr;
ProfileImageProvider* g_profileImageProvider = nullptr;
void OverlayImageProvider::setCurrentTime(double) {}
void ProfileImageProvider::setCurrentTime(double) {}

namespace {

// ── the files that have moved onto Theme tokens ─────────────────────────
// Later chunks append the files they migrate. A file joins this list in the
// change that migrates it, never before.
const QStringList kChromeMigrated = {
    QStringLiteral("main.qml"),
    QStringLiteral("TimelineView.qml"),
    QStringLiteral("ToastNotification.qml"),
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
    { "main.qml", "\"#66000000\"", 1, "chunk 7: drop-target veil (40 % black; Theme.scrim is 50 %)" },
    { "main.qml", "\"#ff8c00\"", 1, "chunk 7: drop-target frame" },
    { "main.qml", "\"white\"", 1, "chunk 7: drop-target text, on the veil" },
    { "main.qml", "\"#ff8800\"", 3, "chunk 7: export dialog warnings" },
    { "main.qml", "Qt.rgba(1, 1, 1, 0.25)", 1, "chunk 7: export progress pulse" },
    { "main.qml", "\"#3498db\"", 1, "chunk 7: \"Show me\" flash frame" },
};

// Theme members app QML must not read: the token tables behind the public
// tokens, and the look itself (per-look differences are tokens in Theme.qml
// — a look test in app QML is a look branch).
const QStringList kThemeInternals = {
    QStringLiteral("p"),       QStringLiteral("t"),         QStringLiteral("palettes"),
    QStringLiteral("paletteOf"), QStringLiteral("typeRoles"), QStringLiteral("look"),
    QStringLiteral("lookId"),
};

QStringList g_warnings;
QtMessageHandler g_previousHandler = nullptr;

void recordingHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        g_warnings << msg;
    if (g_previousHandler)
        g_previousHandler(type, ctx, msg);
}

void settle()
{
    for (int i = 0; i < 2; ++i) {
        QCoreApplication::processEvents();
        QTest::qWait(30);
    }
}

QString hex(const QVariant& v)
{
    const QColor c = v.value<QColor>();
    return c.alpha() == 255 ? c.name(QColor::HexRgb) : c.name(QColor::HexArgb);
}

// One source line: its code with comments removed (strings kept, so a
// "file://" literal does not truncate the line), and the string literals on
// it (quote character included: "..", '..' or `..`).
struct SourceLine {
    QString code;
    QStringList strings;
};

// A small lexer, not a line split: comments inside strings and strings
// inside comments are both handled, and a template literal may span lines.
QList<SourceLine> readSource(const QString& path, bool* ok)
{
    QFile f(path);
    *ok = f.open(QIODevice::ReadOnly | QIODevice::Text);
    QList<SourceLine> lines;
    if (!*ok)
        return lines;
    const QString src = QString::fromUtf8(f.readAll());
    lines.append(SourceLine());
    enum { Code, LineComment, BlockComment, String } state = Code;
    QChar quote;
    QString literal;
    for (qsizetype i = 0; i < src.size(); ++i) {
        const QChar c = src.at(i);
        const QChar next = i + 1 < src.size() ? src.at(i + 1) : QChar();
        if (c == QLatin1Char('\n')) {
            if (state == LineComment)
                state = Code;
            if (state == String)
                literal += c;
            lines.append(SourceLine());
            continue;
        }
        SourceLine& line = lines.last();
        switch (state) {
        case Code:
            if (c == QLatin1Char('/') && next == QLatin1Char('/')) {
                state = LineComment;
            } else if (c == QLatin1Char('/') && next == QLatin1Char('*')) {
                state = BlockComment;
                ++i;
            } else {
                line.code += c;
                if (c == QLatin1Char('"') || c == QLatin1Char('\'') || c == QLatin1Char('`')) {
                    state = String;
                    quote = c;
                    literal = c;
                }
            }
            break;
        case LineComment:
            break;
        case BlockComment:
            if (c == QLatin1Char('*') && next == QLatin1Char('/')) {
                state = Code;
                ++i;
            }
            break;
        case String:
            line.code += c;
            literal += c;
            if (c == QLatin1Char('\\') && i + 1 < src.size() && next != QLatin1Char('\n')) {
                line.code += next;
                literal += next;
                ++i;
            } else if (c == quote) {
                // A multi-line template literal is recorded on its last line.
                line.strings << literal;
                state = Code;
            }
            break;
        }
    }
    return lines;
}

QString inner(const QString& literal)
{
    return literal.mid(1, literal.size() - 2);
}

// The body of `function <name>(` in comment-free QML code (strings kept),
// braces matched; empty when there is no such function.
QString functionBody(const QString& code, const QString& name)
{
    const qsizetype at = code.indexOf(QStringLiteral("function ") + name + QLatin1Char('('));
    if (at < 0)
        return {};
    const qsizetype open = code.indexOf(QLatin1Char('{'), at);
    if (open < 0)
        return {};
    int depth = 0;
    for (qsizetype i = open; i < code.size(); ++i) {
        if (code.at(i) == QLatin1Char('{'))
            ++depth;
        else if (code.at(i) == QLatin1Char('}') && --depth == 0)
            return code.mid(open, i - open + 1);
    }
    return {};
}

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

QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> all;
    if (!root)
        return all;
    for (QQuickItem* c : root->childItems()) {
        all << c;
        all << descendants(c);
    }
    return all;
}

QPointF sceneCenter(QQuickItem* it)
{
    return it->mapToScene(QPointF(it->width() / 2, it->height() / 2));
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
        if (line.code.contains(canvasFont) && !line.code.contains(canvasFontOk))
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

// What TimelineView reads from the app's `mainWindow` context property.
class MainWindowStub : public QObject
{
    Q_OBJECT
    Q_PROPERTY(DiveData* currentDive READ currentDive NOTIFY currentDiveChanged)
    Q_PROPERTY(bool hasActiveDive READ hasActiveDive NOTIFY currentDiveChanged)
public:
    DiveData* currentDive() const { return m_dive; }
    bool hasActiveDive() const { return m_dive != nullptr; }
    void setDive(DiveData* dive)
    {
        m_dive = dive;
        emit currentDiveChanged();
    }
signals:
    void currentDiveChanged();

private:
    DiveData* m_dive = nullptr;
};

// What TimelineView reads from the app's `config` context property (the
// deco-zone colour it shares with the profile graphic) — never the real
// Config. Real NOTIFY signals, so the view's Connections bind to them.
class ConfigStub : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor profileDecoZoneColor MEMBER m_decoColor NOTIFY profileDecoZoneColorChanged)
    Q_PROPERTY(double profileDecoZoneOpacity MEMBER m_decoOpacity NOTIFY profileDecoZoneOpacityChanged)
signals:
    void profileDecoZoneColorChanged();
    void profileDecoZoneOpacityChanged();

private:
    QColor m_decoColor = QColor(0xff, 0x55, 0x55);
    double m_decoOpacity = 0.35;
};

class AppChromeTest : public QObject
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
    void toastButtonsNeverTakeFocus();
    void toastFollowsTheTheme();
    void videoSyncPlayerCursorReadsTheSources();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();

private:
    void setLookAndScheme(const QString& look, const QString& scheme);
    // A component from inline QML, created under the gallery window (the
    // URL places it beside the qrc modules). The caller deletes it.
    QObject* create(const QByteArray& qml);
    // An app QML file from src/ui/qml, by source path, on top of the gallery
    // page at (0, 0) with the given size. The caller deletes it.
    QQuickItem* loadAppFile(const QString& name, qreal w, qreal h);
    // A clip with a dummy file, probed by the deterministic prober.
    VideoClip* addClip(const QString& name);
    // One wheel notch at `scenePos`, stamped on QTest's mouse clock.
    void sendWheelAt(const QPointF& scenePos, const QPoint& angle);
    QObject* timelineOf(QQuickItem* view) const { return view->property("timeline").value<QObject*>(); }

    QTemporaryDir m_dir;
    QQmlApplicationEngine* m_engine = nullptr;
    QQuickWindow* m_window = nullptr;
    QObject* m_theme = nullptr;
    MainWindowStub m_mainWindow;
    ConfigStub m_config;
    ClipListModel* m_clips = nullptr;
    DiveData* m_dive = nullptr;
};

void AppChromeTest::initTestCase()
{
    // Config is linked in (unabara_testlib) though never constructed here:
    // the real settings store must stay out of reach regardless.
    QVERIFY(m_dir.isValid());
    isolateUserSettings(m_dir.path());
    g_previousHandler = qInstallMessageHandler(recordingHandler);

    const QStringList badFonts = UiGallery::registerBundledFonts();
    QVERIFY2(badFonts.isEmpty(), qPrintable(badFonts.join(QStringLiteral(", "))));

    // A synthetic 60-minute dive to 30 m: temperature, NDL, CNS and one
    // tank throughout, a deco obligation (ndl 0, ceiling, TTS) in the
    // middle third.
    m_dive = new DiveData(this);
    for (int t = 0; t <= 3600; t += 10) {
        const double depth = t < 600    ? 30.0 * t / 600
                             : t < 3000 ? 30.0 - 5.0 * std::sin(t / 200.0)
                                        : 30.0 * (3600 - t) / 600;
        const bool deco = t > 1500 && t < 2500;
        DiveDataPoint p(t, qMax(0.0, depth), 14.0, deco ? 0.0 : 20.0, deco ? 6.0 : 0.0, 21.0, deco ? 8.0 : 0.0);
        p.cns = 7.0 + t / 600.0;
        p.addPressure(200.0 - t / 30.0);
        m_dive->addDataPoint(p);
    }
    m_clips = new ClipListModel(this);
    m_clips->setProberForTesting([](const QString&) {
        VideoProbe::Result r;
        r.ok = true;
        r.durationSeconds = 600;
        r.fpsNum = 30;
        r.fpsDen = 1;
        r.width = 1920;
        r.height = 1080;
        return r;
    });
    m_clips->setDive(m_dive);
    m_mainWindow.setDive(m_dive);

    qmlRegisterType<Timeline>("Unabara.UI", 1, 0, "Timeline");
    m_engine = new QQmlApplicationEngine(this);
    UiGallery::prepareEngine(*m_engine, UiGallery::kStyleName);
    m_engine->rootContext()->setContextProperty(QStringLiteral("mainWindow"), &m_mainWindow);
    m_engine->rootContext()->setContextProperty(QStringLiteral("clipList"), m_clips);
    m_engine->rootContext()->setContextProperty(QStringLiteral("config"), &m_config);
    m_engine->load(UiGallery::galleryUrl());
    QVERIFY2(!m_engine->rootObjects().isEmpty(), "the gallery page did not load");
    m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().constFirst());
    QVERIFY(m_window);
    m_theme = m_engine->singletonInstance<QObject*>("UnabaraTheme", "Theme");
    QVERIFY2(m_theme, "Theme singleton not reachable");
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    settle();
    // The gallery's deliberate unknown-icon probe warns exactly once at load
    // (ui_style_test checks that warning); it is not this suite's business.
    const QString needle = QStringLiteral("unknown icon name \"no-such-icon-name\"");
    const qsizetype before = g_warnings.size();
    g_warnings.removeIf([&](const QString& w) { return w.contains(needle); });
    QCOMPARE(before - g_warnings.size(), qsizetype(1));
}

void AppChromeTest::cleanupTestCase()
{
    delete m_engine;
    m_engine = nullptr;
    qInstallMessageHandler(g_previousHandler);
}

void AppChromeTest::setLookAndScheme(const QString& look, const QString& scheme)
{
    m_theme->setProperty("look", look);
    m_theme->setProperty("scheme", scheme);
    settle();
}

QObject* AppChromeTest::create(const QByteArray& qml)
{
    QQmlComponent component(m_engine);
    component.setData(qml, QUrl(QStringLiteral("qrc:/app_chrome_test_inline.qml")));
    QObject* object = component.create();
    if (!object) {
        qWarning().noquote() << "inline component failed:" << component.errorString();
        return nullptr;
    }
    if (auto* item = qobject_cast<QQuickItem*>(object))
        item->setParentItem(m_window->contentItem());
    settle();
    return object;
}

QQuickItem* AppChromeTest::loadAppFile(const QString& name, qreal w, qreal h)
{
    QQmlComponent component(m_engine, QUrl::fromLocalFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(name)));
    QObject* object = component.create();
    auto* item = qobject_cast<QQuickItem*>(object);
    if (!item) {
        qWarning().noquote() << name << "did not load:" << component.errorString();
        delete object;
        return nullptr;
    }
    item->setParentItem(m_window->contentItem());
    item->setZ(1000);
    item->setPosition(QPointF(0, 0));
    item->setSize(QSizeF(w, h));
    settle();
    return item;
}

VideoClip* AppChromeTest::addClip(const QString& name)
{
    const QString path = m_dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write("not a real video");
    f.close();
    QSignalSpy probed(m_clips, &ClipListModel::clipProbed);
    VideoClip* clip = m_clips->addClip(path);
    if (clip && clip->probeState() == VideoClip::Probing && !probed.wait(5000)) {
        qWarning().noquote() << "the probe of" << name << "never landed";
        return nullptr;
    }
    return clip;
}

void AppChromeTest::sendWheelAt(const QPointF& pos, const QPoint& angle)
{
    QWheelEvent ev(pos, m_window->mapToGlobal(pos), QPoint(), angle, Qt::NoButton, Qt::NoModifier,
                   Qt::NoScrollPhase, false);
    // An advancing timestamp on the clock QTest stamps its mouse events
    // with (see ui_style_test's sendWheelAt).
    QTest::lastMouseTimestamp += 50;
    ev.setTimestamp(quint64(QTest::lastMouseTimestamp));
    QCoreApplication::sendEvent(m_window, &ev);
    settle();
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
// cursor move. Checked in the real app: rnd/UI_Research/chunk5/bugfix/.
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
}

// The same hole on the Dive Computer Overlay tab: OverlayCanvas skips every
// refresh while its tab is hidden (onCurrentTimeChanged tests tabActive), so
// it must refresh when the tab shows again — in Edit mode (the cell model)
// and in Render mode alike. Before, onTabActiveChanged only re-rendered when
// renderDirty was set, and the skipped refresh never set it: after a cursor
// move on another tab both modes kept showing the old time until the next
// move. A source pin (the file is not loaded here yet); checked in the real
// app: rnd/UI_Research/chunk5/bugfix/.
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
    static const QRegularExpression minW(QStringLiteral("\\n    minimumWidth:\\s*\\d+"));
    static const QRegularExpression minH(QStringLiteral("\\n    minimumHeight:\\s*\\d+"));
    QVERIFY2(root.contains(minW), "the window declares no minimumWidth");
    QVERIFY2(root.contains(minH), "the window declares no minimumHeight");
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

void AppChromeTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(AppChromeTest)
#include "app_chrome_test.moc"
