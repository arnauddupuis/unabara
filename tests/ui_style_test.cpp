// ui_style_test — Unabara's own Qt Quick Controls style (UnabaraStyle) and
// theme (UnabaraTheme), driven through the control gallery
// (tests/ui_gallery/Gallery.qml, loaded exactly as ui_gallery loads it).
//
// What it proves:
//   1. our style is the one in use, and a wrong style name fails loudly
//      (child process: the style is process-wide, set once);
//   2. a RATCHET over every control type the app uses: each type outside
//      kNotYetStyled carries the `unabaraStyled` marker (i.e. comes from
//      one of OUR control files), and each type inside it does not — so
//      the list must shrink as control files land, and be empty when the
//      style is complete;
//   3. all 6 look x scheme combinations switch LIVE: window / text /
//      accent colours against literal values kept here (independent of
//      Theme.qml), the 8 palette.* roles the app reads, fallback controls
//      through the palette, font roles resolving to the bundled families,
//      open popups re-colouring, unknown ids falling back;
//   4. the icon set: every name in Icons.qml draws, tinted;
//   5. no Qt/QML warning during the whole run;
//   6. file lists: every .qml of the two modules is in its qmldir, in
//      resources.qrc and in ui_gallery.qrc (a missing qmldir line is a
//      SILENT fallback to Basic);
//   7. the everyday controls (chunk 2): disabled looks at start-up and after
//      every switch, a readable highlighted row in an open combo list,
//      hover / press / keyboard-focus states driven by real input events,
//      the SpinBox contract (no per-keystroke commit, Enter / Tab / a button
//      click commit once through valueFromText, plain `value:` bindings
//      survive, style defaults that site values override), the mouse wheel
//      (never changes a ComboBox / SpinBox / Slider, never takes focus,
//      scrolls the view under the control; a site's wheelEnabled: true wins,
//      and no app file under src/ui/qml turns the wheel back on),
//      buttons drawing OUR icons (never the desktop icon theme), and one
//      height + one text baseline across Button / TextField / ComboBox /
//      SpinBox.
//
// It never touches Config/QSettings: the Theme works standalone.
//
// Keyboard- and mouse-driven checks go through requireActiveWindow(): a
// window that cannot become active FAILS them — never "passes as unproven".

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QImage>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QSignalSpy>
#include <QStyleHints>
#include <QWheelEvent>
#include <QXmlStreamReader>
#include <QtTest>

#include "ui_gallery/gallery_support.h"

namespace {

// ── control types the app uses (one ratchet_<Type> instance each in
// Gallery.qml). Sub-types count: MenuItem, MenuSeparator and
// DialogButtonBox each need their own control file too.
const QStringList kAllTypes = {
    QStringLiteral("ApplicationWindow"), QStringLiteral("Label"),
    QStringLiteral("Button"),            QStringLiteral("ToolButton"),
    QStringLiteral("CheckBox"),          QStringLiteral("RadioButton"),
    QStringLiteral("TextField"),         QStringLiteral("SpinBox"),
    QStringLiteral("ComboBox"),          QStringLiteral("ItemDelegate"),
    QStringLiteral("Popup"),             QStringLiteral("Slider"),
    QStringLiteral("TabBar"),            QStringLiteral("TabButton"),
    QStringLiteral("GroupBox"),          QStringLiteral("Frame"),
    QStringLiteral("ScrollView"),        QStringLiteral("ScrollBar"),
    QStringLiteral("SplitView"),         QStringLiteral("ToolBar"),
    QStringLiteral("ToolSeparator"),     QStringLiteral("ProgressBar"),
    QStringLiteral("BusyIndicator"),     QStringLiteral("ToolTip"),
    QStringLiteral("Menu"),              QStringLiteral("MenuItem"),
    QStringLiteral("MenuSeparator"),     QStringLiteral("Dialog"),
    QStringLiteral("DialogButtonBox"),
};

// Types still drawn by the Basic fallback. REMOVE a type from this list in
// the same change that adds its control file to src/ui/style/UnabaraStyle —
// the ratchet fails either way round. Must be empty when the style is done.
const QStringList kNotYetStyled = {
    QStringLiteral("TabBar"),
    QStringLiteral("TabButton"),     QStringLiteral("GroupBox"),
    QStringLiteral("Frame"),         QStringLiteral("ScrollView"),
    QStringLiteral("ScrollBar"),     QStringLiteral("SplitView"),
    QStringLiteral("ToolBar"),       QStringLiteral("ToolSeparator"),
    QStringLiteral("ProgressBar"),   QStringLiteral("BusyIndicator"),
    QStringLiteral("ToolTip"),       QStringLiteral("Menu"),
    QStringLiteral("MenuItem"),      QStringLiteral("MenuSeparator"),
    QStringLiteral("Dialog"),        QStringLiteral("DialogButtonBox"),
};

// The roles the app's QML reads as palette.<role> on plain items.
const QStringList kAppPaletteRoles = {
    QStringLiteral("placeholderText"), QStringLiteral("mid"),
    QStringLiteral("windowText"),      QStringLiteral("window"),
    QStringLiteral("text"),            QStringLiteral("midlight"),
    QStringLiteral("base"),            QStringLiteral("dark"),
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
    for (int i = 0; i < 3; ++i) {
        QCoreApplication::processEvents();
        QTest::qWait(30);
    }
}

// Counts the wheel events an item is offered (whether or not it takes them):
// the proof that a notch "that changed nothing" did land on the control.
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

QString hex(const QVariant& v)
{
    return v.value<QColor>().name(QColor::HexRgb);
}

// Literal expectations, from the approved mockups. Deliberately NOT read
// from Theme.qml: a token typo there must fail here.
struct Expect {
    const char* bg;
    const char* text;
    const char* accent;
    const char* textOnAccent;
    const char* headFamily;
    const char* numFamily;
    bool headCaps;
};

Expect expectedFor(const QString& look, const QString& scheme)
{
    const bool dark = scheme == QLatin1String("dark");
    if (look == QLatin1String("neutral"))
        return dark ? Expect{ "#1f2124", "#e3e5e8", "#7fb2dc", "#10161b", "DejaVu Sans", "DejaVu Sans", false }
                    : Expect{ "#eef0f1", "#1d2024", "#2b6a99", "#ffffff", "DejaVu Sans", "DejaVu Sans", false };
    const bool brandType = look == QLatin1String("unabara");
    const char* head = brandType ? "Orbitron" : "DejaVu Sans";
    const char* num = brandType ? "Share Tech Mono" : "DejaVu Sans";
    return dark ? Expect{ "#071c2c", "#e6f1f9", "#3498db", "#04141f", head, num, brandType }
                : Expect{ "#e6f1f9", "#0a2f4b", "#1b6aa3", "#ffffff", head, num, brandType };
}

// All palette tokens as literals (the first twelve from the approved
// mockups, the control-state five added with the chunk-2 controls; tint is
// the mockups' translucent accent, alpha included), so a wrong hex in Theme.qml's own
// table fails instead of agreeing with itself.
constexpr int kPaletteTokenCount = 17;
const char* const kPaletteTokenNames[kPaletteTokenCount] = {
    "bg", "panel", "sunken", "canvas", "ctl", "ctlBorder", "border", "text", "dim", "off", "accent",
    "textOnAccent", "ctlHover", "ctlPressed", "accentHover", "accentPressed", "tint"
};

QHash<QString, QString> expectedPalette(const QString& look, const QString& scheme)
{
    static const char* const neutralDark[kPaletteTokenCount] = {
        "#1f2124", "#26282c", "#17181b", "#131416", "#33363b", "#4a4e55", "#3a3d42", "#e3e5e8", "#a0a5ac",
        "#62666d", "#7fb2dc", "#10161b", "#3b3f45", "#2a2d31", "#92bfe3", "#6a9cc6", "#297fb2dc" };
    static const char* const neutralLight[kPaletteTokenCount] = {
        "#eef0f1", "#f9fafa", "#ffffff", "#c9cdd1", "#ffffff", "#bcc1c7", "#d4d8dc", "#1d2024", "#596069",
        "#a6abb1", "#2b6a99", "#ffffff", "#f3f5f6", "#e6e9eb", "#357ab0", "#22577e", "#1f2b6a99" };
    static const char* const blueDark[kPaletteTokenCount] = {
        "#071c2c", "#0b2942", "#04141f", "#031019", "#103654", "#1e5f8b", "#14405f", "#e6f1f9", "#8fb8d6",
        "#47708c", "#3498db", "#04141f", "#154268", "#0c2b44", "#4aa5e2", "#2a80bb", "#2e3498db" };
    static const char* const blueLight[kPaletteTokenCount] = {
        "#e6f1f9", "#f6fafd", "#ffffff", "#b9cedd", "#ffffff", "#9cc0da", "#c3dbea", "#0a2f4b", "#3c6c8d",
        "#9db6c7", "#1b6aa3", "#ffffff", "#f0f7fc", "#dfedf7", "#2279ba", "#155685", "#1f1b6aa3" };
    const bool dark = scheme == QLatin1String("dark");
    const char* const* values = look == QLatin1String("neutral") ? (dark ? neutralDark : neutralLight)
                                                                 : (dark ? blueDark : blueLight);
    QHash<QString, QString> out;
    for (int i = 0; i < kPaletteTokenCount; ++i)
        out.insert(QLatin1String(kPaletteTokenNames[i]), QLatin1String(values[i]));
    return out;
}

// "#rrggbb" for an opaque colour, "#aarrggbb" otherwise — the form the
// literal tables use, so a wrong ALPHA fails too.
QString hexWithAlpha(const QVariant& v)
{
    const QColor c = v.value<QColor>();
    return c.alpha() == 255 ? c.name(QColor::HexRgb) : c.name(QColor::HexArgb);
}

// <alias> -> absolute source path, for every <file> of a .qrc.
QHash<QString, QString> readQrc(const QString& qrcPath)
{
    QHash<QString, QString> entries;
    QFile f(qrcPath);
    if (!f.open(QIODevice::ReadOnly))
        return entries;
    const QDir base = QFileInfo(qrcPath).absoluteDir();
    QXmlStreamReader xml(&f);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QStringLiteral("file")) {
            const QString alias = xml.attributes().value(QStringLiteral("alias")).toString();
            const QString file = xml.readElementText().trimmed();
            const QString key = alias.isEmpty() ? file : alias;
            entries.insert(key, QDir::cleanPath(base.absoluteFilePath(file)));
        }
    }
    return entries;
}

// File names a qmldir declares types from ("Name 1.0 File.qml",
// "singleton Name 1.0 File.qml").
QSet<QString> qmldirFiles(const QString& qmldirPath)
{
    QSet<QString> files;
    QFile f(qmldirPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return files;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                             Qt::SkipEmptyParts);
        if (!parts.isEmpty() && parts.last().endsWith(QLatin1String(".qml")))
            files.insert(parts.last());
    }
    return files;
}

} // namespace

class UiStyleTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void styleIsInUse();
    // Must stay BEFORE the first look/scheme switch: the defect it guards
    // against existed only in the untouched startup state.
    void disabledControlsAreDimmedAtStartup();
    void wrongStyleNameFailsLoudly();
    void ratchetEveryTypeComesFromOurStyle();
    void liveSwitch_data();
    void liveSwitch();
    void openPopupsFollowSwitch();

    // Chunk 2: the everyday controls.
    void comboHighlightedRowReadable_data();
    void comboHighlightedRowReadable();
    void hoverAndPressStates();
    void focusRingOnEveryControl();
    void spinBoxKeyboardCommits();
    void spinBoxDefaultsAndSiteOverrides();
    void wheelScrollsNeverSteps();
    void appSitesLeaveTheWheelOff();
    void buttonIconsDrawOurSet();
    void unknownIconDrawsNothingWarnsOnce();
    void noDesktopIconMachinery();
    void labelSiteColorWins();
    void rowShareHeightAndBaseline_data();
    void rowShareHeightAndBaseline();

    void unknownIdsFallBack();
    void systemSchemeFollowsOs();
    void iconsDrawTinted();
    void styleFileListsAgree();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();

private:
    QObject* find(const QString& objectName) const;
    QVariant theme(const char* token) const;
    void setLookAndScheme(const QString& look, const QString& scheme);
    QString resolvedFamily(const QString& objectName) const;
    // Colour of `objectName`.color, or of `objectName`.<sub>.color when `sub`
    // is given; "<missing ...>" (a failing comparison, never a crash) when
    // the item or sub-object does not exist.
    QString colorOf(const QString& objectName, const char* sub = nullptr) const;
    // For keyboard-driven checks: FAILS (never skips) when the window cannot
    // become active on this platform.
    bool requireActiveWindow();
    // Every chunk-2 control's disabled look: Theme.off-based (or the quiet
    // border), and different from its enabled twin. `tag` names the state.
    void checkDisabledControls(const QString& tag);
    QQuickItem* item(const QString& objectName) const;
    QPointF sceneCenter(QQuickItem* it) const;
    void moveMouseAway();
    void clearFocus();
    // One wheel notch at the centre of `it`. Returns how many wheel events
    // `it` itself was offered: 1 when the notch landed on it.
    int sendWheel(QQuickItem* it, int angleY);
    void sendWheelAt(const QPointF& scenePos, int angleY);
    // The Flickable inside the ScrollView named `objectName` (null if none).
    QQuickItem* flickableOf(const QString& objectName) const;
    // Stops any wheel-driven movement of that view and puts it back to the
    // top (false if it is not there afterwards): slots that grab the window
    // after a wheel check must see the page where it was.
    bool scrollToTop(const QString& scrollViewName);
    // Focuses `spin`'s field and replaces its text, WITHOUT committing.
    void typeInto(QQuickItem* spin, const QString& text);
    // Pixels of `shot` inside `it`'s scene rect within `tolerance` (RGB
    // distance) of `ink`.
    int inkPixels(const QImage& shot, QQuickItem* it, const QColor& ink, int tolerance = 40) const;

    QQmlApplicationEngine* m_engine = nullptr;
    QQuickWindow* m_window = nullptr;
    QObject* m_theme = nullptr;
};

void UiStyleTest::initTestCase()
{
    g_previousHandler = qInstallMessageHandler(recordingHandler);

    const QStringList badFonts = UiGallery::registerBundledFonts();
    QVERIFY2(badFonts.isEmpty(), qPrintable(badFonts.join(QStringLiteral(", "))));

    m_engine = new QQmlApplicationEngine(this);
    UiGallery::prepareEngine(*m_engine, UiGallery::kStyleName);
    m_engine->load(UiGallery::galleryUrl());
    QVERIFY2(!m_engine->rootObjects().isEmpty(), "the gallery page did not load");
    m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().constFirst());
    QVERIFY(m_window);
    m_theme = m_engine->singletonInstance<QObject*>("UnabaraTheme", "Theme");
    QVERIFY2(m_theme, "Theme singleton not reachable");
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    settle();
}

void UiStyleTest::cleanupTestCase()
{
    delete m_engine;
    m_engine = nullptr;
    qInstallMessageHandler(g_previousHandler);
}

static QVariant propertyAt(QObject* o, std::initializer_list<const char*> path, const char* prop);

// Repeater delegates are not QObject children of anything findChild walks,
// so the visual item tree is searched as well.
static QQuickItem* findItem(QQuickItem* root, const QString& objectName)
{
    if (!root)
        return nullptr;
    if (root->objectName() == objectName)
        return root;
    const QList<QQuickItem*> children = root->childItems();
    for (QQuickItem* child : children)
        if (QQuickItem* hit = findItem(child, objectName))
            return hit;
    return nullptr;
}

QObject* UiStyleTest::find(const QString& objectName) const
{
    if (m_window->objectName() == objectName)
        return m_window;
    if (QObject* o = m_window->findChild<QObject*>(objectName))
        return o;
    return findItem(m_window->contentItem(), objectName);
}

QVariant UiStyleTest::theme(const char* token) const
{
    return m_theme->property(token);
}

void UiStyleTest::setLookAndScheme(const QString& look, const QString& scheme)
{
    m_theme->setProperty("look", look);
    m_theme->setProperty("scheme", scheme);
    settle();
}

QString UiStyleTest::resolvedFamily(const QString& objectName) const
{
    QObject* item = find(objectName);
    return item ? QFontInfo(item->property("font").value<QFont>()).family() : QString();
}

QString UiStyleTest::colorOf(const QString& objectName, const char* sub) const
{
    QObject* o = find(objectName);
    if (!o)
        return QStringLiteral("<missing ") + objectName + QLatin1Char('>');
    if (sub) {
        o = o->property(sub).value<QObject*>();
        if (!o)
            return QStringLiteral("<missing ") + objectName + QLatin1Char('.') + QLatin1String(sub)
                   + QLatin1Char('>');
    }
    return hex(o->property("color"));
}

bool UiStyleTest::requireActiveWindow()
{
    m_window->requestActivate();
    if (QTest::qWaitForWindowActive(m_window, 3000))
        return true;
    qWarning("window never became active: keyboard checks cannot run here");
    return false;
}

void UiStyleTest::styleIsInUse()
{
    QCOMPARE(QQuickStyle::name(), UiGallery::kStyleName);
    // The window type is the one control file this style already has.
    QCOMPARE(m_window->property("unabaraStyled").toBool(), true);
}

void UiStyleTest::wrongStyleNameFailsLoudly()
{
    // Process-wide, set once: a second style can only be tried in a child.
    const auto runGallery = [](const QStringList& args, QString* errOut) {
        QProcess p;
        // Journald-enabled Qt builds log to the journal when stderr is not a
        // terminal; the assertion below reads the child's stderr.
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("QT_FORCE_STDERR_LOGGING"), QStringLiteral("1"));
        p.setProcessEnvironment(env);
        p.setProgram(QStringLiteral(UI_GALLERY_BIN));
        p.setArguments(args);
        p.start();
        if (!p.waitForFinished(60000)) {
            p.kill();
            p.waitForFinished();
            return -1;
        }
        *errOut = QString::fromLocal8Bit(p.readAllStandardError());
        return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
    };

    QString err;
    // Positive control: the same child with our style loads.
    QCOMPARE(runGallery({ QStringLiteral("--check-load") }, &err), 0);

    const int code = runGallery({ QStringLiteral("--check-load"), QStringLiteral("--style-name"),
                                  QStringLiteral("NoSuchUnabaraStyle") },
                                &err);
    QVERIFY2(code != 0, "a wrong style name loaded the page instead of failing");
    QVERIFY2(err.contains(QLatin1String("NoSuchUnabaraStyle"))
                 && err.contains(QLatin1String("not installed")),
             qPrintable(QStringLiteral("unexpected failure output: ") + err));
}

void UiStyleTest::ratchetEveryTypeComesFromOurStyle()
{
    for (const QString& t : kNotYetStyled)
        QVERIFY2(kAllTypes.contains(t), qPrintable(QStringLiteral("kNotYetStyled names an unknown type: ") + t));

    QStringList styled;
    QStringList failures;
    for (const QString& type : kAllTypes) {
        QObject* instance = find(QStringLiteral("ratchet_") + type);
        if (!instance) {
            failures << type + QStringLiteral(": no ratchet_") + type + QStringLiteral(" instance in Gallery.qml");
            continue;
        }
        const QByteArray templateClass = "QQuick" + type.toLatin1();
        if (!instance->inherits(templateClass.constData())) {
            failures << type + QStringLiteral(": ratchet instance is a ")
                            + QLatin1String(instance->metaObject()->className());
            continue;
        }
        const bool marked = instance->property("unabaraStyled").toBool();
        const bool listed = kNotYetStyled.contains(type);
        if (marked)
            styled << type;
        if (!marked && !listed)
            failures << type + QStringLiteral(": not in kNotYetStyled, but not drawn by an UnabaraStyle file "
                                              "(missing control file, qmldir line or marker?)");
        if (marked && listed)
            failures << type + QStringLiteral(": now styled — remove it from kNotYetStyled");
    }

    qInfo("ratchet: %lld of %lld types styled (%s)", qlonglong(styled.size()),
          qlonglong(kAllTypes.size()), qPrintable(styled.join(QStringLiteral(", "))));
    qInfo("ratchet: kNotYetStyled (%lld): %s", qlonglong(kNotYetStyled.size()),
          qPrintable(kNotYetStyled.join(QStringLiteral(", "))));
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("\n"))));
}

// The window's all-group palette bindings (palette.text: ...) used to
// overwrite palette.disabled.* at initial evaluation, so on a fresh start —
// the default configuration — every disabled control was drawn in the
// enabled text colour until the first theme change.
void UiStyleTest::disabledControlsAreDimmedAtStartup()
{
    // Nothing has switched look or scheme yet: unabara, and offscreen
    // reports no OS scheme, which counts as dark.
    QCOMPARE(theme("lookId").toString(), QStringLiteral("unabara"));
    const QString off = QLatin1String(theme("dark").toBool() ? "#47708c" : "#9db6c7");
    QCOMPARE(hex(theme("off")), off);
    QVERIFY(hex(theme("text")) != off);
    QCOMPARE(colorOf(QStringLiteral("probe_disabledLabel")), off);
    // ...and so is every chunk-2 control, at start-up.
    checkDisabledControls(QStringLiteral("start-up"));
}

void UiStyleTest::liveSwitch_data()
{
    QTest::addColumn<QString>("look");
    QTest::addColumn<QString>("scheme");
    for (const UiGallery::Combo& c : UiGallery::allCombos())
        QTest::newRow(qPrintable(c.look + QLatin1Char('-') + c.scheme)) << c.look << c.scheme;
}

void UiStyleTest::liveSwitch()
{
    QFETCH(QString, look);
    QFETCH(QString, scheme);
    setLookAndScheme(look, scheme);
    const Expect e = expectedFor(look, scheme);

    // Window, text and accent: literal values.
    QCOMPARE(hex(m_window->property("color")), QLatin1String(e.bg));
    QCOMPARE(colorOf(QStringLiteral("role_window")), QLatin1String(e.bg));
    QCOMPARE(colorOf(QStringLiteral("role_windowText")), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("role_text")), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("probe_paletteHighlight")), QLatin1String(e.accent));
    QCOMPARE(hex(theme("accent")), QLatin1String(e.accent));
    QCOMPARE(colorOf(QStringLiteral("probe_highlightedText")), QLatin1String(e.textOnAccent));

    // Every token property carries its table value. A property that does
    // not (a token named on<Uppercase> was observed to read #000000 from
    // QML and C++ alike) fails here: palette tokens against Theme's own
    // table `p`, the rest against literals.
    const QVariantMap table = theme("p").toMap();
    QStringList paletteTokens;
    for (const char* name : kPaletteTokenNames)
        paletteTokens << QLatin1String(name);
    const QHash<QString, QString> literal = expectedPalette(look, scheme);
    for (const QString& token : paletteTokens) {
        QVERIFY2(table.contains(token), qPrintable(QStringLiteral("no table entry: ") + token));
        const QVariant value = theme(token.toLatin1().constData());
        QCOMPARE(hexWithAlpha(value), hexWithAlpha(table.value(token)));
        QVERIFY2(hexWithAlpha(value) == literal.value(token),
                 qPrintable(QStringLiteral("%1: Theme has %2, the literal table says %3")
                                .arg(token, hexWithAlpha(value), literal.value(token))));
    }
    // The focus halo is translucent by design (the mockups' translucent accent).
    QVERIFY(theme("tint").value<QColor>().alpha() < 255);
    // Disabled controls stay dimmed after every switch too.
    checkDisabledControls(look + QLatin1Char('-') + scheme);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(hex(theme("textOnAccent")), QLatin1String(e.textOnAccent));
    const bool dark = scheme == QLatin1String("dark");
    const QHash<QString, QString> meaning = {
        { QStringLiteral("video"), QStringLiteral("#ff8c00") },
        { QStringLiteral("warn"), QStringLiteral("#e0a030") },
        { QStringLiteral("ok"), QStringLiteral("#3cb371") },
        { QStringLiteral("bad"), QStringLiteral("#e05050") },
        { QStringLiteral("brand"), QStringLiteral("#3498db") },
        { QStringLiteral("warnText"), dark ? QStringLiteral("#e0a030") : QStringLiteral("#8a5a00") },
        { QStringLiteral("okText"), dark ? QStringLiteral("#3cb371") : QStringLiteral("#1c7a48") },
        { QStringLiteral("badText"), dark ? QStringLiteral("#e05050") : QStringLiteral("#c03030") },
        { QStringLiteral("tabOn"), look == QLatin1String("neutral") ? QLatin1String(e.text)
                                                                     : QLatin1String(e.accent) },
    };
    for (auto it = meaning.cbegin(); it != meaning.cend(); ++it)
        QCOMPARE(hex(theme(it.key().toLatin1().constData())), it.value());

    // ...and reads the same through QML (the gallery's swatch, a
    // Theme[name] lookup) as through the singleton's C++ property.
    QStringList allTokens = paletteTokens;
    for (auto it = meaning.cbegin(); it != meaning.cend(); ++it)
        allTokens << it.key();
    for (const QString& token : allTokens)
        QCOMPARE(colorOf(QStringLiteral("token_") + token), hex(theme(token.toLatin1().constData())));

    // The other app-read roles follow the matching tokens.
    const QHash<QString, const char*> roleToken = {
        { QStringLiteral("placeholderText"), "dim" }, { QStringLiteral("mid"), "border" },
        { QStringLiteral("midlight"), "panel" },      { QStringLiteral("base"), "sunken" },
        { QStringLiteral("dark"), "ctlBorder" },      { QStringLiteral("window"), "bg" },
        { QStringLiteral("windowText"), "text" },     { QStringLiteral("text"), "text" },
    };
    for (const QString& role : kAppPaletteRoles)
        QCOMPARE(colorOf(QStringLiteral("role_") + role), hex(theme(roleToken.value(role))));

    // Our controls follow the switch too (they read Theme, not the palette).
    QCOMPARE(colorOf(QStringLiteral("ratchet_Label")), QLatin1String(e.text));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("ratchet_Button")), { "contentItem", "@text" }, "color")),
             QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("ratchet_TextField")), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("ratchet_TextField"), "background"), hex(theme("sunken")));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("ratchet_RadioButton")), { "contentItem", "@text" }, "color")),
             QLatin1String(e.text));
    // Fallback (Basic) controls draw from the palette the window feeds.
    QObject* group = find(QStringLiteral("ratchet_GroupBox"));
    QVERIFY(group);
    QObject* groupBg = group->property("background").value<QObject*>();
    QVERIFY(groupBg);
    QObject* groupBorder = groupBg->property("border").value<QObject*>();
    QVERIFY(groupBorder);
    QCOMPARE(hex(groupBorder->property("color")), hex(theme("border")));

    // Font roles resolve to the bundled faces.
    QCOMPARE(resolvedFamily(QStringLiteral("probe_headFont")), QLatin1String(e.headFamily));
    QCOMPARE(resolvedFamily(QStringLiteral("probe_numFont")), QLatin1String(e.numFamily));
    QCOMPARE(resolvedFamily(QStringLiteral("probe_bodyFont")), QStringLiteral("DejaVu Sans"));
    QCOMPARE(resolvedFamily(QStringLiteral("ratchet_Button")), QStringLiteral("DejaVu Sans"));
    QObject* headProbe = find(QStringLiteral("probe_headFont"));
    QVERIFY(headProbe);
    const QFont head = headProbe->property("font").value<QFont>();
    QCOMPARE(head.capitalization() == QFont::AllUppercase, e.headCaps);
    QCOMPARE(head.letterSpacing() > 0, e.headCaps);
}

void UiStyleTest::openPopupsFollowSwitch()
{
    QMetaObject::invokeMethod(m_window, "openPopups");
    settle();
    QTest::qWait(200);

    QObject* dialog = find(QStringLiteral("ratchet_Dialog"));
    QObject* menu = find(QStringLiteral("ratchet_Menu"));
    QObject* popup = find(QStringLiteral("ratchet_Popup"));
    QObject* tip = find(QStringLiteral("ratchet_ToolTip"));
    QObject* combo = find(QStringLiteral("ratchet_ComboBox"));
    QVERIFY(combo);
    QObject* comboPopup = combo->property("popup").value<QObject*>();
    QVERIFY(dialog && menu && popup && tip && comboPopup);
    for (QObject* p : { dialog, menu, popup, tip, comboPopup })
        QVERIFY2(p->property("visible").toBool(),
                 qPrintable(QStringLiteral("not open: ") + p->objectName()));

    const auto bgOf = [](QObject* p) {
        return hex(p->property("background").value<QObject*>()->property("color"));
    };
    QSet<QString> seenDialogBg;
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const Expect e = expectedFor(c.look, c.scheme);
        const QString id = c.look + QLatin1Char('-') + c.scheme + QStringLiteral(": ");
        QVERIFY2(bgOf(dialog) == QLatin1String(e.bg), qPrintable(id + QStringLiteral("dialog ") + bgOf(dialog)));
        QVERIFY2(bgOf(menu) == QLatin1String(e.bg), qPrintable(id + QStringLiteral("menu ") + bgOf(menu)));
        // Our Popup (and the combo list built on it) is the panel surface.
        QVERIFY2(bgOf(popup) == hex(theme("panel")), qPrintable(id + QStringLiteral("popup ") + bgOf(popup)));
        QVERIFY2(bgOf(comboPopup) == hex(theme("panel")),
                 qPrintable(id + QStringLiteral("combo popup ") + bgOf(comboPopup)));
        QVERIFY2(bgOf(tip) == hex(theme("panel")), qPrintable(id + QStringLiteral("tooltip ") + bgOf(tip)));
        QCOMPARE(hex(tip->property("contentItem").value<QObject*>()->property("color")), QLatin1String(e.text));
        QCOMPARE(colorOf(QStringLiteral("probe_dialogLabel")), QLatin1String(e.text));
        seenDialogBg << bgOf(dialog);
        for (QObject* p : { dialog, menu, popup, tip, comboPopup })
            QVERIFY2(p->property("visible").toBool(),
                     qPrintable(id + QStringLiteral("closed by the switch: ") + p->objectName()));
    }
    // 3 looks x 2 schemes, Unabara and Deep Blue share colours.
    QCOMPARE(seenDialogBg.size(), 4);

    QMetaObject::invokeMethod(m_window, "closePopups");
    settle();
}


// ── chunk 2 helpers ─────────────────────────────────────────────────────

static QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> out;
    if (!root)
        return out;
    const QList<QQuickItem*> children = root->childItems();
    for (QQuickItem* child : children) {
        out << child;
        out << descendants(child);
    }
    return out;
}

// Follows `path` (object-valued properties) from `o`, then reads `prop`.
// The item that actually draws the text: `o` itself when it is a visible
// Text / TextInput showing something, else its first such descendant.
// A control's contentItem is often a wrapper (UIconText, or the empty
// T.TextField of a non-editable ComboBox) whose own `color` is not what is
// painted — asserting on the wrapper would pass with a broken label.
static QObject* drawnText(QObject* o)
{
    auto* it = qobject_cast<QQuickItem*>(o);
    if (!it)
        return nullptr;
    const bool isText = it->inherits("QQuickText") || it->inherits("QQuickTextInput");
    if (isText && it->isVisible() && !it->property("text").toString().isEmpty())
        return it;
    const QList<QQuickItem*> children = it->childItems();
    for (QQuickItem* child : children)
        if (QObject* hit = drawnText(child))
            return hit;
    return nullptr;
}

// Follows `path` through object-valued properties; the pseudo-step "@text"
// descends to the item that draws the text (see drawnText).
static QVariant propertyAt(QObject* o, std::initializer_list<const char*> path, const char* prop)
{
    for (const char* step : path) {
        if (!o)
            return {};
        o = qstrcmp(step, "@text") == 0 ? drawnText(o) : o->property(step).value<QObject*>();
    }
    return o ? o->property(prop) : QVariant();
}

// WCAG 2 contrast ratio.
static double contrast(const QColor& a, const QColor& b)
{
    const auto lum = [](const QColor& c) {
        const auto ch = [](double v) {
            v /= 255.0;
            return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * ch(c.red()) + 0.7152 * ch(c.green()) + 0.0722 * ch(c.blue());
    };
    const double la = lum(a);
    const double lb = lum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QQuickItem* UiStyleTest::item(const QString& objectName) const
{
    return qobject_cast<QQuickItem*>(find(objectName));
}

QPointF UiStyleTest::sceneCenter(QQuickItem* it) const
{
    return it->mapToScene(QPointF(it->width() / 2, it->height() / 2));
}

void UiStyleTest::moveMouseAway()
{
    // The header's status label, far right: nothing interactive there.
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, 8));
    settle();
}

void UiStyleTest::clearFocus()
{
    m_window->contentItem()->forceActiveFocus();
    settle();
}

int UiStyleTest::sendWheel(QQuickItem* it, int angleY)
{
    WheelCounter counter;
    it->installEventFilter(&counter);
    sendWheelAt(sceneCenter(it), angleY);
    it->removeEventFilter(&counter);
    return counter.count;
}

void UiStyleTest::typeInto(QQuickItem* spin, const QString& text)
{
    spin->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
    for (const QChar ch : text) // keyClicks() exists for QWidget only
        QTest::keyClick(m_window, ch.toLatin1());
    settle();
}

void UiStyleTest::sendWheelAt(const QPointF& pos, int angleY)
{
    QWheelEvent ev(pos, m_window->mapToGlobal(pos), QPoint(), QPoint(0, angleY), Qt::NoButton,
                   Qt::NoModifier, Qt::NoScrollPhase, false);
    // An advancing timestamp, on the clock QTest stamps its mouse events
    // with: Flickable derives a velocity from the time since the previous
    // wheel event OR mouse press it saw, and drops a notch whose timestamp
    // did not advance past it. A hand-made event's timestamp is 0 (only the
    // first notch of the run would ever scroll a view), and a private clock
    // would fall behind QTest's after the first mouseClick.
    QTest::lastMouseTimestamp += 50;
    ev.setTimestamp(quint64(QTest::lastMouseTimestamp));
    QCoreApplication::sendEvent(m_window, &ev);
    settle();
}

QQuickItem* UiStyleTest::flickableOf(const QString& objectName) const
{
    QQuickItem* view = item(objectName);
    return view ? qobject_cast<QQuickItem*>(view->property("contentItem").value<QObject*>()) : nullptr;
}

bool UiStyleTest::scrollToTop(const QString& scrollViewName)
{
    QQuickItem* flick = flickableOf(scrollViewName);
    if (!flick)
        return false;
    // A wheel notch may still be moving the view (animated on some setups).
    QMetaObject::invokeMethod(flick, "cancelFlick");
    if (!QTest::qWaitFor([flick] { return !flick->property("moving").toBool(); }, 3000))
        return false;
    flick->setProperty("contentY", 0);
    settle();
    return qFuzzyIsNull(flick->property("contentY").toReal());
}

int UiStyleTest::inkPixels(const QImage& shot, QQuickItem* it, const QColor& ink, int tolerance) const
{
    const QRect r = it->mapRectToScene(QRectF(0, 0, it->width(), it->height())).toAlignedRect()
                        .intersected(shot.rect());
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
            const QColor c = shot.pixelColor(x, y);
            const int dr = c.red() - ink.red(), dg = c.green() - ink.green(), db = c.blue() - ink.blue();
            if (dr * dr + dg * dg + db * db <= tolerance * tolerance)
                ++n;
        }
    return n;
}

void UiStyleTest::checkDisabledControls(const QString& tag)
{
    const QString off = hex(theme("off"));
    const QString quiet = hex(theme("border"));
    QVERIFY2(off != hex(theme("text")), qPrintable(tag));

    struct Probe {
        const char* disabled;
        std::initializer_list<const char*> path;
        const char* expectedToken; // what the disabled control must show
        const char* enabledTwin;   // must show something else (nullptr: no twin)
    };
    const Probe probes[] = {
        { "probe_disabledLabel", {}, "off", "ratchet_Label" },
        { "probe_disabledButton", { "contentItem", "@text" }, "off", "ratchet_Button" },
        { "probe_disabledButton", { "background", "border" }, "border", "ratchet_Button" },
        { "probe_disabledToolButton", { "contentItem", "@text" }, "off", "ratchet_ToolButton" },
        { "probe_disabledCheckBox", { "contentItem", "@text" }, "off", "ratchet_CheckBox" },
        { "probe_disabledCheckBox", { "indicator", "border" }, "border", "ratchet_CheckBox" },
        { "probe_disabledCheckedCheckBox", { "indicator" }, "off", nullptr },
        { "probe_disabledRadio", { "contentItem", "@text" }, "off", "ratchet_RadioButton" },
        { "probe_disabledTextField", {}, "off", "ratchet_TextField" },
        { "probe_disabledSpinBox", { "contentItem", "@text" }, "off", "ratchet_SpinBox" },
        { "probe_disabledCombo", { "contentItem", "@text" }, "off", "ratchet_ComboBox" },
        { "probe_disabledCombo", { "indicator" }, "off", "ratchet_ComboBox" },
        { "probe_disabledSlider", { "handle" }, "off", "ratchet_Slider" },
        { "probe_disabledItemDelegate", { "contentItem", "@text" }, "off", "ratchet_ItemDelegate" },
    };
    QStringList failures;
    for (const Probe& p : probes) {
        QObject* d = find(QLatin1String(p.disabled));
        if (!d) {
            failures << QStringLiteral("no ") + QLatin1String(p.disabled) + QStringLiteral(" in the gallery");
            continue;
        }
        QString where = QLatin1String(p.disabled);
        for (const char* step : p.path)
            where += QLatin1Char('.') + QLatin1String(step);
        if (d->property("enabled").toBool())
            failures << where + QStringLiteral(" is not disabled");
        const QString got = hex(propertyAt(d, p.path, "color"));
        const QString want = QLatin1String(p.expectedToken) == QLatin1String("off") ? off : quiet;
        if (got != want)
            failures << QStringLiteral("%1: %2, expected %3 (%4)").arg(where, got, want,
                                                                       QLatin1String(p.expectedToken));
        if (p.enabledTwin) {
            const QString twin = hex(propertyAt(find(QLatin1String(p.enabledTwin)), p.path, "color"));
            if (twin == got)
                failures << QStringLiteral("%1: the enabled %2 shows the same %3").arg(where,
                                                                                    QLatin1String(p.enabledTwin), got);
        }
    }
    QVERIFY2(failures.isEmpty(), qPrintable(tag + QStringLiteral(":\n") + failures.join(QLatin1Char('\n'))));
}

// The open list's highlighted row (keyboard/mouse position) must stay
// readable: accent fill, textOnAccent text, and real contrast between them.
// The long list stands for the app's font combo: it scrolls inside the
// window, and the current row is in view when the list opens.
void UiStyleTest::comboHighlightedRowReadable_data()
{
    liveSwitch_data();
}

void UiStyleTest::comboHighlightedRowReadable()
{
    QFETCH(QString, look);
    QFETCH(QString, scheme);
    setLookAndScheme(look, scheme);

    QObject* combo = find(QStringLiteral("probe_comboLong"));
    QVERIFY(combo);
    QCOMPARE(combo->property("currentIndex").toInt(), 150);
    QObject* popup = combo->property("popup").value<QObject*>();
    QVERIFY(popup);
    QMetaObject::invokeMethod(popup, "open");
    settle();
    QTest::qWait(50);
    QVERIFY(popup->property("visible").toBool());
    QCOMPARE(combo->property("highlightedIndex").toInt(), 150);

    // Inside the window: the list scrolls rather than running off-screen.
    QVERIFY2(popup->property("height").toReal() <= m_window->height(),
             qPrintable(QString::number(popup->property("height").toReal())));
    auto* list = qobject_cast<QQuickItem*>(popup->property("contentItem").value<QObject*>());
    QVERIFY(list && list->inherits("QQuickListView"));
    QVERIFY(list->property("contentHeight").toReal() > list->height());

    QQuickItem* highlighted = nullptr;
    QQuickItem* plainRow = nullptr;
    for (QQuickItem* d : descendants(list)) {
        if (!d->inherits("QQuickItemDelegate") || !d->isVisible())
            continue;
        if (d->property("highlighted").toBool())
            highlighted = d;
        else if (!plainRow)
            plainRow = d;
    }
    QVERIFY2(highlighted, "no highlighted row in the open list");
    QVERIFY(plainRow);
    QCOMPARE(highlighted->property("unabaraStyled").toBool(), true);
    QCOMPARE(highlighted->property("text").toString(), QStringLiteral("Font family 150"));

    // In view, not scrolled away.
    const QPointF top = highlighted->mapToItem(list, QPointF(0, 0));
    QVERIFY2(top.y() >= 0 && top.y() + highlighted->height() <= list->height() + 0.5,
             qPrintable(QStringLiteral("highlighted row at %1 in a %2 px list").arg(top.y()).arg(list->height())));

    const QColor text = propertyAt(highlighted, { "contentItem", "@text" }, "color").value<QColor>();
    const QColor fill = propertyAt(highlighted, { "background" }, "color").value<QColor>();
    QCOMPARE(text.name(), hex(theme("textOnAccent")));
    QCOMPARE(fill.name(), hex(theme("accent")));
    QVERIFY2(contrast(text, fill) >= 4.5,
             qPrintable(QStringLiteral("highlighted row: %1 on %2, contrast %3")
                            .arg(text.name(), fill.name()).arg(contrast(text, fill))));
    // An ordinary row: body text on the list's panel surface.
    const QColor rowText = propertyAt(plainRow, { "contentItem", "@text" }, "color").value<QColor>();
    const QColor panel = theme("panel").value<QColor>();
    QCOMPARE(rowText.name(), hex(theme("text")));
    QVERIFY(contrast(rowText, panel) >= 4.5);

    QMetaObject::invokeMethod(popup, "close");
    settle();
}

// Static sheets cannot show these: drive real mouse events.
void UiStyleTest::hoverAndPressStates()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    const QString hover = hex(theme("ctlHover"));
    const QString pressed = hex(theme("ctlPressed"));
    QVERIFY(hover != hex(theme("ctl")) && pressed != hex(theme("ctl")) && hover != pressed);

    struct Case {
        const char* name;
        std::initializer_list<const char*> path;
        const char* restToken;
        const char* hoverToken;
        const char* pressToken;
    };
    const Case cases[] = {
        { "ratchet_Button", { "background" }, "ctl", "ctlHover", "ctlPressed" },
        { "ratchet_ComboBox", { "background" }, "ctl", "ctlHover", "ctlPressed" },
        { "ratchet_CheckBox", { "indicator", "border" }, "ctlBorder", "accent", "accent" },
        { "ratchet_CheckBox", { "indicator" }, "sunken", "sunken", "ctlPressed" },
        { "ratchet_Slider", { "handle" }, "accent", "accentHover", "accentPressed" },
        { "ratchet_ToolButton", { "background" }, nullptr, "ctlHover", "ctlPressed" },
    };
    for (const Case& c : cases) {
        QQuickItem* it = item(QLatin1String(c.name));
        QVERIFY2(it, c.name);
        QQuickItem* target = it;
        if (QLatin1String(c.name) == QLatin1String("ratchet_Slider"))
            target = qobject_cast<QQuickItem*>(it->property("handle").value<QObject*>());
        QVERIFY(target);
        const QPoint at = sceneCenter(target).toPoint();
        const QVariant sliderValue = it->property("value");
        const QVariant checked = it->property("checked");

        moveMouseAway();
        const auto colour = [&] { return hex(propertyAt(it, c.path, "color")); };
        if (c.restToken)
            QVERIFY2(colour() == hex(theme(c.restToken)),
                     qPrintable(QStringLiteral("%1 at rest: %2").arg(QLatin1String(c.name), colour())));
        QTest::mouseMove(m_window, at);
        settle();
        QVERIFY2(it->property("hovered").toBool(), c.name);
        QVERIFY2(colour() == hex(theme(c.hoverToken)),
                 qPrintable(QStringLiteral("%1 hovered: %2, expected %3")
                                .arg(QLatin1String(c.name), colour(), hex(theme(c.hoverToken)))));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
        settle();
        QVERIFY2(colour() == hex(theme(c.pressToken)),
                 qPrintable(QStringLiteral("%1 pressed: %2, expected %3")
                                .arg(QLatin1String(c.name), colour(), hex(theme(c.pressToken)))));
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
        settle();

        // Undo what the click did.
        if (QObject* popup = it->property("popup").value<QObject*>())
            QMetaObject::invokeMethod(popup, "close");
        if (checked.isValid())
            it->setProperty("checked", checked);
        if (sliderValue.isValid())
            it->setProperty("value", sliderValue);
        moveMouseAway();
        clearFocus();
    }
}

// Keyboard focus is VISIBLE on every control: accent border + tint halo.
void UiStyleTest::focusRingOnEveryControl()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    const QString tint = hexWithAlpha(theme("tint"));
    for (const char* name : { "ratchet_Button", "ratchet_ToolButton", "ratchet_CheckBox", "ratchet_RadioButton",
                              "ratchet_ComboBox", "ratchet_Slider", "ratchet_TextField", "ratchet_SpinBox" }) {
        QQuickItem* it = item(QLatin1String(name));
        QVERIFY2(it, name);
        const auto visibleRings = [&] {
            QList<QQuickItem*> rings;
            for (QQuickItem* d : descendants(it))
                if (d->property("shown").isValid() && d->isVisible())
                    rings << d;
            return rings;
        };
        clearFocus();
        QVERIFY2(visibleRings().isEmpty(), qPrintable(QLatin1String(name) + QStringLiteral(": ring without focus")));
        it->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY2(it->hasActiveFocus(), name);
        const QList<QQuickItem*> rings = visibleRings();
        QVERIFY2(rings.size() == 1, qPrintable(QStringLiteral("%1: %2 visible focus rings")
                                                   .arg(QLatin1String(name)).arg(rings.size())));
        QCOMPARE(hexWithAlpha(propertyAt(rings.constFirst(), { "border" }, "color")), tint);
        QVERIFY(propertyAt(rings.constFirst(), { "border" }, "width").toReal() >= 2);
    }
    clearFocus();
}

// The SpinBox contract (see SpinBox.qml), through real key events. Uses
// the gallery's non-identity box (tenths: "5.5" -> 55) whose `value:` is a
// plain binding to win.mappedBacking.
void UiStyleTest::spinBoxKeyboardCommits()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    QQuickItem* spin = item(QStringLiteral("probe_spinMapped"));
    QQuickItem* readButton = item(QStringLiteral("probe_readButton"));
    QVERIFY(spin && readButton);
    const QString dp = QLocale().decimalPoint();
    const auto type = [&](const QString& text) { typeInto(spin, text); };
    const auto value = [&] { return spin->property("value").toInt(); };

    m_window->setProperty("mappedBacking", 200);
    settle();
    QCOMPARE(value(), 200);
    QCOMPARE(spin->property("displayText").toString(), QStringLiteral("20") + dp + QStringLiteral("0"));
    QCOMPARE(spin->property("live").toBool(), false);
    QSignalSpy modified(spin, SIGNAL(valueModified()));

    // Typing never commits per keystroke...
    type(QStringLiteral("5") + dp + QStringLiteral("5"));
    QVERIFY2(value() == 200 && modified.count() == 0,
             qPrintable(QStringLiteral("after typing: value %1, %2 valueModified").arg(value()).arg(modified.count())));
    // ...Enter commits once, through valueFromText (55, not a plain-integer 5).
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QCOMPARE(value(), 55);
    QCOMPARE(modified.count(), 1);

    // The plain `value:` binding survived the typed entry...
    m_window->setProperty("mappedBacking", 123);
    settle();
    QCOMPARE(value(), 123);
    // ...and an arrow step.
    QTest::keyClick(m_window, Qt::Key_Up);
    settle();
    QCOMPARE(value(), 124);
    m_window->setProperty("mappedBacking", 300);
    settle();
    QCOMPARE(value(), 300);

    // Type, then Tab away: commits.
    modified.clear();
    type(QStringLiteral("7") + dp + QStringLiteral("5"));
    QCOMPARE(value(), 300);
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QCOMPARE(value(), 75);
    QCOMPARE(modified.count(), 1);

    // Type, then CLICK a button that reads the value in onClicked: the
    // click takes focus first, which commits, so the handler sees 15.
    m_window->setProperty("mappedBacking", 250);
    settle();
    QCOMPARE(value(), 250);
    type(QStringLiteral("1") + dp + QStringLiteral("5"));
    QCOMPARE(value(), 250);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(readButton).toPoint());
    settle();
    QCOMPARE(readButton->property("seen").toInt(), 15);
    QCOMPARE(value(), 15);

    // Type, then click a plain MouseArea (it never takes focus by itself,
    // like the overlay canvas cells and the Cells list rows). The app's
    // idiom there is forceActiveFocus() as the handler's first statement:
    // the half-typed value must be committed, synchronously, before the
    // rest of the handler runs — otherwise it would later be applied to
    // whatever the handler selected.
    QQuickItem* focusTaker = item(QStringLiteral("probe_focusTaker"));
    QVERIFY(focusTaker);
    m_window->setProperty("mappedBacking", 260); // a new value: 250 would not re-notify
    settle();
    QCOMPARE(value(), 260);
    modified.clear();
    type(QStringLiteral("3") + dp + QStringLiteral("5"));
    QCOMPARE(value(), 260);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(focusTaker).toPoint());
    settle();
    QCOMPARE(focusTaker->property("seen").toInt(), 35);
    QCOMPARE(value(), 35);
    QCOMPARE(modified.count(), 1);

    // Type, then pick another entry of a combo whose handler acts on what
    // was typed (the app's Template and Editing combos). The press on the
    // combo takes focus, which commits, so onActivated — run by the click on
    // the list row — sees the typed value, not the one before it.
    QQuickItem* wheelCombo = item(QStringLiteral("probe_comboObjects"));
    QVERIFY(wheelCombo);
    QObject* comboPopup = wheelCombo->property("popup").value<QObject*>();
    QVERIFY(comboPopup);
    m_window->setProperty("mappedBacking", 265);
    settle();
    QCOMPARE(value(), 265);
    modified.clear();
    type(QStringLiteral("2") + dp + QStringLiteral("5"));
    QCOMPARE(value(), 265);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(wheelCombo).toPoint());
    QTRY_VERIFY(comboPopup->property("opened").toBool());
    QCOMPARE(value(), 25);
    QCOMPARE(modified.count(), 1);
    QCOMPARE(wheelCombo->property("seenOnActivate").toInt(), -1); // nothing picked yet
    {
        QObject* rows = comboPopup->property("contentItem").value<QObject*>();
        QVERIFY(rows);
        QQuickItem* secondRow = nullptr;
        QVERIFY(QMetaObject::invokeMethod(rows, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, secondRow), Q_ARG(int, 1)));
        QVERIFY(secondRow);
        QTest::mouseMove(m_window, sceneCenter(secondRow).toPoint());
        settle();
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(secondRow).toPoint());
        QTRY_VERIFY(!comboPopup->property("visible").toBool());
    }
    QCOMPARE(wheelCombo->property("currentIndex").toInt(), 1);
    QCOMPARE(wheelCombo->property("seenOnActivate").toInt(), 25);
    QCOMPARE(modified.count(), 1);
    wheelCombo->setProperty("currentIndex", 0);
    moveMouseAway();

    // Type, then turn the WHEEL over other controls — that same combo, another
    // SpinBox, a Slider, the box being typed into. The wheel never changes a
    // control and never takes focus, so nothing happens at all: no entry
    // change, no handler, no commit, the typed text still there. (When the
    // wheel cycled combos, one notch over the app's Template combo loaded
    // another template and the half-typed size was applied to the NEW one.)
    QQuickItem* otherSpin = item(QStringLiteral("ratchet_SpinBox"));
    QQuickItem* slider = item(QStringLiteral("ratchet_Slider"));
    QVERIFY(wheelCombo && otherSpin && slider);
    QObject* typedField = spin->property("contentItem").value<QObject*>();
    QVERIFY(typedField);
    m_window->setProperty("mappedBacking", 270);
    settle();
    QCOMPARE(value(), 270);
    modified.clear();
    const QString typed = QStringLiteral("4") + dp + QStringLiteral("5");
    type(typed);
    QCOMPARE(value(), 270);
    QQuickItem* focusBefore = m_window->activeFocusItem();
    QCOMPARE(static_cast<QObject*>(focusBefore), typedField);
    const int activationsBefore = wheelCombo->property("seenOnActivate").toInt();
    const int otherSpinBefore = otherSpin->property("value").toInt();
    const double sliderBefore = slider->property("value").toDouble();
    for (QQuickItem* target : { wheelCombo, otherSpin, slider, spin }) {
        for (int notch : { -120, 120 }) {
            const QByteArray where = target->objectName().toUtf8() + (notch < 0 ? " down" : " up");
            // The notch did land on the control (it was offered the event).
            QVERIFY2(sendWheel(target, notch) == 1, where.constData());
            QVERIFY2(m_window->activeFocusItem() == focusBefore, where.constData());
            QVERIFY2(value() == 270 && modified.count() == 0,
                     qPrintable(QStringLiteral("%1: value %2, %3 valueModified")
                                    .arg(QLatin1String(where)).arg(value()).arg(modified.count())));
            QVERIFY2(typedField->property("text").toString() == typed, where.constData());
            // After EVERY notch: an up notch would undo a down notch.
            QVERIFY2(wheelCombo->property("currentIndex").toInt() == 0, where.constData());
            QVERIFY2(wheelCombo->property("seenOnActivate").toInt() == activationsBefore, where.constData());
            QVERIFY2(otherSpin->property("value").toInt() == otherSpinBefore, where.constData());
            QVERIFY2(slider->property("value").toDouble() == sliderBefore, where.constData());
        }
    }
    // The typed text is still pending: Tab commits it, once.
    QTest::keyClick(m_window, Qt::Key_Tab);
    settle();
    QCOMPARE(value(), 45);
    QCOMPARE(modified.count(), 1);
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));

    m_window->setProperty("mappedBacking", 200);
    moveMouseAway();
    clearFocus();
}

void UiStyleTest::spinBoxDefaultsAndSiteOverrides()
{
    // Every control a user clicks takes focus on click, on every platform
    // (Qt's own default is tab-only on macOS). A typed SpinBox value commits
    // on focus loss, so this is what makes "click elsewhere" commit it.
    for (const char* name : { "ratchet_Button", "ratchet_ToolButton", "ratchet_ComboBox", "ratchet_CheckBox",
                              "ratchet_RadioButton", "ratchet_Slider" }) {
        QQuickItem* control = item(QLatin1String(name));
        QVERIFY2(control, name);
        const int policy = control->property("focusPolicy").toInt();
        QVERIFY2((policy & int(Qt::StrongFocus)) == int(Qt::StrongFocus), name);
    }
    // ...and none of them takes focus on the WHEEL (the bit Qt::WheelFocus
    // adds to Qt::StrongFocus): the wheel scrolls the panel a control sits
    // in, and scrolling must not move focus (which would commit a half-typed
    // value) just because the pointer was over a control.
    // SpinBox keeps Qt's own policy on purpose: its text field takes click
    // focus by itself, and the Video Offset block in TimelineView relies on
    // arrow clicks NOT moving focus.
    const int wheelBit = int(Qt::WheelFocus) & ~int(Qt::StrongFocus);
    for (const char* name : { "ratchet_Button", "ratchet_ToolButton", "ratchet_ComboBox", "ratchet_CheckBox",
                              "ratchet_RadioButton", "ratchet_Slider", "ratchet_SpinBox" }) {
        const int policy = item(QLatin1String(name))->property("focusPolicy").toInt();
        QVERIFY2((policy & wheelBit) == 0, name);
    }
    QCOMPARE(item(QStringLiteral("ratchet_ComboBox"))->property("focusPolicy").toInt(), int(Qt::StrongFocus));

    QQuickItem* plain = item(QStringLiteral("ratchet_SpinBox"));
    QQuickItem* notEditable = item(QStringLiteral("probe_spinNotEditable"));
    QQuickItem* thousands = item(QStringLiteral("probe_spinThousands"));
    QQuickItem* siteText = item(QStringLiteral("probe_spinSiteText"));
    QVERIFY(plain && notEditable && thousands && siteText);

    // contentItem IS a TextInput, with what TimelineView's Video Offset box
    // reaches for (contentItem as TextInput, acceptableInput,
    // editingFinished, up/down.pressed).
    QObject* field = plain->property("contentItem").value<QObject*>();
    QVERIFY(field);
    QCOMPARE(QLatin1String(field->metaObject()->className()), QLatin1String("QQuickTextInput"));
    QVERIFY(field->property("acceptableInput").isValid());
    QVERIFY(field->metaObject()->indexOfSignal("editingFinished()") >= 0);
    QVERIFY(propertyAt(plain, { "up" }, "pressed").isValid());
    QVERIFY(propertyAt(plain, { "down" }, "pressed").isValid());

    // Style defaults: editable (the gallery's box does not say so), no
    // wheel stepping, no live commits.
    QCOMPARE(plain->property("editable").toBool(), true);
    QCOMPARE(field->property("readOnly").toBool(), false);
    QCOMPARE(plain->property("wheelEnabled").toBool(), false);
    QCOMPARE(plain->property("live").toBool(), false);
    // ...and site values win.
    QCOMPARE(notEditable->property("editable").toBool(), false);
    QCOMPARE(propertyAt(notEditable, { "contentItem" }, "readOnly").toBool(), true);

    // No locale group separator by default (the probe's locale is en_US,
    // which has one: Basic would show "1,920"); a site's textFromValue wins.
    QCOMPARE(QLocale(QStringLiteral("en_US")).toString(1920), QStringLiteral("1,920"));
    QCOMPARE(thousands->property("displayText").toString(), QStringLiteral("1920"));
    QCOMPARE(siteText->property("displayText").toString(), QStringLiteral("1920 px"));

    // The rule behind the binding checks, at the source: the style never
    // assigns control.value from JavaScript (the KDE style did, per
    // keystroke, which broke the app's plain value: bindings).
    QFile qml(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/UnabaraStyle/SpinBox.qml"));
    QVERIFY(qml.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString source = QString::fromUtf8(qml.readAll());
    QVERIFY2(!source.contains(QRegularExpression(QStringLiteral("\\bvalue\\s*=[^=]"))),
             "SpinBox.qml assigns `value` from JavaScript");
    QVERIFY2(!source.contains(QRegularExpression(QStringLiteral("\\blive\\s*:\\s*true"))),
             "SpinBox.qml sets live: true");
}

// The mouse wheel never changes a ComboBox, SpinBox or Slider (the KDE
// desktop style did, and one notch over the app's Template combo loaded
// another template): over one of them it scrolls the view they sit in, like
// anywhere else on an editor panel. A site that sets wheelEnabled: true still
// gets wheel stepping, and an open combo list still scrolls.
void UiStyleTest::wheelScrollsNeverSteps()
{
    moveMouseAway();
    clearFocus();
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));
    QQuickItem* const focusBefore = m_window->activeFocusItem();

    // 1. Style default, both directions: nothing changes, focus included.
    // (Each control is offered its notch; at this window size the page has
    // nothing to scroll, so the notch then simply goes unused.)
    QQuickItem* spin = item(QStringLiteral("ratchet_SpinBox"));
    QQuickItem* slider = item(QStringLiteral("ratchet_Slider"));
    QQuickItem* combo = item(QStringLiteral("probe_comboObjects"));
    QVERIFY(spin && slider && combo);
    for (QQuickItem* control : { spin, slider, combo })
        QVERIFY2(!control->property("wheelEnabled").toBool(), qPrintable(control->objectName()));
    const double sliderBefore = slider->property("value").toDouble();
    const int activatedBefore = combo->property("seenOnActivate").toInt();
    QCOMPARE(spin->property("value").toInt(), 42);
    QCOMPARE(combo->property("currentIndex").toInt(), 0);
    // A model of objects shows its textRole field.
    QCOMPARE(combo->property("displayText").toString(), QStringLiteral("Unabara"));
    for (int notch : { 120, -120, -120 }) {
        QCOMPARE(sendWheel(spin, notch), 1);
        QCOMPARE(sendWheel(slider, notch), 1);
        QCOMPARE(sendWheel(combo, notch), 1);
        QVERIFY(m_window->activeFocusItem() == focusBefore);
        QCOMPARE(spin->property("value").toInt(), 42);
        QCOMPARE(slider->property("value").toDouble(), sliderBefore);
        QCOMPARE(combo->property("currentIndex").toInt(), 0);
        QCOMPARE(combo->property("seenOnActivate").toInt(), activatedBefore);
    }
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));

    // 2. Inside a scroll view (the app's editor panels): the notch scrolls
    // the view, and still changes nothing.
    QQuickItem* flick = flickableOf(QStringLiteral("probe_wheelScroll"));
    QVERIFY(flick);
    QVERIFY2(flick->property("contentHeight").toReal() > flick->height() + 40,
             "probe_wheelScroll has nothing to scroll");
    QQuickItem* innerCombo = item(QStringLiteral("probe_wheelCombo"));
    QQuickItem* innerSpin = item(QStringLiteral("probe_wheelSpin"));
    QQuickItem* innerSlider = item(QStringLiteral("probe_wheelSlider"));
    QVERIFY(innerCombo && innerSpin && innerSlider);
    const double innerSliderBefore = innerSlider->property("value").toDouble();
    for (QQuickItem* control : { innerCombo, innerSpin, innerSlider }) {
        const QByteArray name = control->objectName().toUtf8();
        QVERIFY2(scrollToTop(QStringLiteral("probe_wheelScroll")), name.constData());
        // The control is in view: the notch lands on it, not beside it.
        const QPointF at = sceneCenter(control);
        const QRectF viewRect = flick->mapRectToScene(QRectF(0, 0, flick->width(), flick->height()));
        QVERIFY2(viewRect.contains(at), name.constData());
        sendWheelAt(at, -120);
        QTRY_VERIFY2(flick->property("contentY").toReal() > 0, name.constData());
        QVERIFY2(m_window->activeFocusItem() == focusBefore, name.constData());
    }
    QCOMPARE(innerCombo->property("currentIndex").toInt(), 0);
    QCOMPARE(innerCombo->property("activations").toInt(), 0);
    QCOMPARE(innerSpin->property("value").toInt(), 10);
    QCOMPARE(innerSlider->property("value").toDouble(), innerSliderBefore);
    QVERIFY(scrollToTop(QStringLiteral("probe_wheelScroll")));
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));

    // 3. A site that asks for the wheel gets it (style default, site wins):
    // one 120-unit notch = one step (SpinBox: stepSize; Slider: stepSize, or
    // 0.1 when it is 0 — the amount increase() moves); ComboBox cycles.
    QQuickItem* siteCombo = item(QStringLiteral("probe_wheelComboSite"));
    QQuickItem* siteSpin = item(QStringLiteral("probe_wheelSpinSite"));
    QQuickItem* siteSlider = item(QStringLiteral("probe_wheelSliderSite"));
    QVERIFY(siteCombo && siteSpin && siteSlider);
    QCOMPARE(siteSpin->property("value").toInt(), 10);
    sendWheel(siteSpin, 120);
    QCOMPARE(siteSpin->property("value").toInt(), 11);
    sendWheel(siteSpin, -120);
    QCOMPARE(siteSpin->property("value").toInt(), 10);
    const double siteSliderBefore = siteSlider->property("value").toDouble();
    sendWheel(siteSlider, 120);
    QVERIFY2(qAbs(siteSlider->property("value").toDouble() - (siteSliderBefore + 0.1)) < 1e-9,
             qPrintable(QString::number(siteSlider->property("value").toDouble())));
    siteSlider->setProperty("value", siteSliderBefore);
    // A combo that opts in must take focus on the wheel too (the recipe in
    // ComboBox.qml, which the probe follows): the notch changes the entry
    // without any click, so a value half-typed in a SpinBox has to be
    // committed BEFORE the combo's onActivated runs — otherwise the handler
    // acts on the old value and the typed one lands on the new target.
    QVERIFY(requireActiveWindow());
    QQuickItem* mapped = item(QStringLiteral("probe_spinMapped"));
    QVERIFY(mapped);
    QCOMPARE(siteCombo->property("focusPolicy").toInt(), int(Qt::WheelFocus));
    m_window->setProperty("mappedBacking", 280);
    settle();
    QCOMPARE(mapped->property("value").toInt(), 280);
    typeInto(mapped, QStringLiteral("4") + QLocale().decimalPoint() + QStringLiteral("5"));
    QCOMPARE(mapped->property("value").toInt(), 280);
    QCOMPARE(siteCombo->property("currentIndex").toInt(), 0);
    QCOMPARE(sendWheel(siteCombo, -120), 1);
    QCOMPARE(siteCombo->property("currentIndex").toInt(), 1);
    QCOMPARE(siteCombo->property("seenOnActivate").toInt(), 45);
    QCOMPARE(mapped->property("value").toInt(), 45);
    siteCombo->setProperty("currentIndex", 0);
    m_window->setProperty("mappedBacking", 200);
    clearFocus();

    // 4. An OPEN combo list still scrolls with the wheel (it is a list view,
    // not the combo), without changing the entry.
    QQuickItem* longCombo = item(QStringLiteral("probe_comboLong"));
    QVERIFY(longCombo);
    QObject* popup = longCombo->property("popup").value<QObject*>();
    QVERIFY(popup);
    const int longIndex = longCombo->property("currentIndex").toInt();
    QMetaObject::invokeMethod(popup, "open");
    QTRY_VERIFY(popup->property("opened").toBool());
    auto* list = qobject_cast<QQuickItem*>(popup->property("contentItem").value<QObject*>());
    QVERIFY(list);
    settle();
    const double listBefore = list->property("contentY").toReal();
    sendWheel(list, -120);
    QTRY_VERIFY(list->property("contentY").toReal() > listBefore);
    QCOMPARE(longCombo->property("currentIndex").toInt(), longIndex);
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));
    moveMouseAway();
    clearFocus();
}

// The decision "the wheel never changes a control" is carried by the style's
// defaults, and a site can override a default: no app file may turn the wheel
// back on (or take focus on the wheel) without being listed here on purpose.
void UiStyleTest::appSitesLeaveTheWheelOff()
{
    // "<File.qml>": a site meant to opt in goes here, with the reason.
    const QSet<QString> allowed = {};
    const QDir appQml(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/../qml"));
    const QStringList files = appQml.entryList({ QStringLiteral("*.qml") }, QDir::Files);
    QVERIFY2(files.size() >= 15, qPrintable(appQml.absolutePath()));
    const QRegularExpression optIn(QStringLiteral("\\bwheelEnabled\\s*:\\s*true\\b|\\bWheelFocus\\b"));
    for (const QString& name : files) {
        QFile f(appQml.filePath(name));
        QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(name));
        const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            const QString code = lines.at(i).section(QStringLiteral("//"), 0, 0);
            if (code.contains(optIn) && !allowed.contains(name))
                QFAIL(qPrintable(QStringLiteral("%1:%2 turns the mouse wheel back on: %3")
                                     .arg(name).arg(i + 1).arg(lines.at(i).trimmed())));
        }
    }
}

// icon.name is drawn by OUR icon set, tinted with the state's text colour
// (or the site's icon.color); IconOnly hides the text.
void UiStyleTest::buttonIconsDrawOurSet()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    moveMouseAway();
    clearFocus();
    const QImage shot = m_window->grabWindow();
    QVERIFY(!shot.isNull());

    struct Case {
        const char* name;
        const char* inkToken;
    };
    for (const Case& c : { Case{ "probe_iconButton", "text" }, Case{ "probe_iconHighlighted", "textOnAccent" },
                           Case{ "probe_iconColorButton", "warn" }, Case{ "probe_iconOnlyButton", "text" },
                           Case{ "probe_toolIconOnly", "text" } }) {
        QQuickItem* button = item(QLatin1String(c.name));
        QVERIFY2(button, c.name);
        QQuickItem* shape = nullptr;
        for (QQuickItem* d : descendants(button))
            if (d->inherits("QQuickShape") && d->isVisible())
                shape = d;
        QVERIFY2(shape, qPrintable(QLatin1String(c.name) + QStringLiteral(": no visible UIcon")));
        QCOMPARE(shape->width(), 16.0);
        const int ink = inkPixels(shot, shape, theme(c.inkToken).value<QColor>());
        QVERIFY2(ink >= 6, qPrintable(QStringLiteral("%1: %2 pixels in %3")
                                          .arg(QLatin1String(c.name)).arg(ink).arg(hex(theme(c.inkToken)))));
        if (QLatin1String(c.inkToken) != QLatin1String("text")) {
            // Tinted with the requested colour, not the default one.
            QVERIFY2(inkPixels(shot, shape, theme("text").value<QColor>()) < 3,
                     qPrintable(QLatin1String(c.name) + QStringLiteral(" carries default-coloured strokes")));
        }
    }

    // IconOnly: the text is not shown, the button is a square.
    QQuickItem* iconOnly = item(QStringLiteral("probe_iconOnlyButton"));
    for (QQuickItem* d : descendants(iconOnly))
        if (d->inherits("QQuickText"))
            QVERIFY2(!d->isVisible(), "IconOnly button shows its text");
    QCOMPARE(iconOnly->width(), iconOnly->height());
}

void UiStyleTest::unknownIconDrawsNothingWarnsOnce()
{
    QQuickItem* button = item(QStringLiteral("probe_unknownIconButton"));
    QVERIFY(button);
    for (QQuickItem* d : descendants(button))
        if (d->inherits("QQuickShape"))
            QVERIFY2(!d->isVisible(), "an unknown icon name drew something");
    // No room reserved for the missing icon.
    QQuickItem* content = qobject_cast<QQuickItem*>(button->property("contentItem").value<QObject*>());
    QVERIFY(content);
    QQuickItem* label = nullptr;
    for (QQuickItem* d : descendants(content))
        if (d->inherits("QQuickText"))
            label = d;
    QVERIFY(label && label->isVisible());
    QCOMPARE(content->implicitWidth(), label->implicitWidth());

    // Exactly one warning, after every look/scheme switch so far re-ran the
    // bindings. It is expected: take it out of the run's warning list.
    const QString needle = QStringLiteral("unknown icon name \"no-such-icon-name\"");
    const qsizetype before = g_warnings.size();
    g_warnings.removeIf([&](const QString& w) { return w.contains(needle); });
    QCOMPARE(before - g_warnings.size(), qsizetype(1));
}

// Qt's IconLabel / IconImage resolve icon.name through the DESKTOP icon
// theme. None of them may exist inside any of our controls.
void UiStyleTest::noDesktopIconMachinery()
{
    int checked = 0;
    QStringList failures;
    for (QQuickItem* control : descendants(m_window->contentItem())) {
        if (!control->property("unabaraStyled").toBool())
            continue;
        ++checked;
        for (QQuickItem* d : descendants(control)) {
            const char* cls = d->metaObject()->className();
            if (d->inherits("QQuickImage") || QByteArray(cls).contains("IconLabel")
                || QByteArray(cls).contains("IconImage"))
                failures << control->objectName() + QLatin1Char('/') + QLatin1String(cls);
        }
    }
    QVERIFY(checked > 30);
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
}

void UiStyleTest::labelSiteColorWins()
{
    QCOMPARE(colorOf(QStringLiteral("probe_labelColored")), hex(theme("bad")));
    QVERIFY(colorOf(QStringLiteral("probe_labelColored")) != hex(theme("text")));
}

void UiStyleTest::rowShareHeightAndBaseline_data()
{
    liveSwitch_data();
}

// Button, TextField, ComboBox and SpinBox side by side: one height, one
// text baseline — also in the Unabara look, where the SpinBox is set in the
// number face (different metrics from the body face).
void UiStyleTest::rowShareHeightAndBaseline()
{
    QFETCH(QString, look);
    QFETCH(QString, scheme);
    setLookAndScheme(look, scheme);
    QList<QQuickItem*> row;
    for (const char* name : { "probe_rowButton", "probe_rowField", "probe_rowCombo", "probe_rowSpin" }) {
        QQuickItem* it = item(QLatin1String(name));
        QVERIFY2(it, name);
        row << it;
    }
    for (QQuickItem* it : row)
        QVERIFY2(it->height() == 28.0, qPrintable(it->objectName() + QStringLiteral(" height ")
                                                   + QString::number(it->height())));
    const auto baseline = [](QQuickItem* it) { return it->mapToScene(QPointF(0, it->baselineOffset())).y(); };
    const double ref = baseline(row.constFirst());
    QStringList report;
    for (QQuickItem* it : row)
        report << QStringLiteral("%1 %2").arg(it->objectName()).arg(baseline(it) - row.constFirst()->y());
    for (QQuickItem* it : row)
        QVERIFY2(qAbs(baseline(it) - ref) < 0.01, qPrintable(report.join(QStringLiteral(", "))));
    // A baseline inside the control, not 0 (a composite contentItem without
    // a baselineOffset would report the top edge).
    QVERIFY(row.constFirst()->baselineOffset() > 10);
}

void UiStyleTest::unknownIdsFallBack()
{
    // A stored id this build does not know (e.g. a look from a newer one)
    // must render as the default, never break bindings.
    setLookAndScheme(QStringLiteral("instrument"), QStringLiteral("dark"));
    QCOMPARE(theme("lookId").toString(), QStringLiteral("unabara"));
    QCOMPARE(hex(m_window->property("color")), QLatin1String(expectedFor(QStringLiteral("unabara"),
                                                                         QStringLiteral("dark")).bg));
    QCOMPARE(resolvedFamily(QStringLiteral("probe_headFont")), QStringLiteral("Orbitron"));

    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("sepia"));
    QCOMPARE(theme("schemeId").toString(), QStringLiteral("system"));

    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("system"));
}

void UiStyleTest::systemSchemeFollowsOs()
{
    // Unknown (offscreen, Xvfb without a platform theme) counts as dark.
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("system"));
    const Qt::ColorScheme os = QGuiApplication::styleHints()->colorScheme();
    QCOMPARE(theme("dark").toBool(), os != Qt::ColorScheme::Light);
    QCOMPARE(hex(m_window->property("color")),
             QLatin1String(expectedFor(QStringLiteral("unabara"),
                                       os == Qt::ColorScheme::Light ? QStringLiteral("light")
                                                                    : QStringLiteral("dark")).bg));
    // An explicit choice overrides the OS either way.
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("light"));
    QCOMPARE(theme("dark").toBool(), false);
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QCOMPARE(theme("dark").toBool(), true);
}

void UiStyleTest::iconsDrawTinted()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QObject* icons = m_engine->singletonInstance<QObject*>("UnabaraTheme", "Icons");
    QVERIFY(icons);
    const QVariantMap paths = icons->property("paths").toMap();

    // The 13 freedesktop names the app requests through icon.name, plus
    // the control glyphs later chunks draw.
    const QStringList required = {
        QStringLiteral("document-open"), QStringLiteral("document-save"), QStringLiteral("edit-undo"),
        QStringLiteral("edit-redo"),     QStringLiteral("zoom-in"),       QStringLiteral("zoom-out"),
        QStringLiteral("zoom-original"), QStringLiteral("go-first"),      QStringLiteral("go-previous"),
        QStringLiteral("go-next"),       QStringLiteral("go-last"),       QStringLiteral("help-about"),
        QStringLiteral("window-close"),  QStringLiteral("check"),         QStringLiteral("chevron-down"),
        QStringLiteral("chevron-right"), QStringLiteral("chevron-up"),    QStringLiteral("plus"),
        QStringLiteral("close"),         QStringLiteral("play"),          QStringLiteral("pause"),
        QStringLiteral("warning"),
    };
    for (const QString& name : required)
        QVERIFY2(paths.contains(name), qPrintable(QStringLiteral("missing icon: ") + name));

    const QImage shot = m_window->grabWindow();
    QVERIFY(!shot.isNull());
    const QColor ink = theme("text").value<QColor>();
    const QColor ground = theme("bg").value<QColor>();
    const double axis[3] = { double(ink.red() - ground.red()), double(ink.green() - ground.green()),
                             double(ink.blue() - ground.blue()) };
    const double axisLen2 = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    QVERIFY(axisLen2 > 100 * 100);
    for (auto it = paths.cbegin(); it != paths.cend(); ++it) {
        auto* item = qobject_cast<QQuickItem*>(find(QStringLiteral("icon_") + it.key()));
        QVERIFY2(item, qPrintable(QStringLiteral("no icon_") + it.key() + QStringLiteral(" in the gallery")));
        const QRect r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()))
                            .toAlignedRect()
                            .intersected(shot.rect());
        QVERIFY2(r.width() >= 16 && r.height() >= 16,
                 qPrintable(QStringLiteral("%1 not fully on screen: %2x%3 at %4,%5")
                                .arg(it.key()).arg(r.width()).arg(r.height()).arg(r.x()).arg(r.y())));
        // Each pixel as a blend between ground (t = 0) and ink (t = 1);
        // `off` = how far it strays from that line. Antialiased strokes give
        // intermediate t, but a tinted icon stays ON the line.
        int strokes = 0;
        int groundPx = 0;
        int offTint = 0;
        for (int y = r.top(); y <= r.bottom(); ++y) {
            for (int x = r.left(); x <= r.right(); ++x) {
                const QColor c = shot.pixelColor(x, y);
                const double d[3] = { double(c.red() - ground.red()), double(c.green() - ground.green()),
                                      double(c.blue() - ground.blue()) };
                const double t = (d[0] * axis[0] + d[1] * axis[1] + d[2] * axis[2]) / axisLen2;
                double off2 = 0;
                for (int k = 0; k < 3; ++k)
                    off2 += (d[k] - t * axis[k]) * (d[k] - t * axis[k]);
                if (t >= 0.6)
                    ++strokes;
                else if (t <= 0.05)
                    ++groundPx;
                if (off2 > 24.0 * 24.0)
                    ++offTint;
            }
        }
        // Drawn, tinted with the requested colour, and a line drawing.
        QVERIFY2(strokes >= 6, qPrintable(QStringLiteral("%1: %2 stroke pixels").arg(it.key()).arg(strokes)));
        QVERIFY2(offTint == 0, qPrintable(QStringLiteral("%1: %2 pixels off the ground-ink line")
                                              .arg(it.key()).arg(offTint)));
        QVERIFY2(groundPx > r.width() * r.height() / 3,
                 qPrintable(QStringLiteral("%1: only %2 ground pixels").arg(it.key()).arg(groundPx)));
    }

    // Outside a layout the icon is still size x size (Shape would otherwise
    // shrink it to its path bounds and a centred glyph would sit off-centre).
    auto* plain = qobject_cast<QQuickItem*>(find(QStringLiteral("probe_iconPlain")));
    auto* box = qobject_cast<QQuickItem*>(find(QStringLiteral("probe_iconBox")));
    QVERIFY(plain && box);
    QCOMPARE(plain->width(), 16.0);
    QCOMPARE(plain->height(), 16.0);
    QCOMPARE(plain->x(), (box->width() - 16.0) / 2);
    QCOMPARE(plain->y(), (box->height() - 16.0) / 2);
}

void UiStyleTest::styleFileListsAgree()
{
    const QDir styleRoot(QStringLiteral(STYLE_SOURCE_DIR));
    const QHash<QString, QString> appQrc = readQrc(QStringLiteral(RESOURCES_QRC));
    const QHash<QString, QString> galleryQrc = readQrc(QStringLiteral(GALLERY_QRC));
    QVERIFY2(!appQrc.isEmpty(), RESOURCES_QRC);
    QVERIFY2(!galleryQrc.isEmpty(), GALLERY_QRC);

    // The strict lint settings for the style directories. Unlike every other
    // new file, its absence breaks nothing visibly: the CI lint command for
    // src/ui/style would still pass, under the repo-root ini's waivers.
    QVERIFY2(QFileInfo::exists(styleRoot.filePath(QStringLiteral(".qmllint.ini"))),
             "src/ui/style/.qmllint.ini is missing: the style would be linted with the app's waivers");

    QStringList failures;
    for (const QString& module : { QStringLiteral("UnabaraStyle"), QStringLiteral("UnabaraTheme") }) {
        const QDir dir(styleRoot.filePath(module));
        const QString qmldirPath = dir.filePath(QStringLiteral("qmldir"));
        QVERIFY2(QFileInfo::exists(qmldirPath), qPrintable(qmldirPath));
        const QSet<QString> declared = qmldirFiles(qmldirPath);
        const QStringList qmlFiles = dir.entryList({ QStringLiteral("*.qml") }, QDir::Files, QDir::Name);
        QVERIFY2(!qmlFiles.isEmpty(), qPrintable(dir.path()));

        QStringList served = qmlFiles;
        served << QStringLiteral("qmldir");
        for (const QString& file : served) {
            const QString alias = module + QLatin1Char('/') + file;
            const QString source = QDir::cleanPath(dir.absoluteFilePath(file));
            if (file != QLatin1String("qmldir") && !declared.contains(file))
                failures << alias + QStringLiteral(" is not declared in its qmldir (silent Basic fallback)");
            for (const auto& [name, qrc] : { std::pair{ QStringLiteral("resources.qrc"), &appQrc },
                                             std::pair{ QStringLiteral("ui_gallery.qrc"), &galleryQrc } }) {
                if (!qrc->contains(alias))
                    failures << alias + QStringLiteral(" is not served by ") + name;
                else if (QFileInfo(qrc->value(alias)).canonicalFilePath() != QFileInfo(source).canonicalFilePath())
                    failures << alias + QStringLiteral(" in ") + name + QStringLiteral(" points at ")
                                    + qrc->value(alias);
            }
            // And it is really compiled into this binary, where the engine looks.
            if (!QFile::exists(QStringLiteral(":/") + alias))
                failures << QStringLiteral(":/") + alias + QStringLiteral(" missing at runtime");
        }
        // Nothing stale the other way round.
        for (const QString& file : declared)
            if (!qmlFiles.contains(file))
                failures << module + QStringLiteral("/qmldir declares missing file ") + file;
        for (const auto* qrc : { &appQrc, &galleryQrc })
            for (auto it = qrc->cbegin(); it != qrc->cend(); ++it)
                if (it.key().startsWith(module + QLatin1Char('/'))
                    && !served.contains(it.key().mid(module.size() + 1)))
                    failures << QStringLiteral("a .qrc serves stale ") + it.key();
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("\n"))));
}

void UiStyleTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(UiStyleTest)
#include "ui_style_test.moc"
