// app_chrome_harness.h — what app_chrome_test and video_chrome_test share:
// the set-up (gallery window, our style, the Theme from ui_gallery.qrc, the
// real ClipListModel with a deterministic prober, a synthetic dive, stubs
// for the `mainWindow` and `config` context properties), the loaders of app
// QML by SOURCE PATH, the recording message handler behind each suite's
// noQtWarningsDuringRun, and the small helpers (source reader, item
// finders, pixel readers).
//
// Header-only and included by exactly the test executables that list it in
// their sources (AUTOMOC must see the two Q_OBJECT stubs): each of them
// then has TWO translation units that include it (the test .cpp and
// mocs_compilation.cpp), so everything here has external linkage and is
// `inline` — never `static`, never an anonymous namespace.

#ifndef UNABARA_TESTS_APP_CHROME_HARNESS_H
#define UNABARA_TESTS_APP_CHROME_HARNESS_H

#include <cmath>
#include <functional>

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

#include "include/core/clip_list_model.h"
#include "include/core/dive_data.h"
#include "include/core/video_clip.h"

namespace AppChrome {

inline QStringList g_warnings;
inline QtMessageHandler g_previousHandler = nullptr;

inline void recordingHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        g_warnings << msg;
    if (g_previousHandler)
        g_previousHandler(type, ctx, msg);
}

inline void settle()
{
    for (int i = 0; i < 2; ++i) {
        QCoreApplication::processEvents();
        QTest::qWait(30);
    }
}

inline QString hex(const QVariant& v)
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
inline QList<SourceLine> readSource(const QString& path, bool* ok)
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

inline QString inner(const QString& literal)
{
    return literal.mid(1, literal.size() - 2);
}

// The body of `function <name>(` in comment-free QML code (strings kept),
// braces matched; empty when there is no such function.
inline QString functionBody(const QString& code, const QString& name)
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

inline QList<QQuickItem*> descendants(QQuickItem* root)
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

inline QPointF sceneCenter(QQuickItem* it)
{
    return it->mapToScene(QPointF(it->width() / 2, it->height() / 2));
}

// The item called `name` among `root` and its descendants (delegates of a
// Repeater are items of the tree, not QObject children).
inline QQuickItem* namedItem(QQuickItem* root, const QString& name)
{
    if (!root)
        return nullptr;
    if (root->objectName() == name)
        return root;
    for (QQuickItem* it : descendants(root))
        if (it->objectName() == name)
            return it;
    return nullptr;
}

// The pixel of a window grab under `local` (a point of `it`).
inline QString hexAt(const QImage& shot, QQuickItem* it, const QPointF& local)
{
    const QPointF p = it->mapToScene(local);
    return shot.pixelColor(int(std::floor(p.x())), int(std::floor(p.y()))).name(QColor::HexRgb);
}

// Pixels of a grab inside `it`'s scene rect within `tolerance` (sum of the
// channel differences) of `ink`.
inline int inkPixels(const QImage& shot, QQuickItem* it, const QColor& ink, int tolerance = 60)
{
    const QRectF r = it->mapRectToScene(QRectF(0, 0, it->width(), it->height()));
    int n = 0;
    for (int y = qMax(0, int(std::floor(r.top()))); y < qMin(shot.height(), int(std::ceil(r.bottom()))); ++y)
        for (int x = qMax(0, int(std::floor(r.left()))); x < qMin(shot.width(), int(std::ceil(r.right()))); ++x) {
            const QColor c = shot.pixelColor(x, y);
            if (std::abs(c.red() - ink.red()) + std::abs(c.green() - ink.green())
                    + std::abs(c.blue() - ink.blue()) <= tolerance)
                ++n;
        }
    return n;
}

// A file's code with comments removed, one string.
inline QString codeOfFile(const QString& path, bool* ok)
{
    QString code;
    for (const SourceLine& line : readSource(path, ok))
        code += line.code + QLatin1Char('\n');
    return code;
}

// The six combinations, ordered so that the look-only switches
// unabara -> deepblue, deepblue -> neutral, neutral -> deepblue and
// deepblue -> unabara all happen (each one with the scheme unchanged).
struct LookStep {
    const char* look;
    const char* scheme;
};
inline const LookStep kLookSteps[] = {
    { "unabara", "dark" },  { "deepblue", "dark" },  { "neutral", "dark" }, { "neutral", "light" },
    { "deepblue", "light" }, { "unabara", "light" }, { "unabara", "dark" },
};

// WCAG contrast of two opaque colours.
inline double relativeLuminance(const QColor& c)
{
    const auto channel = [](int v) {
        const double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.red()) + 0.7152 * channel(c.green()) + 0.0722 * channel(c.blue());
}
inline double contrastRatio(const QColor& a, const QColor& b)
{
    const double la = relativeLuminance(a);
    const double lb = relativeLuminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

// Every item called `name` among `root`'s descendants, in tree order.
inline QList<QQuickItem*> namedItems(QQuickItem* root, const QString& name)
{
    QList<QQuickItem*> found;
    for (QQuickItem* it : descendants(root))
        if (it->objectName() == name)
            found << it;
    return found;
}

// The control of the row labelled `text` (the `nth` label with that text,
// in tree order): the visible sibling in the control column, 10 px after
// the 112 px RowLabel, on the label's row.
inline QQuickItem* rowControl(QQuickItem* root, const QString& text, int nth = 0)
{
    for (QQuickItem* label : namedItems(root, QStringLiteral("rowLabel"))) {
        if (label->property("text").toString() != text)
            continue;
        if (nth-- > 0)
            continue;
        for (QQuickItem* sibling : label->parentItem()->childItems())
            if (sibling != label && sibling->isVisible() && qAbs(sibling->x() - 122) < 0.01
                    && sibling->y() < label->y() + label->height() && sibling->y() + sibling->height() > label->y())
                return sibling;
        return nullptr;
    }
    return nullptr;
}

// `it` itself, or its first descendant, of the given C++ class.
inline QQuickItem* firstOfClass(QQuickItem* it, const char* className)
{
    if (!it || it->inherits(className))
        return it;
    for (QQuickItem* d : descendants(it))
        if (d->inherits(className))
            return d;
    return nullptr;
}

// The `{ ... }` block of the QML object whose `id` is `id` in `code` (a
// codeOfFile() text: no comments), or an empty string.
inline QString objectBlock(const QString& code, const QString& id)
{
    const QRegularExpressionMatch m =
        QRegularExpression(QStringLiteral("\\bid:\\s*%1\\b").arg(QRegularExpression::escape(id))).match(code);
    if (!m.hasMatch())
        return QString();
    int depth = 0;
    qsizetype open = -1;
    for (qsizetype i = m.capturedStart() - 1; i >= 0; --i) {
        if (code.at(i) == QLatin1Char('}'))
            ++depth;
        else if (code.at(i) == QLatin1Char('{') && depth-- == 0) {
            open = i;
            break;
        }
    }
    if (open < 0)
        return QString();
    depth = 0;
    for (qsizetype i = open; i < code.size(); ++i) {
        if (code.at(i) == QLatin1Char('{'))
            ++depth;
        else if (code.at(i) == QLatin1Char('}') && --depth == 0)
            return code.mid(open, i - open + 1);
    }
    return QString();
}

// The resync channel of a control a user gesture writes (sites.md 7c): ONE
// Binding element on `id`.`property` with `value` (a `restoreMode:` line
// after the value is allowed), and no plain `property:` binding on the
// control itself. Under the tests' style a plain binding survives a click /
// key step too, so the runtime checks cannot tell them apart; a style that
// writes from JS (KDE's) could.
inline QString bindingChannelProblem(const QString& code, const QString& id, const QString& property, const QString& value)
{
    const QRegularExpression binding(QStringLiteral("Binding\\s*\\{[\\s;]*target:\\s*%1[\\s;]+property:\\s*\"%2\"[\\s;]+value:\\s*%3"
                                                    "([\\s;]+restoreMode:\\s*Binding\\.\\w+)?[\\s;]*\\}")
                                         .arg(id, property, QRegularExpression::escape(value)));
    const QString block = objectBlock(code, id);
    if (block.isEmpty())
        return id + QStringLiteral(": no object with that id");
    if (code.count(binding) != 1)
        return id + QStringLiteral(": no Binding { target: %1; property: \"%2\"; value: %3 }").arg(id, property, value);
    if (block.contains(QRegularExpression(QStringLiteral("(^|[\\s;{])%1\\s*:").arg(property))))
        return id + QStringLiteral(": `%1` bound directly on the control (keep the Binding element)").arg(property);
    return QString();
}

} // namespace AppChrome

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
    // Config::unitSystem (Units::UnitSystem: 0 metric, 1 imperial), read by TimelineView.
    Q_PROPERTY(int unitSystem MEMBER m_unitSystem NOTIFY unitSystemChanged)
signals:
    void profileDecoZoneColorChanged();
    void profileDecoZoneOpacityChanged();
    void unitSystemChanged();

private:
    int m_unitSystem = 0;
    QColor m_decoColor = QColor(0xff, 0x55, 0x55);
    double m_decoOpacity = 0.35;
};

// The fixture both suites derive from. No Q_OBJECT: it has no slots of its
// own — each suite declares its slots, its own initTestCase() (which calls
// initHarness()) and, last, its own noQtWarningsDuringRun().
class AppChromeHarness : public QObject
{
protected:
    // Everything initTestCase() needs: isolated settings, the recording
    // handler, fonts, the dive, the clip model, the engine and the gallery
    // window. `registerTypes` runs BEFORE the engine exists (an import that
    // failed once stays failed for the engine); `configureEngine` runs on
    // the engine before the gallery page loads (image providers, more
    // context properties). Uses QVERIFY: check QTest::currentTestFailed()
    // after the call if more set-up follows.
    void initHarness(const std::function<void()>& registerTypes = {},
                     const std::function<void(QQmlApplicationEngine&)>& configureEngine = {});
    void cleanupHarness();

    void setLookAndScheme(const QString& look, const QString& scheme);
    // A component from inline QML, created under the gallery window (the
    // URL places it beside the qrc modules). The caller deletes it.
    QObject* create(const QByteArray& qml);
    // An app QML file from src/ui/qml, by source path, on top of the gallery
    // page at (0, 0) with the given size. The caller deletes it.
    QQuickItem* loadAppFile(const QString& name, qreal w, qreal h);
    // A scene from inline QML whose document sits (by URL) in src/ui/qml,
    // so the app's own types are its siblings; shown on top of the gallery
    // page at (0, 0). Warnings stay in g_warnings. The caller deletes it.
    QQuickItem* createScene(const QByteArray& qml, const QString& name, QQmlContext* context = nullptr);
    // A clip with a dummy file, probed by the deterministic prober.
    VideoClip* addClip(const QString& name);
    // One wheel notch at `scenePos`, stamped on QTest's mouse clock.
    void sendWheelAt(const QPointF& scenePos, const QPoint& angle);

    QTemporaryDir m_dir;
    QQmlApplicationEngine* m_engine = nullptr;
    QQuickWindow* m_window = nullptr;
    QObject* m_theme = nullptr;
    MainWindowStub m_mainWindow;
    ConfigStub m_config;
    ClipListModel* m_clips = nullptr;
    DiveData* m_dive = nullptr;
};

inline void AppChromeHarness::initHarness(const std::function<void()>& registerTypes,
                                          const std::function<void(QQmlApplicationEngine&)>& configureEngine)
{
    // Config is linked in (unabara_testlib) though never constructed here:
    // the real settings store must stay out of reach regardless.
    QVERIFY(m_dir.isValid());
    isolateUserSettings(m_dir.path());
    AppChrome::g_previousHandler = qInstallMessageHandler(AppChrome::recordingHandler);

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

    if (registerTypes)
        registerTypes();
    m_engine = new QQmlApplicationEngine(this);
    UiGallery::prepareEngine(*m_engine, UiGallery::kStyleName);
    m_engine->rootContext()->setContextProperty(QStringLiteral("mainWindow"), &m_mainWindow);
    m_engine->rootContext()->setContextProperty(QStringLiteral("clipList"), m_clips);
    m_engine->rootContext()->setContextProperty(QStringLiteral("config"), &m_config);
    if (configureEngine)
        configureEngine(*m_engine);
    m_engine->load(UiGallery::galleryUrl());
    QVERIFY2(!m_engine->rootObjects().isEmpty(), "the gallery page did not load");
    m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().constFirst());
    QVERIFY(m_window);
    m_theme = m_engine->singletonInstance<QObject*>("UnabaraTheme", "Theme");
    QVERIFY2(m_theme, "Theme singleton not reachable");
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    AppChrome::settle();
    // The gallery's deliberate unknown-icon probe warns exactly once at load
    // (ui_style_test checks that warning); it is not this suite's business.
    const QString needle = QStringLiteral("unknown icon name \"no-such-icon-name\"");
    const qsizetype before = AppChrome::g_warnings.size();
    AppChrome::g_warnings.removeIf([&](const QString& w) { return w.contains(needle); });
    QCOMPARE(before - AppChrome::g_warnings.size(), qsizetype(1));
}

inline void AppChromeHarness::cleanupHarness()
{
    delete m_engine;
    m_engine = nullptr;
    qInstallMessageHandler(AppChrome::g_previousHandler);
}

inline void AppChromeHarness::setLookAndScheme(const QString& look, const QString& scheme)
{
    m_theme->setProperty("look", look);
    m_theme->setProperty("scheme", scheme);
    AppChrome::settle();
}

inline QObject* AppChromeHarness::create(const QByteArray& qml)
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
    AppChrome::settle();
    return object;
}

inline QQuickItem* AppChromeHarness::loadAppFile(const QString& name, qreal w, qreal h)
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
    AppChrome::settle();
    return item;
}

inline QQuickItem* AppChromeHarness::createScene(const QByteArray& qml, const QString& name, QQmlContext* context)
{
    QQmlComponent component(m_engine);
    component.setData(qml, QUrl::fromLocalFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(name)));
    QObject* object = component.beginCreate(context ? context : m_engine->rootContext());
    auto* item = qobject_cast<QQuickItem*>(object);
    if (!item) {
        qWarning().noquote() << name << "did not load:" << component.errorString();
        delete object;
        return nullptr;
    }
    item->setParentItem(m_window->contentItem());
    item->setZ(1000);
    component.completeCreate();
    AppChrome::settle();
    return item;
}

inline VideoClip* AppChromeHarness::addClip(const QString& name)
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

inline void AppChromeHarness::sendWheelAt(const QPointF& pos, const QPoint& angle)
{
    QWheelEvent ev(pos, m_window->mapToGlobal(pos), QPoint(), angle, Qt::NoButton, Qt::NoModifier,
                   Qt::NoScrollPhase, false);
    // An advancing timestamp on the clock QTest stamps its mouse events
    // with (see ui_style_test's sendWheelAt).
    QTest::lastMouseTimestamp += 50;
    ev.setTimestamp(quint64(QTest::lastMouseTimestamp));
    QCoreApplication::sendEvent(m_window, &ev);
    AppChrome::settle();
}

#endif // UNABARA_TESTS_APP_CHROME_HARNESS_H
