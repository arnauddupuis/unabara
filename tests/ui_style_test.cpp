// ui_style_test — Unabara's own Qt Quick Controls style (UnabaraStyle) and
// theme (UnabaraTheme), driven through the control gallery
// (tests/ui_gallery/Gallery.qml, loaded exactly as ui_gallery loads it).
//
// What it proves:
//   1. our style is the one in use, and a wrong style name fails loudly
//      (child process: the style is process-wide, set once);
//   2. every control type the app uses comes from OUR style: each gallery
//      `ratchet_<Type>` instance carries the `unabaraStyled` marker (the
//      ratchet list kNotYetStyled is empty since chunk 3 and must stay so),
//      the defaults our own files create (dialog footers and their buttons,
//      the shared attached ToolTip, menu rows) carry it too, and a source
//      scan proves every Qt Quick Controls type named in the app's QML has
//      a control file — a newly used type fails instead of silently
//      falling back to Basic;
//   3. all 6 look x scheme combinations switch LIVE: window / text /
//      accent colours against literal values kept here (independent of
//      Theme.qml), the 8 palette.* roles the app reads, our controls'
//      tokens and font roles resolving to the bundled families, fixed bar
//      and box heights that a look switch does not move, open popups
//      re-colouring, unknown ids falling back;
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
//      SpinBox;
//   8. the structural controls (chunk 3): tabs (no wheel switching, packed
//      content-width tabs that never shift on selection, click commits a
//      typed value first), toolbars, scroll views with OUR bars and a
//      reserved lane that still scrolls on the wheel, the split handle's
//      grab zone, progress / busy geometry and animations that stop when
//      not needed; and the style's own rules checked at the source;
//   9. the popup family (chunk 3): dialogs centred in the window unless the
//      site places them, the heading role on a fixed-height title strip,
//      OUR buttons in dialog footers (a click on OK commits a half-typed
//      SpinBox before onAccepted), the modal scrim, menus (row looks,
//      keyboard, focus taken on open), and attached tooltips (ours, themed
//      live, width cap, above their item, never moving focus).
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
#include <QLibraryInfo>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QSignalSpy>
#include <QStyleHints>
#include <QWheelEvent>
#include <QWindow>
#include <QXmlStreamReader>
#include <QtTest>

#ifdef UNABARA_TEST_HAS_QPA
#include <qpa/qwindowsysteminterface.h>
#endif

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

// Types still drawn by the Basic fallback. EMPTY since chunk 3: every type
// the app uses has its control file, and the ratchet slot asserts the list
// stays empty. A type the app starts using must get its file in the same
// change (everyUsedControlTypeHasAFile fails otherwise), never an entry here.
const QStringList kNotYetStyled = {};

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

// Two event-loop passes 30 ms apart. Anything that needs MORE than that
// (a relayout after a look switch, a popup following a window resize, a
// hover reaching a list row) waits on its own condition with QTRY — a
// longer fixed wait only hides which check depends on timing.
void settle()
{
    for (int i = 0; i < 2; ++i) {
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
    // The timeline's time readout (chunk 4): size, weight, and whether it
    // is drawn in the accent (else in text).
    int clockPx;
    int clockWeight;
    bool clockAccent;
    // Chunk 5: heading-role sizes of a sidebar title and of a section
    // title, whether a section title is drawn in the accent (else in
    // text), and the size of the numbers in a field.
    int titlePx;
    int sectionPx;
    bool sectionAccent;
    int numPx;
};

Expect expectedFor(const QString& look, const QString& scheme)
{
    const bool dark = scheme == QLatin1String("dark");
    if (look == QLatin1String("neutral"))
        return dark ? Expect{ "#1f2124", "#e3e5e8", "#7fb2dc", "#10161b", "DejaVu Sans", "DejaVu Sans", false,
                              13, 700, false, 13, 12, false, 13 }
                    : Expect{ "#eef0f1", "#1d2024", "#2b6a99", "#ffffff", "DejaVu Sans", "DejaVu Sans", false,
                              13, 700, false, 13, 12, false, 13 };
    const bool brandType = look == QLatin1String("unabara");
    const char* head = brandType ? "Orbitron" : "DejaVu Sans";
    const char* num = brandType ? "Share Tech Mono" : "DejaVu Sans";
    const int clockPx = brandType ? 16 : 13;
    const int clockWeight = brandType ? 400 : 700;
    const int titlePx = brandType ? 12 : 13;
    const int sectionPx = brandType ? 11 : 12;
    const int numPx = brandType ? 14 : 13;
    return dark ? Expect{ "#071c2c", "#e6f1f9", "#3498db", "#04141f", head, num, brandType,
                          clockPx, clockWeight, brandType, titlePx, sectionPx, brandType, numPx }
                : Expect{ "#e6f1f9", "#0a2f4b", "#1b6aa3", "#ffffff", head, num, brandType,
                          clockPx, clockWeight, brandType, titlePx, sectionPx, brandType, numPx };
}

// All palette tokens as literals (the first twelve from the approved
// mockups, the control-state five added with the chunk-2 controls, the two
// popup scrims added with chunk 3, the timeline chart's area fill added with
// chunk 4; tint, the scrims and chartFill are translucent, alpha included),
// so a wrong hex in Theme.qml's own table fails instead of agreeing with
// itself.
constexpr int kPaletteTokenCount = 21;
const char* const kPaletteTokenNames[kPaletteTokenCount] = {
    "bg", "panel", "sunken", "canvas", "ctl", "ctlBorder", "border", "text", "dim", "off", "accent",
    "textOnAccent", "ctlHover", "ctlPressed", "accentHover", "accentPressed", "tint", "scrim", "scrimModeless",
    "chartFill", "veil"
};

QHash<QString, QString> expectedPalette(const QString& look, const QString& scheme)
{
    static const char* const neutralDark[kPaletteTokenCount] = {
        "#1f2124", "#26282c", "#17181b", "#131416", "#33363b", "#6d7177", "#3a3d42", "#e3e5e8", "#a0a5ac",
        "#62666d", "#7fb2dc", "#10161b", "#3c4046", "#2a2d31", "#92bfe3", "#6a9cc6", "#297fb2dc", "#80000000", "#1f000000",
        "#477fb2dc", "#e617181b" };
    static const char* const neutralLight[kPaletteTokenCount] = {
        "#eef0f1", "#f9fafa", "#ffffff", "#c9cdd1", "#ffffff", "#868b90", "#d4d8dc", "#1d2024", "#596069",
        "#a6abb1", "#2b6a99", "#ffffff", "#e8eaec", "#d8dbdd", "#357ab0", "#22577e", "#1f2b6a99", "#80000000", "#1f000000",
        "#382b6a99", "#e6ffffff" };
    static const char* const blueDark[kPaletteTokenCount] = {
        "#071c2c", "#0b2942", "#04141f", "#031019", "#103654", "#3d769c", "#14405f", "#e6f1f9", "#8fb8d6",
        "#47708c", "#3498db", "#04141f", "#154268", "#0c2b44", "#4aa5e2", "#2b83be", "#2e3498db", "#80000000", "#1f000000",
        "#4c3498db", "#e604141f" };
    static const char* const blueLight[kPaletteTokenCount] = {
        "#e6f1f9", "#f6fafd", "#ffffff", "#b9cedd", "#ffffff", "#6a8ea9", "#c3dbea", "#0a2f4b", "#3c6c8d",
        "#9db6c7", "#1b6aa3", "#ffffff", "#e2ebf2", "#cddde9", "#2279ba", "#155685", "#1f1b6aa3", "#80000000", "#1f000000",
        "#3d1b6aa3", "#e6ffffff" };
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
    void tokensMeetTheContrastTargets();
    void openPopupsFollowSwitch();

    // Chunk 2: the everyday controls.
    void comboHighlightedRowReadable_data();
    void comboHighlightedRowReadable();
    void hoverAndPressStates();
    void focusRingOnEveryControl();
    void onlyADialogsAcceptButtonShowsTheStrongFocusRing();
    void keyboardFocusShowsInsideAnAccentFill();
    void focusedFieldsHaveATwoPixelEdge();
    void spinBoxKeyboardCommits();
    void spinBoxDefaultsAndSiteOverrides();
    void spinBoxClampsATypedNumber();
    void wheelScrollsNeverSteps();
    void appSitesLeaveTheWheelOff();
    void mainTabsAreContentWidth();
    void scrollLaneStopsWhereTheViewStops();
    void menuWidthWholePixelsVisibleRowsOnly();
    void narrowDialogKeepsItsButtonsInside();
    void verticalSplitHandle();
    void buttonIconsDrawOurSet();
    void unknownIconDrawsNothingWarnsOnce();
    void noDesktopIconMachinery();
    void labelSiteColorWins();
    void rowShareHeightAndBaseline_data();
    void rowShareHeightAndBaseline();

    // Chunk 3: the structural controls (bars, containers, progress).
    void tabsAndToolBars();
    void scrollBarsAndViews();
    void splitHandleStates();
    void progressAndBusy();
    // Chunk 3: the popup family.
    void nestedDefaultsAreOurs();
    void attachedToolTips();
    void menuRowsKeysAndFocus();
    void dialogsCentreAndCommit();
    void dialogReturnPressesTheAcceptButton();
    void dialogOpensWithItsAcceptButtonFocused();
    void dialogWithoutAKeyboardDefaultPressesNothing();
    void readOnlyFieldShowsTheStartOfItsText();
    void buttonLabelComesBackAfterIconOnly();
    void everyUsedControlTypeHasAFile();
    void styleSourcesFollowTheRules();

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
    // Chunk 3's colours, fonts and fixed geometry, for one look x scheme
    // (called by liveSwitch). Heights must not move between looks: the
    // first combination's are kept in m_heights and compared after.
    void checkBarsAndContainers(const QString& look, const QString& scheme);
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
    // A throw-away scene for one slot (shapes the gallery page has no room
    // for): `qml` is a complete document whose root is an Item; it is shown
    // on top of the page, under the active style. The caller deletes it.
    QQuickItem* makeProbe(const QByteArray& qml);
    // Pixels of `shot` inside `it`'s scene rect within `tolerance` (RGB
    // distance) of `ink`.
    int inkPixels(const QImage& shot, QQuickItem* it, const QColor& ink, int tolerance = 40) const;

    QQmlApplicationEngine* m_engine = nullptr;
    QQuickWindow* m_window = nullptr;
    QObject* m_theme = nullptr;
    QHash<QString, qreal> m_heights;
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
static QObject* returnedObject(QObject* target, const char* method);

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
    // The window itself is one of our control files.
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
    // The style is complete: nothing may fall back to Basic again.
    QVERIFY2(kNotYetStyled.isEmpty(), qPrintable(kNotYetStyled.join(QStringLiteral(", "))));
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
    // The focus halo is translucent by design (the mockups' translucent accent),
    // and so are the two scrims (black: the same in every look and scheme).
    QVERIFY(theme("tint").value<QColor>().alpha() < 255);
    QCOMPARE(hexWithAlpha(theme("scrim")), QStringLiteral("#80000000"));
    QCOMPARE(hexWithAlpha(theme("scrimModeless")), QStringLiteral("#1f000000"));
    // The edit chrome's dark second tone (over template art and footage):
    // one value everywhere, black at 60 % (chunk 8: >= 3:1 over white, the
    // light canvases and the video chrome's #ff3030).
    QCOMPARE(hexWithAlpha(theme("chromeShade")), QStringLiteral("#99000000"));
    // Disabled controls stay dimmed after every switch too.
    checkDisabledControls(look + QLatin1Char('-') + scheme);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(hex(theme("textOnAccent")), QLatin1String(e.textOnAccent));
    const bool dark = scheme == QLatin1String("dark");
    // The Cells list's override badges (custom font / colour / shadow):
    // the canvas dots' cyan / magenta / orange in dark, darker shades of
    // them in light (chunk 8: >= 3:1 on the panel and its rows).
    QCOMPARE(hex(theme("badgeFont")), dark ? QStringLiteral("#00ffff") : QStringLiteral("#008b8b"));
    QCOMPARE(hex(theme("badgeColor")), dark ? QStringLiteral("#ff00ff") : QStringLiteral("#d000d0"));
    QCOMPARE(hex(theme("badgeShadow")), dark ? QStringLiteral("#ffa500") : QStringLiteral("#b07000"));
    const QHash<QString, QString> meaning = {
        { QStringLiteral("video"), QStringLiteral("#ff8c00") },
        { QStringLiteral("warn"), QStringLiteral("#e0a030") },
        { QStringLiteral("ok"), QStringLiteral("#3cb371") },
        { QStringLiteral("bad"), QStringLiteral("#e05050") },
        { QStringLiteral("brand"), QStringLiteral("#3498db") },
        { QStringLiteral("warnText"), dark ? QStringLiteral("#e0a030") : QStringLiteral("#8a5a00") },
        { QStringLiteral("okText"), dark ? QStringLiteral("#3cb371") : QStringLiteral("#1c7a48") },
        { QStringLiteral("badText"), dark ? QStringLiteral("#e05050") : QStringLiteral("#c03030") },
        { QStringLiteral("videoText"), dark ? QStringLiteral("#ff8c00") : QStringLiteral("#a85400") },
        { QStringLiteral("tabOn"), look == QLatin1String("neutral") ? QLatin1String(e.text)
                                                                     : QLatin1String(e.accent) },
        { QStringLiteral("clockColor"), e.clockAccent ? QLatin1String(e.accent) : QLatin1String(e.text) },
        { QStringLiteral("sectionHead"), e.sectionAccent ? QLatin1String(e.accent) : QLatin1String(e.text) },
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
    // The structural controls (chunk 3) draw from Theme too.
    checkBarsAndContainers(look, scheme);
    if (QTest::currentTestFailed())
        return;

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
    // The timeline clock's type roles (chunk 4), against literals.
    QCOMPARE(theme("clockPx").toInt(), e.clockPx);
    QCOMPARE(theme("clockWeight").toInt(), e.clockWeight);
    // Chunk 5's type roles, against literals; and the SpinBox draws its
    // numbers at numPx, in the number face.
    QCOMPARE(theme("titlePx").toInt(), e.titlePx);
    QCOMPARE(theme("sectionPx").toInt(), e.sectionPx);
    QCOMPARE(theme("numPx").toInt(), e.numPx);
    QObject* spin = find(QStringLiteral("ratchet_SpinBox"));
    QVERIFY(spin);
    QCOMPARE(spin->property("font").value<QFont>().pixelSize(), e.numPx);
    QCOMPARE(resolvedFamily(QStringLiteral("ratchet_SpinBox")), QLatin1String(e.numFamily));
    QCOMPARE(propertyAt(spin, { "contentItem" }, "font").value<QFont>().pixelSize(), e.numPx);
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
        QObject* bg = p->property("background").value<QObject*>();
        return bg ? hex(bg->property("color")) : QStringLiteral("<no background>");
    };
    // Every popup of the family opens as an item of THIS window (never a
    // native menu or a separate window, on any OS): the style pins it.
    for (QObject* p : { dialog, menu, tip })
        QVERIFY2(p->property("popupType").toInt() == 0, qPrintable(p->objectName()));
    QObject* separator = find(QStringLiteral("ratchet_MenuSeparator"));
    QObject* row = find(QStringLiteral("ratchet_MenuItem"));
    QVERIFY(separator && row);
    // The dialog's site position (parent: popupStage + x / y) wins over the
    // style's centring.
    {
        auto* stage = qobject_cast<QQuickItem*>(dialog->property("parent").value<QObject*>());
        auto* dlgBg = qobject_cast<QQuickItem*>(dialog->property("background").value<QObject*>());
        QVERIFY(stage && dlgBg);
        QCOMPARE(dialog->property("x").toReal(), 12.0);
        const QRectF stageRect = stage->mapRectToScene(QRectF(0, 0, stage->width(), stage->height()));
        const QRectF dlgRect = dlgBg->mapRectToScene(QRectF(0, 0, dlgBg->width(), dlgBg->height()));
        QVERIFY2(stageRect.contains(dlgRect), "the gallery dialog left its stage");
    }
    QSet<QString> seenDialogBg;
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const Expect e = expectedFor(c.look, c.scheme);
        const QString id = c.look + QLatin1Char('-') + c.scheme + QStringLiteral(": ");
        // The whole popup family is the panel surface with a control edge.
        for (QObject* p : { dialog, menu, popup, tip, comboPopup }) {
            QVERIFY2(bgOf(p) == hex(theme("panel")), qPrintable(id + p->objectName() + QLatin1Char(' ') + bgOf(p)));
            QVERIFY2(hex(propertyAt(p, { "background", "border" }, "color")) == hex(theme("ctlBorder")),
                     qPrintable(id + p->objectName()));
        }
        QCOMPARE(hex(tip->property("contentItem").value<QObject*>()->property("color")), QLatin1String(e.text));
        QCOMPARE(colorOf(QStringLiteral("probe_dialogLabel")), QLatin1String(e.text));
        QCOMPARE(colorOf(QStringLiteral("ratchet_MenuSeparator"), "contentItem"), hex(theme("border")));
        QCOMPARE(hex(propertyAt(row, { "contentItem", "@text" }, "color")), QLatin1String(e.text));
        // The dialog title: heading role on the title only, a fixed 42 px
        // strip (Orbitron and DejaVu differ in line height: a look switch
        // must not move the dialog's content).
        const QFont title = propertyAt(dialog, { "header", "@text" }, "font").value<QFont>();
        QVERIFY2(QFontInfo(title).family() == QLatin1String(e.headFamily), qPrintable(id + QFontInfo(title).family()));
        QCOMPARE(title.capitalization() == QFont::AllUppercase, e.headCaps);
        QCOMPARE(hex(propertyAt(dialog, { "header", "@text" }, "color")), QLatin1String(e.text));
        QCOMPARE(QFontInfo(dialog->property("font").value<QFont>()).family(), QStringLiteral("DejaVu Sans"));
        QCOMPARE(propertyAt(dialog, { "header" }, "height").toReal(), 42.0);
        QCOMPARE(dialog->property("implicitHeaderHeight").toReal(), 42.0);
        QCOMPARE(hex(propertyAt(dialog, { "header", "#rule" }, "color")), hex(theme("border")));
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
// descends to the item that draws the text (see drawnText), and "#name" to
// the descendant item with that objectName (the named parts of a style
// file: a ProgressBar's "fill", a TabButton's "underline", ...).
static QVariant propertyAt(QObject* o, std::initializer_list<const char*> path, const char* prop)
{
    for (const char* step : path) {
        if (!o)
            return {};
        if (qstrcmp(step, "@text") == 0)
            o = drawnText(o);
        else if (step[0] == '#')
            o = findItem(qobject_cast<QQuickItem*>(o), QLatin1String(step + 1));
        else
            o = o->property(step).value<QObject*>();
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

// The contrast pass of 2026-12-11 (chunk 8), as numbers that must hold in
// the four palettes — a token moved later has to keep them:
//  - ctlBorder, the edge that alone shows a field, a box, a slider track
//    or a resting scroll thumb: 3:1 against the two grounds controls sit
//    on (panel, bg);
//  - a hover ground: 1.15:1 against the resting ground of a button (ctl)
//    and of a flat tool button or a list row (panel); the pressed ground
//    the same step from the hover one;
//  - text on the accent fill, at rest, under the mouse and pressed: 4.5:1;
//    body and dim text on the panel, the window and a field: 4.5:1.
void UiStyleTest::tokensMeetTheContrastTargets()
{
    // `ground` may be "a|b": b composited over a (a translucent token over
    // an opaque one, as a selected row's tint over the panel).
    struct Pair { const char* fg; const char* ground; double target; };
    static const Pair pairs[] = {
        { "ctlBorder", "panel", 3.0 },         { "ctlBorder", "bg", 3.0 },
        { "ctlHover", "ctl", 1.15 },           { "ctlHover", "panel", 1.15 },
        { "ctlPressed", "ctlHover", 1.15 },
        { "textOnAccent", "accent", 4.5 },     { "textOnAccent", "accentHover", 4.5 },
        { "textOnAccent", "accentPressed", 4.5 },
        { "text", "panel", 4.5 },              { "text", "bg", 4.5 },          { "text", "sunken", 4.5 },
        { "text", "ctl", 4.5 },                { "text", "ctlHover", 4.5 },    { "text", "ctlPressed", 4.5 },
        { "dim", "panel", 4.5 },               { "dim", "bg", 4.5 },           { "dim", "sunken", 4.5 },
        // The Cells list's override badges: on the panel, a hovered row
        // and a selected row (tint over the panel).
        { "badgeFont", "panel", 3.0 },  { "badgeFont", "ctlHover", 3.0 },  { "badgeFont", "panel|tint", 3.0 },
        { "badgeColor", "panel", 3.0 }, { "badgeColor", "ctlHover", 3.0 }, { "badgeColor", "panel|tint", 3.0 },
        { "badgeShadow", "panel", 3.0 }, { "badgeShadow", "ctlHover", 3.0 }, { "badgeShadow", "panel|tint", 3.0 },
        // The timeline cursor (bad) and its 1 px edges (the chart's
        // ground, sunken): the pair reads over any zone under the cursor.
        { "bad", "sunken", 3.0 },
    };
    const auto colourOf = [&](const char* expr) {
        const QStringList parts = QString::fromLatin1(expr).split(QLatin1Char('|'));
        QColor out = theme(parts.first().toLatin1().constData()).value<QColor>();
        for (int i = 1; i < parts.size(); ++i) {
            const QColor top = theme(parts.at(i).toLatin1().constData()).value<QColor>();
            const double a = top.alphaF();
            out = QColor::fromRgbF(top.redF() * a + out.redF() * (1 - a), top.greenF() * a + out.greenF() * (1 - a),
                                   top.blueF() * a + out.blueF() * (1 - a));
        }
        return out;
    };
    QStringList failures;
    for (const char* look : { "neutral", "unabara" }) {
        for (const char* scheme : { "light", "dark" }) {
            setLookAndScheme(QLatin1String(look), QLatin1String(scheme));
            for (const Pair& p : pairs) {
                if (!theme(p.fg).isValid()) {
                    failures << QStringLiteral("no token %1").arg(QLatin1String(p.fg));
                    continue;
                }
                const double ratio = contrast(theme(p.fg).value<QColor>(), colourOf(p.ground));
                if (ratio < p.target)
                    failures << QStringLiteral("%1 %2: %3 on %4 is %5:1, under %6")
                                    .arg(QLatin1String(look), QLatin1String(scheme), QLatin1String(p.fg), QLatin1String(p.ground))
                                    .arg(ratio, 0, 'f', 2).arg(p.target);
            }
        }
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("; "))));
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
    // forceActiveFocus() on the root alone is not enough: the root is a
    // focus scope, and a scope hands active focus straight back to the item
    // focused inside it (a SpinBox field left focused kept its blinking
    // cursor, and a later window grab saw it move).
    QQuickItem* root = m_window->contentItem();
    for (int guard = 0; guard < 32; ++guard) {
        QQuickItem* focused = m_window->activeFocusItem();
        if (!focused || focused == root)
            break;
        focused->setFocus(false);
    }
    root->forceActiveFocus();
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

QQuickItem* UiStyleTest::makeProbe(const QByteArray& qml)
{
    QQmlComponent component(m_engine);
    component.setData(qml, QUrl(QStringLiteral("qrc:/inline_probe.qml")));
    QObject* object = component.create();
    auto* probe = qobject_cast<QQuickItem*>(object);
    if (!probe) {
        qWarning().noquote() << "inline probe:" << component.errorString();
        delete object;
        return nullptr;
    }
    probe->setParentItem(m_window->contentItem());
    probe->setZ(1000);
    settle();
    return probe;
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
        { "probe_disabledTabButton", { "contentItem", "@text" }, "off", "ratchet_TabButton" },
        { "probe_disabledGroupBox", { "label" }, "off", "ratchet_GroupBox" },
        { "probe_disabledProgressBar", { "#fill" }, "off", "ratchet_ProgressBar" },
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
        // Chunk 3. A tab changes its text colour only (no fill); the thumb
        // is the scroll bar's contentItem.
        { "probe_tabOff", { "contentItem", "@text" }, "dim", "text", "text" },
        { "ratchet_ScrollBar", { "contentItem" }, "ctlBorder", "dim", "accent" },
    };
    moveMouseAway(); // each case ends with one
    for (const Case& c : cases) {
        QQuickItem* it = item(QLatin1String(c.name));
        QVERIFY2(it, c.name);
        QQuickItem* target = it;
        if (QLatin1String(c.name) == QLatin1String("ratchet_Slider"))
            target = qobject_cast<QQuickItem*>(it->property("handle").value<QObject*>());
        else if (QLatin1String(c.name) == QLatin1String("ratchet_ScrollBar"))
            target = qobject_cast<QQuickItem*>(it->property("contentItem").value<QObject*>());
        QVERIFY(target);
        const QPoint at = sceneCenter(target).toPoint();
        const QVariant sliderValue = it->property("value");
        const QVariant checked = it->property("checked");
        const QVariant position = it->property("position");
        const bool isTab = it->inherits("QQuickTabButton");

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
        if (isTab) // the click selected it: give the selection back
            find(QStringLiteral("ratchet_TabBar"))->setProperty("currentIndex", 0);
        else if (checked.isValid())
            it->setProperty("checked", checked);
        if (sliderValue.isValid())
            it->setProperty("value", sliderValue);
        if (position.isValid())
            it->setProperty("position", position);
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
                              "ratchet_ComboBox", "ratchet_Slider", "ratchet_TextField", "ratchet_SpinBox",
                              "ratchet_TabButton" }) {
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

// The STRONG focus ring — the opaque accent, 2 px wide, standing 2 px
// clear of the button so the ground shows between them — is the mark of ONE
// button: a dialog's accept button (the Accept / Yes one of a footer box),
// in all six looks x schemes; it stands out from the panels a dialog sits
// on (>= 3:1). Every other button keeps the halo hugging it
// (focusRingOnEveryControl checks its colour): a plain one, the other
// buttons of a footer, and an accent-filled button that is NOT a dialog's
// accept button — highlighted or checked in a panel (tab 0's alignment
// buttons, where the strong ring ran into the neighbours), or highlighted
// in a dialog's content. (Owner's decision of 2026-12-08; pass L of chunk 7
// had the strong ring on every accent-filled button.)
void UiStyleTest::onlyADialogsAcceptButtonShowsTheStrongFocusRing()
{
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 0; y: 0; width: 10; height: 10
    property alias standard: standard
    property alias declared: declared
    // Standard buttons: the role reaches the button after its creation.
    Dialog {
        id: standard
        title: "Standard"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        function okButton() { return standardButton(Dialog.Ok) }
        function cancelButton() { return standardButton(Dialog.Cancel) }
        Button { objectName: "inContent"; text: "In the content"; highlighted: true }
    }
    // The app's hand-made footers (the update notice, template colours).
    Dialog {
        id: declared
        title: "Declared"
        modal: true
        Label { text: "A yes / no pair" }
        footer: DialogButtonBox {
            Button { objectName: "no"; text: "No"; DialogButtonBox.buttonRole: DialogButtonBox.NoRole }
            Button { objectName: "yes"; text: "Apply"; highlighted: true; DialogButtonBox.buttonRole: DialogButtonBox.YesRole }
        }
    }
}
)QML"));
    QVERIFY(probe);
    QObject* standard = probe->property("standard").value<QObject*>();
    QObject* declared = probe->property("declared").value<QObject*>();
    QVERIFY(standard && declared);
    const auto part = [&](QObject* dialog, const char* where, const char* name) -> QQuickItem* {
        auto* root = dialog->property(where).value<QQuickItem*>();
        if (!root)
            return nullptr;
        for (QQuickItem* d : descendants(root))
            if (d->objectName() == QLatin1String(name))
                return d;
        return nullptr;
    };
    const auto open = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "open");
        const bool up = QTest::qWaitFor([d] { return d->property("opened").toBool(); }, 3000);
        settle();
        return up;
    };
    const auto shut = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "close");
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };
    // One button, focused from the keyboard: its ring's place, width and
    // colour and, for the strong one, the pixels on screen. Returns what is
    // wrong ("" = nothing).
    const auto ringFault = [&](const QString& tag, QQuickItem* button, bool strong, const QColor& accent) -> QString {
        if (!button)
            return tag + QStringLiteral(": no such button");
        clearFocus();
        settle();
        const QImage before = m_window->grabWindow();
        button->forceActiveFocus(Qt::TabFocusReason);
        settle();
        if (!button->property("visualFocus").toBool())
            return tag + QStringLiteral(": no visual focus");
        QList<QQuickItem*> rings;
        for (QQuickItem* d : descendants(button))
            if (d->property("shown").isValid() && d->isVisible())
                rings << d;
        if (rings.size() != 1)
            return QStringLiteral("%1: %2 visible focus rings").arg(tag).arg(rings.size());
        QQuickItem* ring = rings.constFirst();
        const QRectF r = ring->mapRectToItem(button, QRectF(0, 0, ring->width(), ring->height()));
        const qreal out = strong ? 4 : 2;
        if (r != QRectF(-out, -out, button->width() + 2 * out, button->height() + 2 * out))
            return QStringLiteral("%1: ring at %2,%3 %4x%5, want %6 px outside the button (%7)")
                .arg(tag).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(out)
                .arg(strong ? QStringLiteral("the strong ring") : QStringLiteral("the halo, not the strong ring"));
        if (propertyAt(ring, { "border" }, "width").toReal() != 2.0)
            return tag + QStringLiteral(": the ring is not 2 px wide");
        const QColor ink = propertyAt(ring, { "border" }, "color").value<QColor>();
        if (ink != (strong ? accent : theme("tint").value<QColor>()))
            return QStringLiteral("%1: ring colour %2").arg(tag, ink.name(QColor::HexArgb));
        if (!strong)
            return QString();
        // On screen: the ring's pixels are the accent, the 2 px between
        // ring and button are the ground as it was before the focus.
        const QImage after = m_window->grabWindow();
        const qreal dpr = after.devicePixelRatio();
        const QPointF left = button->mapToScene(QPointF(0, button->height() / 2));
        const auto at = [&](const QImage& img, qreal dx) {
            return QColor(img.pixel(int((left.x() + dx) * dpr), int(left.y() * dpr)));
        };
        if (at(after, -3.5) != accent)
            return QStringLiteral("%1: the ring pixel is %2, not the accent").arg(tag, at(after, -3.5).name());
        if (at(after, -1.5) != at(before, -1.5))
            return QStringLiteral("%1: the gap between ring and button is %2, was %3")
                .arg(tag, at(after, -1.5).name(), at(before, -1.5).name());
        // ...and nothing new inside it: the accept button carries no inner
        // focus frame (keyboardFocusShowsInsideAnAccentFill's, 2 px in).
        for (const qreal dx : { 1.5, 2.5, 3.5 })
            if (at(after, dx) != at(before, dx))
                return QStringLiteral("%1: %2 px inside the button: %3, was %4")
                    .arg(tag).arg(dx).arg(at(after, dx).name(), at(before, dx).name());
        return QString();
    };

    // Every look before the verdict: one run reports them all.
    QStringList faults;
    const auto note = [&](const QString& fault) {
        if (!fault.isEmpty())
            faults << fault;
    };
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString combo = c.look + QLatin1Char('-') + c.scheme;
        const QColor accent = theme("accent").value<QColor>();
        for (const char* token : { "panel", "bg" }) {
            const double ratio = contrast(accent, theme(token).value<QColor>());
            qInfo("%s: focus ring (accent %s) on %s %s: %.2f:1", qPrintable(combo), qPrintable(accent.name()), token,
                  qPrintable(theme(token).value<QColor>().name()), ratio);
            QVERIFY2(ratio >= 3.0, qPrintable(QStringLiteral("%1: the accent ring is %2:1 on %3").arg(combo).arg(ratio).arg(QLatin1String(token))));
        }
        // In a panel: the halo, accent-filled or not.
        for (const char* name : { "probe_highlightedButton", "probe_checkedButton", "ratchet_Button" }) {
            QQuickItem* button = item(QLatin1String(name));
            QVERIFY2(button, name);
            QCOMPARE(button->property("highlighted").toBool() || button->property("checked").toBool(),
                     qstrcmp(name, "ratchet_Button") != 0);
            note(ringFault(combo + QLatin1Char(' ') + QLatin1String(name), button, false, accent));
        }
        // Standard buttons: OK strong, Cancel and a highlighted button of
        // the content the halo.
        QVERIFY(open(standard));
        auto* ok = qobject_cast<QQuickItem*>(returnedObject(standard, "okButton"));
        auto* cancel = qobject_cast<QQuickItem*>(returnedObject(standard, "cancelButton"));
        QVERIFY(ok && cancel);
        QVERIFY2(ok->property("highlighted").toBool(), "the standard OK button is not the primary one");
        note(ringFault(combo + QStringLiteral(" standard OK"), ok, true, accent));
        note(ringFault(combo + QStringLiteral(" standard Cancel"), cancel, false, accent));
        note(ringFault(combo + QStringLiteral(" highlighted button in a dialog's content"),
                       part(standard, "contentItem", "inContent"), false, accent));
        QVERIFY(shut(standard));
        // A hand-made footer: the Yes button strong, No the halo.
        QVERIFY(open(declared));
        note(ringFault(combo + QStringLiteral(" declared Yes"), part(declared, "footer", "yes"), true, accent));
        note(ringFault(combo + QStringLiteral(" declared No"), part(declared, "footer", "no"), false, accent));
        QVERIFY(shut(declared));
    }
    clearFocus();
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QStringLiteral("\n"))));
}

// Keyboard focus on an accent-filled control (a highlighted or checked
// button, a ticked check box, a checked radio button's dot, the slider's
// knob) is an inner 1 px frame in textOnAccent, as the segmented switch's
// current segment draws it: the accent focus edge lies on the accent fill
// there (1.00:1) and the halo alone was 1.17-1.36:1 (chunk 8 contrast pass).
// The frame shows with keyboard focus only — never on hover, never after a
// click — and lies INSIDE the fill (pixels that were the fill before the
// focus). A dialog's accept button keeps its strong ring and no frame
// (onlyADialogsAcceptButtonShowsTheStrongFocusRing).
void UiStyleTest::keyboardFocusShowsInsideAnAccentFill()
{
    QVERIFY(requireActiveWindow());
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));
    struct Case { const char* name; const char* shape; };
    // shape: the property holding the accent-filled shape ("" = the radio's
    // dot, found as the indicator's visible child).
    const Case cases[] = {
        { "probe_highlightedButton", "background" }, { "probe_checkedButton", "background" },
        { "probe_checkedCheckBox", "indicator" },    { "ratchet_RadioButton", "" },
        { "ratchet_Slider", "handle" },
    };
    const auto shapeOf = [&](QQuickItem* it, const char* shape) -> QQuickItem* {
        if (*shape)
            return qobject_cast<QQuickItem*>(it->property(shape).value<QObject*>());
        auto* ind = qobject_cast<QQuickItem*>(it->property("indicator").value<QObject*>());
        if (!ind)
            return nullptr;
        for (QQuickItem* d : ind->childItems())
            if (d->isVisible() && d->width() == 8 && !d->property("shown").isValid())
                return d;
        return nullptr;
    };
    const auto dist2 = [](const QColor& a, const QColor& b) {
        const int dr = a.red() - b.red(), dg = a.green() - b.green(), db = a.blue() - b.blue();
        return dr * dr + dg * dg + db * db;
    };
    const auto near = [&](const QColor& a, const QColor& b) { return dist2(a, b) <= 24 * 24; };
    // Pixels of `shape` that were the fill in `rest` and are now the frame
    // in `shot`: textOnAccent, or — on the round shapes, whose 1 px ring is
    // antialiased — a pixel gone towards textOnAccent that stands >= 3:1
    // against the fill it covers. `best`: the highest such contrast.
    const auto framePixels = [&](const QImage& rest, const QImage& shot, QQuickItem* shape, const QColor& fill,
                                 const QColor& ink, double* best) {
        const qreal dpr = shot.devicePixelRatio();
        const QRectF sr = shape->mapRectToScene(QRectF(0, 0, shape->width(), shape->height()));
        const QRect r = QRectF(sr.topLeft() * dpr, sr.size() * dpr).toAlignedRect().intersected(shot.rect());
        int n = 0;
        for (int y = r.top(); y <= r.bottom(); ++y)
            for (int x = r.left(); x <= r.right(); ++x) {
                const QColor before = rest.pixelColor(x, y);
                const QColor now = shot.pixelColor(x, y);
                if (near(before, fill)
                    && (near(now, ink)
                        || (dist2(now, ink) < dist2(now, fill) && contrast(now, before) >= 3.0))) {
                    ++n;
                    if (best)
                        *best = std::max(*best, contrast(now, before));
                }
            }
        return n;
    };
    // Focus and hover changes repaint synchronously on the next grab: no
    // settle() per step (the slot stays well under a second per palette).
    const auto quick = [] { QCoreApplication::processEvents(); };
    QStringList faults;
    bool first = true;
    for (const char* look : { "neutral", "unabara" }) {
        for (const char* scheme : { "light", "dark" }) {
            setLookAndScheme(QLatin1String(look), QLatin1String(scheme));
            const QString combo = QLatin1String(look) + QLatin1Char('-') + QLatin1String(scheme);
            const QColor fill = theme("accent").value<QColor>();
            const QColor ink = theme("textOnAccent").value<QColor>();
            moveMouseAway();
            clearFocus();
            const QImage rest = m_window->grabWindow();
            for (const Case& c : cases) {
                const QString tag = combo + QLatin1Char(' ') + QLatin1String(c.name);
                QQuickItem* it = item(QLatin1String(c.name));
                QQuickItem* shape = it ? shapeOf(it, c.shape) : nullptr;
                if (!shape) {
                    faults << tag + QStringLiteral(": no control / accent shape");
                    continue;
                }
                const QRectF sr = shape->mapRectToScene(QRectF(0, 0, shape->width(), shape->height()));
                if (!QRectF(0, 0, m_window->width(), m_window->height()).contains(sr)) {
                    faults << tag + QStringLiteral(": not inside the window, cannot be grabbed");
                    continue;
                }
                if (first) {
                    // Mouse focus: no frame (checked in one palette: the
                    // condition does not depend on the colours).
                    it->forceActiveFocus(Qt::MouseFocusReason);
                    quick();
                    if (it->property("visualFocus").toBool())
                        faults << tag + QStringLiteral(": visual focus from a mouse focus");
                    if (const int n = framePixels(rest, m_window->grabWindow(), shape, fill, ink, nullptr))
                        faults << QStringLiteral("%1: %2 frame pixels with mouse focus").arg(tag).arg(n);
                    clearFocus();
                    // Hover: no frame.
                    QTest::mouseMove(m_window, sceneCenter(shape).toPoint());
                    quick();
                    if (const int n = framePixels(rest, m_window->grabWindow(), shape, fill, ink, nullptr))
                        faults << QStringLiteral("%1: %2 frame pixels under the mouse").arg(tag).arg(n);
                    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, 8));
                    quick();
                }
                // Keyboard focus: the frame, inside the fill, >= 3:1 on it.
                it->forceActiveFocus(Qt::TabFocusReason);
                quick();
                double best = 0;
                const int n = framePixels(rest, m_window->grabWindow(), shape, fill, ink, &best);
                qInfo("%s: %d frame pixels, best %.2f:1 on the fill", qPrintable(tag), n, best);
                QQuickItem* frame = nullptr;
                for (QQuickItem* d : descendants(it))
                    if (d->objectName() == QLatin1String("accentFocusFrame") && d->isVisible())
                        frame = d;
                if (!frame || propertyAt(frame, { "border" }, "color").value<QColor>() != ink)
                    faults << tag + QStringLiteral(": no visible accentFocusFrame in textOnAccent");
                if (n < 8)
                    faults << QStringLiteral("%1: %2 frame pixels with keyboard focus (want >= 8)").arg(tag).arg(n);
                else if (best < 3.0)
                    faults << QStringLiteral("%1: the frame is %2:1 on the fill").arg(tag).arg(best, 0, 'f', 2);
            }
            clearFocus();
            // A real click on a highlighted button focuses it: no frame.
            QQuickItem* hb = item(QStringLiteral("probe_highlightedButton"));
            if (first && hb) {
                QTest::mouseMove(m_window, sceneCenter(hb).toPoint());
                quick();
                const QImage hovered = m_window->grabWindow();
                QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(hb).toPoint());
                quick();
                if (!hb->hasActiveFocus())
                    faults << combo + QStringLiteral(": the click did not focus the button");
                auto* bg = qobject_cast<QQuickItem*>(hb->property("background").value<QObject*>());
                if (const int n = framePixels(hovered, m_window->grabWindow(), bg,
                                              theme("accentHover").value<QColor>(), ink, nullptr))
                    faults << QStringLiteral("%1: %2 frame pixels after a click").arg(combo).arg(n);
                moveMouseAway();
                clearFocus();
            }
            first = false;
        }
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QLatin1Char('\n'))));
}

// A focused field, number box or combo shows by a 2 px accent edge (chunk
// 8, S12): with the stronger resting edge (ctlBorder at 3:1) a 1 px accent
// edge was only 1.55-2.17:1 from it. Both pixels of the edge are the accent,
// all the way round — also on the SpinBox's arrow side while an arrow is
// hovered (its ground lies over the background's inner pixel). Nothing
// moves: size and the text's x are the same focused or not. Without focus
// the inner pixel is not the accent.
void UiStyleTest::focusedFieldsHaveATwoPixelEdge()
{
    QVERIFY(requireActiveWindow());
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));
    const auto quick = [] { QCoreApplication::processEvents(); };
    const auto pixel = [&](const QImage& shot, QQuickItem* it, qreal x, qreal y) {
        const QPointF p = it->mapToScene(QPointF(x, y)) * shot.devicePixelRatio();
        return shot.pixelColor(int(std::floor(p.x())), int(std::floor(p.y())));
    };
    QStringList faults;
    for (const char* look : { "neutral", "unabara" }) {
        for (const char* scheme : { "light", "dark" }) {
            setLookAndScheme(QLatin1String(look), QLatin1String(scheme));
            const QColor accent = theme("accent").value<QColor>();
            for (const char* name : { "ratchet_TextField", "ratchet_SpinBox", "ratchet_ComboBox" }) {
                const QString tag = QLatin1String(look) + QLatin1Char('-') + QLatin1String(scheme) + QLatin1Char(' ')
                                    + QLatin1String(name);
                QQuickItem* it = item(QLatin1String(name));
                if (!it) {
                    faults << tag + QStringLiteral(": missing");
                    continue;
                }
                auto* content = qobject_cast<QQuickItem*>(it->property("contentItem").value<QObject*>());
                QQuickItem* text = content ? content : it;
                const qreal h = it->height();
                moveMouseAway();
                clearFocus();
                const QImage rest = m_window->grabWindow();
                const QSizeF restSize(it->width(), it->height());
                const qreal restTextX = text->mapToItem(it, QPointF(0, 0)).x();
                if (pixel(rest, it, 1.5, h / 2) == accent)
                    faults << tag + QStringLiteral(": inner pixel is the accent without focus");
                it->forceActiveFocus(Qt::TabFocusReason);
                quick();
                const QImage shot = m_window->grabWindow();
                for (const qreal x : { 0.5, 1.5 })
                    if (pixel(shot, it, x, h / 2) != accent)
                        faults << QStringLiteral("%1: focused, left side at %2 px: %3").arg(tag).arg(x - 0.5)
                                      .arg(pixel(shot, it, x, h / 2).name());
                if (QSizeF(it->width(), it->height()) != restSize
                    || text->mapToItem(it, QPointF(0, 0)).x() != restTextX)
                    faults << tag + QStringLiteral(": moved or resized by the focus");
                if (QLatin1String(name) == QLatin1String("ratchet_SpinBox")) {
                    // An arrow hovered, then pressed: the right side and the
                    // top / bottom over the arrow column stay whole.
                    auto* up = qobject_cast<QQuickItem*>(propertyAt(it, { "up" }, "indicator").value<QObject*>());
                    if (!up) {
                        faults << tag + QStringLiteral(": no up indicator");
                    } else {
                        QTest::mouseMove(m_window, sceneCenter(up).toPoint());
                        quick();
                        const QImage hovered = m_window->grabWindow();
                        const qreal w = it->width();
                        const qreal ax = up->mapToItem(it, QPointF(up->width() / 2, 0)).x();
                        const QList<QPointF> spots = { { w - 0.5, h / 4 }, { w - 1.5, h / 4 },
                                                       { ax, 0.5 }, { ax, 1.5 }, { ax, h - 0.5 }, { ax, h - 1.5 },
                                                       { up->mapToItem(it, QPointF(-0.5, 0)).x(), 1.5 } };
                        if (pixel(hovered, up, up->width() / 2, up->height() / 2) == pixel(shot, up, up->width() / 2, up->height() / 2))
                            faults << tag + QStringLiteral(": the arrow shows no hover");
                        for (const QPointF& p : spots)
                            if (pixel(hovered, it, p.x(), p.y()) != accent)
                                faults << QStringLiteral("%1: arrow hovered, edge at %2,%3: %4").arg(tag).arg(p.x()).arg(p.y())
                                              .arg(pixel(hovered, it, p.x(), p.y()).name());
                        const QVariant value = it->property("value");
                        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(up).toPoint());
                        quick();
                        const QImage pressed = m_window->grabWindow();
                        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(up).toPoint());
                        quick();
                        it->setProperty("value", value);
                        for (const QPointF& p : spots)
                            if (pixel(pressed, it, p.x(), p.y()) != accent)
                                faults << QStringLiteral("%1: arrow pressed, edge at %2,%3: %4").arg(tag).arg(p.x()).arg(p.y())
                                              .arg(pixel(pressed, it, p.x(), p.y()).name());
                    }
                }
            }
        }
    }
    moveMouseAway();
    clearFocus();
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QLatin1Char('\n'))));
}

// A read-only field is for reading: when its text does not fit it shows the
// START (the app's directory fields were cut at the front: "fig/Unabara
// Project/…" with no sign of it) — at creation, after the text changes
// (Browse) and at any width. The rest stays reachable: End scrolls to it.
// An editable field keeps Qt's behaviour (the cursor after the text).
void UiStyleTest::readOnlyFieldShowsTheStartOfItsText()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 20; y: 20; width: 400; height: 100
    property alias path: path
    property alias typed: typed
    property string dir: "/home/diver/Videos/Dive trips 2026/Monastery Beach/exports for the club"
    TextField { id: path; x: 0; y: 0; width: 160; readOnly: true; text: parent.dir }
    TextField { id: typed; x: 0; y: 40; width: 160; text: parent.dir }
}
)QML"));
    QVERIFY(probe);
    auto* path = probe->property("path").value<QQuickItem*>();
    auto* typed = probe->property("typed").value<QQuickItem*>();
    QVERIFY(path && typed);
    const auto charRect = [](QQuickItem* field, int pos) {
        QRectF r;
        QMetaObject::invokeMethod(field, "positionToRectangle", Q_RETURN_ARG(QRectF, r), Q_ARG(int, pos));
        return r;
    };
    // The relation, not a pixel count: the first character starts inside
    // the field's text area (positionToRectangle counts from the area's
    // left edge: 0 = not scrolled).
    const auto textArea = [&] {
        return path->width() - path->property("leftPadding").toReal() - path->property("rightPadding").toReal();
    };
    const auto startFault = [&](const QString& when) -> QString {
        const int length = path->property("length").toInt();
        if (path->property("contentWidth").toReal() <= textArea())
            return when + QStringLiteral(": the text fits, the check proves nothing");
        const qreal first = charRect(path, 0).x();
        if (first < -0.5)
            return QStringLiteral("%1: the first character is at x %2, left of the field's text area").arg(when).arg(first);
        if (charRect(path, length).x() <= textArea())
            return when + QStringLiteral(": the end of the text is inside the field too?");
        return QString();
    };
    QStringList faults;
    const auto note = [&](const QString& fault) {
        if (!fault.isEmpty())
            faults << fault;
    };
    note(startFault(QStringLiteral("at creation")));
    probe->setProperty("dir", QStringLiteral("/run/media/diver/Samsung T7 Shield/Unabara exports/2026/December/week 49"));
    settle();
    note(startFault(QStringLiteral("after the text changed")));
    for (const qreal width : { 110.0, 230.0, 160.0 }) {
        path->setWidth(width);
        settle();
        note(startFault(QStringLiteral("at %1 px").arg(width)));
    }
    // The rest is reachable: a click in the field, End -> the last
    // character is inside; a new text shows its start again.
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(path).toPoint());
    settle();
    QTest::keyClick(m_window, Qt::Key_End);
    settle();
    const int length = path->property("length").toInt();
    QVERIFY2(charRect(path, length).x() <= textArea() + 0.5 && charRect(path, 0).x() < -0.5,
             qPrintable(QStringLiteral("End does not bring the end of the text into the field (x %1 of %2)")
                            .arg(charRect(path, length).x()).arg(textArea())));
    probe->setProperty("dir", QStringLiteral("/home/diver/Videos/Dive trips 2026/Monastery Beach/exports for the club"));
    settle();
    note(startFault(QStringLiteral("after End, then a new text")));
    // An editable field: untouched (the cursor after a text set from
    // outside, as Qt has it).
    QCOMPARE(typed->property("cursorPosition").toInt(), typed->property("length").toInt());
    clearFocus();
    QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QStringLiteral("\n"))));
}

// A button switched from icon-only to text-beside-icon shows its label
// again, whole, and is as wide as a button created with the label. (The
// Video tab's Play button is icon-only while its bar is too narrow — and
// every bar starts at width 0: in the app it came up without its "Play".)
void UiStyleTest::buttonLabelComesBackAfterIconOnly()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 20; y: 20; width: 400; height: 100
    property alias switched: switched
    property alias reference: reference
    property bool wide: false
    Button {
        id: switched
        text: "Play"; icon.name: "play"; icon.width: 12; icon.height: 12
        display: parent.wide ? AbstractButton.TextBesideIcon : AbstractButton.IconOnly
    }
    Button { id: reference; y: 40; text: "Play"; icon.name: "play"; icon.width: 12; icon.height: 12 }
}
)QML"));
    QVERIFY(probe);
    auto* switched = probe->property("switched").value<QQuickItem*>();
    auto* reference = probe->property("reference").value<QQuickItem*>();
    QVERIFY(switched && reference);
    const auto labelOf = [](QQuickItem* button) -> QQuickItem* {
        for (QQuickItem* d : descendants(button))
            if (d->inherits("QQuickText") && d->property("text").toString() == QLatin1String("Play")
                    && d->property("elide").toInt() != Qt::ElideNone)   // the label elides; the style's measuring Text does not
                return d;
        return nullptr;
    };
    QQuickItem* refLabel = labelOf(reference);
    QVERIFY(refLabel && refLabel->isVisible() && refLabel->width() > 0);
    QVERIFY2(switched->width() < reference->width(), "the icon-only button is not narrower than the labelled one");
    probe->setProperty("wide", true);
    settle();
    QQuickItem* label = labelOf(switched);
    QVERIFY(label);
    QVERIFY2(label->isVisible(), "the label is not shown after the switch from icon-only");
    QVERIFY2(qAbs(label->width() - refLabel->width()) < 0.5 && !label->property("truncated").toBool(),
             qPrintable(QStringLiteral("the label is %1 px wide after the switch (a button created with it: %2 px), truncated: %3")
                            .arg(label->width()).arg(refLabel->width()).arg(label->property("truncated").toBool())));
    QVERIFY2(qAbs(switched->width() - reference->width()) < 0.5,
             qPrintable(QStringLiteral("the button is %1 px wide after the switch, %2 px when created with its label")
                            .arg(switched->width()).arg(reference->width())));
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
        // The row must be under the pointer before the click counts (a
        // click fired straight after the opening one did not select).
        QTest::mouseMove(m_window, sceneCenter(secondRow).toPoint() - QPoint(2, 0));
        settle();
        QTest::mouseMove(m_window, sceneCenter(secondRow).toPoint());
        QTRY_VERIFY(secondRow->property("hovered").toBool());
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

// Any whole number may be typed into a SpinBox; the commit clamps it to the
// nearest limit, and the field then shows what is stored. Bounded by
// from / to, Qt's IntValidator refused the keystroke that made a number
// longer than the limit: "10000" in a 0-5000 box stopped at "1000" and was
// committed as such ("100" in a 1-60 box gave 10, not 60).
void UiStyleTest::spinBoxClampsATypedNumber()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    QQuickItem* spin = item(QStringLiteral("probe_spinThousands")); // 0..5000, shows 1920
    QQuickItem* plain = item(QStringLiteral("ratchet_SpinBox"));    // 0..100, shows 42
    QVERIFY(spin && plain);
    const auto fieldText = [&](QQuickItem* box) { return propertyAt(box, { "contentItem" }, "text").toString(); };
    const auto value = [&](QQuickItem* box) { return box->property("value").toInt(); };
    const auto commit = [&](QQuickItem* box, const QString& text, Qt::Key key = Qt::Key_Return) {
        typeInto(box, text);
        QTest::keyClick(m_window, key);
        settle();
    };
    QCOMPARE(value(spin), 1920);
    QCOMPARE(value(plain), 42);
    QSignalSpy modified(spin, SIGNAL(valueModified()));

    // Every digit typed is kept, and nothing is committed while typing...
    typeInto(spin, QStringLiteral("10000"));
    QCOMPARE(fieldText(spin), QStringLiteral("10000"));
    QCOMPARE(value(spin), 1920);
    QCOMPARE(modified.count(), 0);
    // ...Return clamps to the upper limit, once, and the field shows it.
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QCOMPARE(value(spin), 5000);
    QCOMPARE(modified.count(), 1);
    QCOMPARE(spin->property("displayText").toString(), QStringLiteral("5000"));
    QCOMPARE(fieldText(spin), QStringLiteral("5000"));
    // Already at the limit: the value does not move, the field still goes
    // back to what is stored (Return, then focus loss).
    commit(spin, QStringLiteral("99999"));
    QCOMPARE(value(spin), 5000);
    QCOMPARE(fieldText(spin), QStringLiteral("5000"));
    commit(spin, QStringLiteral("123456789"), Qt::Key_Tab);
    QCOMPARE(value(spin), 5000);
    QCOMPARE(fieldText(spin), QStringLiteral("5000"));
    // Nine digits at most (the value is an int): a longer number stops
    // there, far beyond any range, and still clamps.
    commit(spin, QStringLiteral("1920"));
    QCOMPARE(value(spin), 1920);
    typeInto(spin, QStringLiteral("12345678901"));
    QCOMPARE(fieldText(spin), QStringLiteral("123456789"));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QCOMPARE(value(spin), 5000);
    // An arrow key steps from the stored value; text typed and not yet
    // committed is dropped (as before).
    commit(spin, QStringLiteral("1920"));
    typeInto(spin, QStringLiteral("10000"));
    QTest::keyClick(m_window, Qt::Key_Up);
    settle();
    QCOMPARE(value(spin), 1921);
    QCOMPARE(fieldText(spin), QStringLiteral("1921"));
    // A value set from outside still shows after a clamped entry: the
    // field's text binding is alive.
    commit(spin, QStringLiteral("10000"));
    QCOMPARE(value(spin), 5000);
    spin->setProperty("value", 7);
    settle();
    QCOMPARE(fieldText(spin), QStringLiteral("7"));
    spin->setProperty("value", 1920);
    settle();
    QCOMPARE(fieldText(spin), QStringLiteral("1920"));

    // A range without negative values takes no minus sign (as before): a
    // lone "-" is not typed at all, "-5" is 5.
    typeInto(plain, QStringLiteral("-"));
    QCOMPARE(fieldText(plain), QStringLiteral("42"));
    commit(plain, QStringLiteral("-5"));
    QCOMPARE(value(plain), 5);
    QCOMPARE(fieldText(plain), QStringLiteral("5"));
    // An emptied field commits the lower limit (as before).
    typeInto(plain, QStringLiteral("7"));
    QTest::keyClick(m_window, Qt::Key_Backspace);
    settle();
    QCOMPARE(fieldText(plain), QString());
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QCOMPARE(value(plain), 0);
    QCOMPARE(fieldText(plain), QStringLiteral("0"));
    commit(plain, QStringLiteral("250"));
    QCOMPARE(value(plain), 100);
    commit(plain, QStringLiteral("42"));
    QCOMPARE(value(plain), 42);

    moveMouseAway();
    clearFocus();
}

void UiStyleTest::spinBoxDefaultsAndSiteOverrides()
{
    // Every control a user clicks takes focus on click, on every platform
    // (Qt's own default is tab-only on macOS). A typed SpinBox value commits
    // on focus loss, so this is what makes "click elsewhere" commit it.
    for (const char* name : { "ratchet_Button", "ratchet_ToolButton", "ratchet_ComboBox", "ratchet_CheckBox",
                              "ratchet_RadioButton", "ratchet_Slider", "ratchet_TabButton" }) {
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
                              "ratchet_RadioButton", "ratchet_Slider", "ratchet_SpinBox", "ratchet_TabButton" }) {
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
    // (The label: the Text that elides. The other Text of a button's
    // content is the style's measuring one, never shown.)
    QQuickItem* label = nullptr;
    for (QQuickItem* d : descendants(content))
        if (d->inherits("QQuickText") && d->property("elide").toInt() != Qt::ElideNone)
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
    // Twice: as the page stands, and with the popups open (a closed popup's
    // items are not in the window's item tree) — the gallery's menu with
    // its check / submenu glyphs, its dialog, and a dialog with the style's
    // own footer.
    QObject* dialog = find(QStringLiteral("probe_dialogDefault"));
    QVERIFY(dialog);
    for (const bool popupsOpen : { false, true }) {
        if (popupsOpen) {
            QMetaObject::invokeMethod(m_window, "openPopups");
            QMetaObject::invokeMethod(dialog, "open");
            QTRY_VERIFY(dialog->property("opened").toBool());
        }
        int checked = 0;
        bool sawMenuItem = false;
        bool sawFooterButton = false;
        QStringList failures;
        for (QQuickItem* control : descendants(m_window->contentItem())) {
            if (!control->property("unabaraStyled").toBool())
                continue;
            ++checked;
            sawMenuItem |= control->inherits("QQuickMenuItem");
            sawFooterButton |= control->inherits("QQuickButton") && control->parentItem()
                               && control->parentItem()->parentItem()
                               && control->parentItem()->parentItem()->inherits("QQuickListView")
                               && control->parentItem()->parentItem()->parentItem()
                               && control->parentItem()->parentItem()->parentItem()->inherits("QQuickDialogButtonBox");
            for (QQuickItem* d : descendants(control)) {
                const char* cls = d->metaObject()->className();
                if (d->inherits("QQuickImage") || QByteArray(cls).contains("IconLabel")
                    || QByteArray(cls).contains("IconImage"))
                    failures << control->objectName() + QLatin1Char('/') + QLatin1String(cls);
            }
        }
        QVERIFY(checked > 30);
        // Not vacuous: the open popups' rows and buttons were walked.
        QCOMPARE(sawMenuItem, popupsOpen);
        QCOMPARE(sawFooterButton, popupsOpen);
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
    }
    QMetaObject::invokeMethod(dialog, "close");
    QMetaObject::invokeMethod(m_window, "closePopups");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(!find(QStringLiteral("ratchet_Menu"))->property("visible").toBool());
    settle();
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

// ── chunk 3: bars, containers, progress ─────────────────────────────────

// The ScrollBars a ScrollView carries: its two attached bars, parented to
// the view itself (bars of views nested in its content are not its own).
static QList<QQuickItem*> scrollBarsOf(QQuickItem* view)
{
    QList<QQuickItem*> bars;
    for (QQuickItem* child : view->childItems())
        if (child->inherits("QQuickScrollBar"))
            bars << child;
    return bars;
}

static QQuickItem* verticalBarOf(QQuickItem* view)
{
    for (QQuickItem* bar : scrollBarsOf(view))
        if (bar->property("orientation").toInt() == Qt::Vertical)
            return bar;
    return nullptr;
}

// A SplitView's handle: the child item that is neither its contentItem nor
// a pane (panes are reparented into the contentItem).
static QQuickItem* splitHandleOf(QQuickItem* split)
{
    QObject* content = split->property("contentItem").value<QObject*>();
    for (QQuickItem* child : split->childItems())
        if (child != content && child->isVisible())
            return child;
    return nullptr;
}

static QQuickItem* tabAt(QQuickItem* bar, int index)
{
    QQuickItem* tab = nullptr;
    QMetaObject::invokeMethod(bar, "itemAt", Q_RETURN_ARG(QQuickItem*, tab), Q_ARG(int, index));
    return tab;
}

void UiStyleTest::checkBarsAndContainers(const QString& look, const QString& scheme)
{
    const Expect e = expectedFor(look, scheme);
    const QString tag = look + QLatin1Char('-') + scheme + QStringLiteral(": ");
    const auto token = [this](const char* t) { return hex(theme(t)); };

    // Tabs: heading type role on the tab text, tabOn / dim / accent underline.
    QObject* onTab = find(QStringLiteral("ratchet_TabButton"));
    QObject* offTab = find(QStringLiteral("probe_tabOff"));
    QVERIFY(onTab && offTab);
    QVERIFY(onTab->property("checked").toBool() && !offTab->property("checked").toBool());
    for (QObject* tab : { onTab, offTab }) {
        const QFont f = propertyAt(tab, { "contentItem", "@text" }, "font").value<QFont>();
        QVERIFY2(QFontInfo(f).family() == QLatin1String(e.headFamily),
                 qPrintable(tag + tab->objectName() + QStringLiteral(" in ") + QFontInfo(f).family()));
        QCOMPARE(f.capitalization() == QFont::AllUppercase, e.headCaps);
        QCOMPARE(f.letterSpacing() > 0, e.headCaps);
    }
    QCOMPARE(hex(propertyAt(onTab, { "contentItem", "@text" }, "color")), token("tabOn"));
    QCOMPARE(hex(propertyAt(offTab, { "contentItem", "@text" }, "color")), token("dim"));
    QCOMPARE(propertyAt(onTab, { "#underline" }, "visible").toBool(), true);
    QCOMPARE(hex(propertyAt(onTab, { "#underline" }, "color")), token("accent"));
    // ...2 px at the tab's bottom edge, on the bar's 1 px rule (also at
    // the bottom: these are header bars).
    QCOMPARE(propertyAt(onTab, { "#underline" }, "height").toReal(), 2.0);
    QCOMPARE(propertyAt(onTab, { "#underline" }, "y").toReal(),
             propertyAt(onTab, { "background" }, "height").toReal() - 2);
    for (const char* bar : { "ratchet_TabBar", "ratchet_ToolBar" }) {
        QObject* b = find(QLatin1String(bar));
        QVERIFY2(b, bar);
        QVERIFY2(propertyAt(b, { "background", "#rule" }, "height").toReal() == 1.0, bar);
        QVERIFY2(propertyAt(b, { "background", "#rule" }, "y").toReal()
                     == propertyAt(b, { "background" }, "height").toReal() - 1,
                 bar);
    }
    QCOMPARE(propertyAt(offTab, { "#underline" }, "visible").toBool(), false);
    QCOMPARE(colorOf(QStringLiteral("ratchet_TabBar"), "background"), token("panel"));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("ratchet_TabBar")), { "background", "#rule" }, "color")),
             token("border"));

    // Toolbars and the separator.
    QCOMPARE(colorOf(QStringLiteral("ratchet_ToolBar"), "background"), token("panel"));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("ratchet_ToolBar")), { "background", "#rule" }, "color")),
             token("border"));
    QCOMPARE(colorOf(QStringLiteral("ratchet_ToolSeparator"), "contentItem"), token("border"));

    // GroupBox: title in the heading role ON THE TITLE ONLY (a control
    // inside keeps the body face: ratchet_Button is in ratchet_GroupBox),
    // frame in the border colour. Frame: the same frame.
    QObject* group = find(QStringLiteral("ratchet_GroupBox"));
    QVERIFY(group);
    const QFont title = propertyAt(group, { "label" }, "font").value<QFont>();
    QVERIFY2(QFontInfo(title).family() == QLatin1String(e.headFamily), qPrintable(tag + QFontInfo(title).family()));
    QCOMPARE(title.capitalization() == QFont::AllUppercase, e.headCaps);
    QCOMPARE(hex(propertyAt(group, { "label" }, "color")), QLatin1String(e.text));
    QCOMPARE(resolvedFamily(QStringLiteral("ratchet_Button")), QStringLiteral("DejaVu Sans"));
    QCOMPARE(QFontInfo(group->property("font").value<QFont>()).family(), QStringLiteral("DejaVu Sans"));
    QCOMPARE(hex(propertyAt(group, { "background", "border" }, "color")), token("border"));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("ratchet_Frame")), { "background", "border" }, "color")),
             token("border"));

    // Scroll bar thumb at rest, split handle at rest, progress fill / track.
    QCOMPARE(colorOf(QStringLiteral("ratchet_ScrollBar"), "contentItem"), token("ctlBorder"));
    QQuickItem* split = item(QStringLiteral("probe_split"));
    QVERIFY(split);
    QQuickItem* handle = splitHandleOf(split);
    QVERIFY2(handle, "probe_split has no handle");
    QCOMPARE(hex(handle->property("color")), token("border"));
    QObject* progress = find(QStringLiteral("ratchet_ProgressBar"));
    QCOMPARE(hex(propertyAt(progress, { "#fill" }, "color")), token("accent"));
    QCOMPARE(hex(propertyAt(progress, { "#track" }, "color")), token("border"));
    QCOMPARE(hex(propertyAt(find(QStringLiteral("probe_disabledProgressBar")), { "#track" }, "color")),
             token("border"));

    // Fixed heights: the bars per the mockups, and nothing moves vertically
    // on a look switch (Orbitron 11 px and DejaVu 13 px have different line
    // heights).
    QCOMPARE(item(QStringLiteral("ratchet_ToolBar"))->height(), 46.0);
    QCOMPARE(item(QStringLiteral("probe_innerToolBar"))->height(), 46.0);
    QCOMPARE(item(QStringLiteral("ratchet_TabBar"))->height(), 38.0);
    QCOMPARE(item(QStringLiteral("ratchet_TabButton"))->height(), 37.0);
    for (const char* name : { "ratchet_GroupBox", "probe_disabledGroupBox", "ratchet_Frame", "ratchet_TabBar",
                              "probe_mainTabs", "ratchet_ToolBar" }) {
        QQuickItem* it = item(QLatin1String(name));
        QVERIFY2(it, name);
        const qreal h = it->height();
        if (!m_heights.contains(QLatin1String(name)))
            m_heights.insert(QLatin1String(name), h);
        QVERIFY2(qFuzzyCompare(m_heights.value(QLatin1String(name)), h),
                 qPrintable(tag + QStringLiteral("%1 is %2 px high, %3 in an earlier look")
                                      .arg(QLatin1String(name)).arg(h).arg(m_heights.value(QLatin1String(name)))));
    }
}

// Tabs and toolbars: wheel, packing, no shift on selection, click commit.
void UiStyleTest::tabsAndToolBars()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));

    // 1. The wheel never switches tabs (Qt's default, stated in TabBar.qml)
    // and never moves focus; the notch does land on the tab.
    QQuickItem* bar = item(QStringLiteral("ratchet_TabBar"));
    QQuickItem* tabOff = item(QStringLiteral("probe_tabOff"));
    QVERIFY(bar && tabOff);
    QCOMPARE(bar->property("wheelEnabled").toBool(), false);
    QCOMPARE(bar->property("currentIndex").toInt(), 0);
    QQuickItem* const focusBefore = m_window->activeFocusItem();
    for (int notch : { -120, 120 }) {
        QCOMPARE(sendWheel(tabOff, notch), 1);
        QCOMPARE(bar->property("currentIndex").toInt(), 0);
        QVERIFY(m_window->activeFocusItem() == focusBefore);
    }
    // Positive control: the same notch on a bar that opts in does switch,
    // so the check above would see a style that turned the wheel on.
    bar->setProperty("wheelEnabled", true);
    QCOMPARE(sendWheel(tabOff, -120), 1);
    const int switched = bar->property("currentIndex").toInt();
    bar->setProperty("wheelEnabled", false);
    bar->setProperty("currentIndex", 0);
    settle();
    QVERIFY2(switched != 0, "positive control: a wheelEnabled TabBar did not switch on the wheel");
    QVERIFY(scrollToTop(QStringLiteral("probe_pageScroll")));

    // 2. The main tab bar (main.qml's four titles, content width): packed
    // left after the 12 px bar padding, 2 px apart, inside a 700 px bar in
    // every look; selecting a tab moves no tab; the plain looks reserve the
    // bold width on the tabs that are not selected.
    QQuickItem* mainTabs = item(QStringLiteral("probe_mainTabs"));
    QVERIFY(mainTabs);
    QCOMPARE(mainTabs->property("count").toInt(), 4);
    for (const QString& look : { QStringLiteral("unabara"), QStringLiteral("deepblue"), QStringLiteral("neutral") }) {
        setLookAndScheme(look, QStringLiteral("dark"));
        const bool boldOn = theme("headWeightOn").toInt() != theme("headWeight").toInt();
        QCOMPARE(mainTabs->property("currentIndex").toInt(), 0);
        QCOMPARE(mainTabs->height(), 38.0);
        const auto geometry = [&] {
            QList<QRectF> rects;
            for (int i = 0; i < 4; ++i) {
                QQuickItem* tab = tabAt(mainTabs, i);
                rects << (tab ? tab->mapRectToItem(mainTabs, QRectF(0, 0, tab->width(), tab->height())) : QRectF());
            }
            return rects;
        };
        // The switch re-lays the tabs out (other font, other widths): wait
        // for it, do not assume it fits in a fixed pause.
        QTRY_VERIFY2(qAbs(geometry().at(1).x() - geometry().at(0).right() - 2) < 0.01, qPrintable(look));
        const QList<QRectF> before = geometry();
        QCOMPARE(before.constFirst().x(), 12.0);
        for (int i = 1; i < 4; ++i)
            QVERIFY2(qAbs(before.at(i).x() - before.at(i - 1).right() - 2) < 0.01, qPrintable(look));
        QVERIFY2(before.constLast().right() + 12 <= mainTabs->width(),
                 qPrintable(look + QStringLiteral(": tabs end at %1").arg(before.constLast().right())));
        for (int i = 0; i < 4; ++i) {
            QQuickItem* tab = tabAt(mainTabs, i);
            auto* content = qobject_cast<QQuickItem*>(tab->property("contentItem").value<QObject*>());
            QVERIFY(content);
            const qreal reserve = tab->implicitWidth() - (content->implicitWidth() + 28);
            const bool checked = tab->property("checked").toBool();
            QVERIFY2(checked || !boldOn ? qAbs(reserve) < 0.01 : reserve > 1,
                     qPrintable(look + QStringLiteral(" tab %1: %2 px reserved").arg(i).arg(reserve)));
        }
        for (int index : { 3, 0 }) {
            mainTabs->setProperty("currentIndex", index);
            settle();
            const QList<QRectF> now = geometry();
            for (int i = 0; i < 4; ++i)
                QVERIFY2(now.at(i) == before.at(i),
                         qPrintable(QStringLiteral("%1, tab %2 selected: tab %3 moved").arg(look).arg(index).arg(i)));
        }
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // 3. A click on a tab takes focus first, so a value half-typed in a
    // SpinBox is committed before the tab switch runs its handlers.
    QQuickItem* mapped = item(QStringLiteral("probe_spinMapped"));
    QVERIFY(mapped);
    const QString dp = QLocale().decimalPoint();
    QQuickItem* tab2 = tabAt(mainTabs, 2);
    QQuickItem* tab1 = tabAt(mainTabs, 1);
    QVERIFY(tab1 && tab2);
    m_window->setProperty("mappedBacking", 280);
    settle();
    typeInto(mapped, QStringLiteral("4") + dp + QStringLiteral("5"));
    QCOMPARE(mapped->property("value").toInt(), 280);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(tab2).toPoint());
    settle();
    QCOMPARE(mainTabs->property("currentIndex").toInt(), 2);
    QCOMPARE(mainTabs->property("seenOnSwitch").toInt(), 45);
    // Negative control: a tab that takes focus only from the keyboard (Qt's
    // own macOS default) switches with the typed value still pending.
    const QVariant policy = tab1->property("focusPolicy");
    tab1->setProperty("focusPolicy", int(Qt::TabFocus));
    m_window->setProperty("mappedBacking", 290);
    settle();
    typeInto(mapped, QStringLiteral("3") + dp + QStringLiteral("5"));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(tab1).toPoint());
    settle();
    QCOMPARE(mainTabs->property("currentIndex").toInt(), 1);
    QCOMPARE(mainTabs->property("seenOnSwitch").toInt(), 290);
    tab1->setProperty("focusPolicy", policy);
    clearFocus();
    mainTabs->setProperty("currentIndex", 0);
    m_window->setProperty("mappedBacking", 200);
    settle();

    // 4. Toolbars: the 12 px side padding, a 28 px button centred in the
    // 45 px above the 1 px rule; the separator is the mock's 1 x 22 line.
    QQuickItem* header = item(QStringLiteral("ratchet_ToolBar"));
    QQuickItem* headerRow = qobject_cast<QQuickItem*>(header->property("contentItem").value<QObject*>());
    QVERIFY(headerRow);
    QCOMPARE(headerRow->mapToItem(header, QPointF(0, 0)).x(), 12.0);
    QCOMPARE(headerRow->width(), header->width() - 24);
    QQuickItem* inner = item(QStringLiteral("probe_innerToolBar"));
    QQuickItem* tool = item(QStringLiteral("ratchet_ToolButton"));
    QVERIFY(inner && tool);
    QVERIFY(qAbs(tool->mapToItem(inner, QPointF(0, tool->height() / 2)).y() - 45.0 / 2) <= 1);
    QQuickItem* sep = item(QStringLiteral("ratchet_ToolSeparator"));
    auto* line = qobject_cast<QQuickItem*>(sep->property("contentItem").value<QObject*>());
    QVERIFY(line);
    QCOMPARE(QSizeF(line->width(), line->height()), QSizeF(1, 22));
    QCOMPARE(QSizeF(sep->width(), sep->height()), QSizeF(13, 28));
    moveMouseAway();
    clearFocus();
}

void UiStyleTest::scrollBarsAndViews()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();

    // The gallery page fits the window: mouse checks need their targets on
    // screen, and an overflow must fail here, not as a missed click later.
    QQuickItem* page = flickableOf(QStringLiteral("probe_pageScroll"));
    QVERIFY(page);
    QVERIFY2(page->property("contentHeight").toReal() <= page->height() + 0.5,
             qPrintable(QStringLiteral("the gallery page is %1 px high in a %2 px view")
                            .arg(page->property("contentHeight").toReal()).arg(page->height())));

    // Every ScrollView's two bars are OURS (the ratchet only sees the
    // instance the gallery declares), and the vertical one has a 10 px
    // lane of its own: content never lies under it.
    for (const char* name : { "ratchet_ScrollView", "probe_scrollExplicit", "probe_scrollFits", "probe_wheelScroll",
                              "probe_pageScroll" }) {
        QQuickItem* view = item(QLatin1String(name));
        QVERIFY2(view, name);
        const QList<QQuickItem*> bars = scrollBarsOf(view);
        QVERIFY2(bars.size() == 2, qPrintable(QStringLiteral("%1: %2 scroll bars").arg(QLatin1String(name)).arg(bars.size())));
        for (QQuickItem* bar : bars)
            QVERIFY2(bar->property("unabaraStyled").toBool(), name);
        QQuickItem* vbar = verticalBarOf(view);
        QVERIFY(vbar);
        QCOMPARE(view->property("rightPadding").toReal(), 10.0);
        QCOMPARE(view->property("availableWidth").toReal(), view->width() - 10);
        auto* flick = qobject_cast<QQuickItem*>(view->property("contentItem").value<QObject*>());
        QVERIFY(flick);
        QVERIFY2(flick->mapToItem(view, QPointF(flick->width(), 0)).x() <= vbar->x() + 0.01, name);
        QCOMPARE(vbar->width(), 10.0);
    }
    // Shown whenever the view can scroll, hidden when the content fits.
    QVERIFY(verticalBarOf(item(QStringLiteral("ratchet_ScrollView")))->isVisible());
    QVERIFY(verticalBarOf(item(QStringLiteral("probe_scrollExplicit")))->isVisible());
    QVERIFY(!verticalBarOf(item(QStringLiteral("probe_scrollFits")))->isVisible());
    for (QQuickItem* bar : scrollBarsOf(item(QStringLiteral("ratchet_ScrollView"))))
        if (bar->property("orientation").toInt() == Qt::Horizontal)
            QVERIFY2(!bar->isVisible(), "a horizontal bar with nothing to scroll");

    // The policy on a standalone bar (the export dialog switches between
    // AlwaysOn and AlwaysOff), and no fade: the thumb is simply there.
    QQuickItem* sb = item(QStringLiteral("ratchet_ScrollBar"));
    QVERIFY(sb);
    QCOMPARE(sb->implicitWidth(), 10.0);
    QCOMPARE(propertyAt(sb, { "contentItem" }, "opacity").toReal(), 1.0);
    QVERIFY(sb->isVisible());
    sb->setProperty("size", 1.0);
    settle();
    QVERIFY2(sb->isVisible(), "AlwaysOn with nothing to scroll");
    sb->setProperty("policy", 0); // AsNeeded (Qt::ScrollBarAsNeeded)
    settle();
    QVERIFY2(!sb->isVisible(), "AsNeeded with nothing to scroll");
    sb->setProperty("size", 0.3);
    settle();
    QVERIFY2(sb->isVisible(), "AsNeeded with something to scroll");
    sb->setProperty("policy", 1); // AlwaysOff
    settle();
    QVERIFY2(!sb->isVisible(), "AlwaysOff");
    sb->setProperty("policy", 2); // AlwaysOn
    settle();
    QVERIFY(sb->isVisible());

    // A wheel notch over the reserved lane still scrolls the view.
    QQuickItem* wheelView = item(QStringLiteral("probe_wheelScroll"));
    QQuickItem* wheelFlick = flickableOf(QStringLiteral("probe_wheelScroll"));
    QVERIFY(wheelView && wheelFlick);
    QVERIFY(scrollToTop(QStringLiteral("probe_wheelScroll")));
    QQuickItem* lane = verticalBarOf(wheelView);
    QVERIFY(lane && lane->isVisible());
    sendWheelAt(lane->mapToScene(QPointF(lane->width() / 2, lane->height() * 0.8)), -120);
    QTRY_VERIFY2(wheelFlick->property("contentY").toReal() > 0, "a notch over the scroll bar lane was swallowed");
    QVERIFY(scrollToTop(QStringLiteral("probe_wheelScroll")));

    // The thumb drags.
    QQuickItem* view = item(QStringLiteral("ratchet_ScrollView"));
    QQuickItem* flick = flickableOf(QStringLiteral("ratchet_ScrollView"));
    QVERIFY(scrollToTop(QStringLiteral("ratchet_ScrollView")));
    auto* thumb = qobject_cast<QQuickItem*>(verticalBarOf(view)->property("contentItem").value<QObject*>());
    QVERIFY(thumb);
    QPoint at = sceneCenter(thumb).toPoint();
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
    for (int i = 0; i < 2; ++i) {
        at += QPoint(0, 15);
        QTest::mouseMove(m_window, at);
        settle();
    }
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QVERIFY2(flick->property("contentY").toReal() > 0, "dragging the thumb did not scroll");
    QVERIFY(scrollToTop(QStringLiteral("ratchet_ScrollView")));
    moveMouseAway();
    clearFocus();
}

// The SplitView handle is a 1 px line with a grab zone around it: it
// hovers and drags from beside the line, and shows it.
void UiStyleTest::splitHandleStates()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    QQuickItem* split = item(QStringLiteral("probe_split"));
    QQuickItem* first = item(QStringLiteral("probe_splitFirst"));
    QVERIFY(split && first);
    QQuickItem* handle = splitHandleOf(split);
    QVERIFY(handle);
    QCOMPARE(handle->width(), 1.0);
    const auto colour = [&] { return hex(handle->property("color")); };
    QCOMPARE(colour(), hex(theme("border")));

    // Approach as a real pointer does (the SplitView's first hover event,
    // the enter, does not pick a handle): 8 px beside the line is outside
    // the grab zone, 3 px beside it inside.
    const QPoint outside = handle->mapToScene(QPointF(handle->width() / 2 + 8, handle->height() / 2)).toPoint();
    QTest::mouseMove(m_window, outside);
    settle();
    QTest::mouseMove(m_window, outside + QPoint(1, 0));
    settle();
    QCOMPARE(colour(), hex(theme("border")));
    QPoint at = outside - QPoint(5, 0);
    QTest::mouseMove(m_window, at);
    settle();
    QCOMPARE(colour(), hex(theme("dim")));
    const qreal widthBefore = first->width();
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QCOMPARE(colour(), hex(theme("accent")));
    for (int i = 0; i < 2; ++i) {
        at += QPoint(20, 0);
        QTest::mouseMove(m_window, at);
        settle();
    }
    QVERIFY(split->property("resizing").toBool());
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QVERIFY2(qAbs(first->width() - widthBefore - 40) <= 2,
             qPrintable(QStringLiteral("pane %1 -> %2").arg(widthBefore).arg(first->width())));
    // Drag it back.
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
    for (int i = 0; i < 2; ++i) {
        at -= QPoint(20, 0);
        QTest::mouseMove(m_window, at);
        settle();
    }
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QVERIFY(qAbs(first->width() - widthBefore) <= 2);
    moveMouseAway();
    QCOMPARE(colour(), hex(theme("border")));
}

void UiStyleTest::progressAndBusy()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QCOMPARE(m_window->property("animate").toBool(), false);

    // Determinate: a 6 px track and fill, the fill at value x the width.
    QQuickItem* bar = item(QStringLiteral("ratchet_ProgressBar"));
    QVERIFY(bar);
    auto* fill = findItem(bar, QStringLiteral("fill"));
    auto* track = findItem(bar, QStringLiteral("track"));
    QVERIFY2(fill && track, "ProgressBar without named fill / track parts");
    QCOMPARE(track->height(), 6.0);
    QCOMPARE(fill->height(), 6.0);
    QVERIFY(qAbs(fill->width() - 0.4 * track->width()) < 0.5);
    bar->setProperty("value", 0.75);
    settle();
    QVERIFY(qAbs(fill->width() - 0.75 * track->width()) < 0.5);
    bar->setProperty("value", 0.4);
    settle();

    // In a 24 px box (the video-export dialog) it stays 6 px, centred.
    QQuickItem* tall = item(QStringLiteral("probe_progressTall"));
    QVERIFY(tall);
    QCOMPARE(tall->height(), 24.0);
    for (const char* part : { "fill", "track" }) {
        QQuickItem* p = findItem(tall, QLatin1String(part));
        QVERIFY2(p, part);
        QCOMPARE(p->height(), 6.0);
        QCOMPARE(p->mapToItem(tall, QPointF(0, 0)).y(), 9.0);
    }

    // Indeterminate: a block that moves, only while the bar is shown.
    QQuickItem* indeterminate = item(QStringLiteral("probe_progressIndeterminate"));
    QVERIFY(indeterminate);
    QQuickItem* block = findItem(indeterminate, QStringLiteral("block"));
    QVERIFY(block);
    QVERIFY(!block->isVisible());
    QQuickItem* spinning = item(QStringLiteral("probe_busyRunning"));
    QQuickItem* spinner = spinning ? findItem(spinning, QStringLiteral("spinner")) : nullptr;
    QVERIFY2(spinner, "BusyIndicator without a named spinner");
    m_window->setProperty("animate", true);
    settle();
    QVERIFY(block->isVisible());
    const qreal x0 = block->x();
    QTRY_VERIFY(block->x() != x0);
    const qreal r0 = spinner->rotation();
    QTRY_VERIFY(spinner->rotation() != r0);
    // ...and both are PAINTED (moving nothing would pass the lines above;
    // the sheets never show them, animations being off there).
    {
        const QImage shot = m_window->grabWindow();
        const QColor accent = theme("accent").value<QColor>();
        QVERIFY2(inkPixels(shot, spinning, accent) >= 8,
                 qPrintable(QStringLiteral("spinner accent pixels: %1").arg(inkPixels(shot, spinning, accent))));
        QVERIFY2(inkPixels(shot, indeterminate, accent) >= 6 * 8,
                 qPrintable(QStringLiteral("indeterminate block accent pixels: %1")
                                .arg(inkPixels(shot, indeterminate, accent))));
        // Disabled: the spinner's leading dots dim like every other control.
        spinning->setEnabled(false);
        settle();
        const QImage dimmed = m_window->grabWindow();
        QVERIFY2(inkPixels(dimmed, spinning, accent) == 0, "a disabled spinner keeps its accent dots");
        QVERIFY(inkPixels(dimmed, spinning, theme("off").value<QColor>()) >= 8);
        spinning->setEnabled(true);
        settle();
    }
    const auto stillFor150ms = [](QQuickItem* it, const char* prop) {
        const QVariant a = it->property(prop);
        QTest::qWait(150);
        return it->property(prop) == a;
    };
    // Hidden: both stop.
    indeterminate->setVisible(false);
    spinning->setVisible(false);
    settle();
    QVERIFY2(stillFor150ms(block, "x"), "the indeterminate block moves while hidden");
    QVERIFY2(stillFor150ms(spinner, "rotation"), "the spinner turns while hidden");
    indeterminate->setVisible(true);
    spinning->setVisible(true);
    settle();
    const qreal x1 = block->x();
    QTRY_VERIFY(block->x() != x1);
    m_window->setProperty("animate", false);
    settle();
    QVERIFY(!block->isVisible());
    QVERIFY2(stillFor150ms(spinner, "rotation"), "the spinner turns when not running");

    // Not running: draws nothing. The clip card's 16 x 16 site gets a full
    // 16 px spinner (no padding eating it).
    auto* stoppedContent = qobject_cast<QQuickItem*>(
        item(QStringLiteral("ratchet_BusyIndicator"))->property("contentItem").value<QObject*>());
    QVERIFY(stoppedContent);
    QVERIFY(!stoppedContent->isVisible());
    QQuickItem* site = item(QStringLiteral("probe_busySite"));
    QVERIFY(site);
    QCOMPARE(QSizeF(site->width(), site->height()), QSizeF(16, 16));
    QQuickItem* siteSpinner = findItem(site, QStringLiteral("spinner"));
    QVERIFY(siteSpinner);
    QCOMPARE(QSizeF(siteSpinner->width(), siteSpinner->height()), QSizeF(16, 16));

    // Nothing left animating: two grabs 150 ms apart are identical (the
    // --shots sheets depend on it).
    moveMouseAway();
    clearFocus();
    const QImage a = m_window->grabWindow();
    QTest::qWait(150);
    const QImage b = m_window->grabWindow();
    QRect changed;
    if (a.size() == b.size())
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x)
                if (a.pixel(x, y) != b.pixel(x, y))
                    changed |= QRect(x, y, 1, 1);
    QVERIFY2(a.size() == b.size() && changed.isNull(),
             qPrintable(QStringLiteral("still animating at %1,%2 %3x%4").arg(changed.x()).arg(changed.y())
                            .arg(changed.width()).arg(changed.height())));
}

// ── chunk 3: the popup family ────────────────────────────────────────────

// The visual item of a popup (Popup / Menu / Dialog / ToolTip are QObjects):
// the parent of its background.
static QQuickItem* popupItemOf(QObject* popup)
{
    auto* bg = qobject_cast<QQuickItem*>(popup ? popup->property("background").value<QObject*>() : nullptr);
    return bg ? bg->parentItem() : nullptr;
}

static QRectF sceneRectOf(QQuickItem* it)
{
    return it ? it->mapRectToScene(QRectF(0, 0, it->width(), it->height())) : QRectF();
}

// The first Text below `root`, visible or not (a closed popup's items are
// not visible, so drawnText() cannot reach them).
static QQuickItem* firstText(QQuickItem* root)
{
    for (QQuickItem* d : descendants(root))
        if (d->inherits("QQuickText"))
            return d;
    return nullptr;
}

static QObject* returnedObject(QObject* target, const char* method)
{
    QVariant v;
    if (!QMetaObject::invokeMethod(target, method, Q_RETURN_ARG(QVariant, v)))
        return nullptr;
    return v.value<QObject*>();
}

static QQuickItem* menuItemAt(QObject* menu, int index)
{
    QQuickItem* it = nullptr;
    QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem*, it), Q_ARG(int, index));
    return it;
}

// The ratchet proves only the instances the gallery DECLARES. These are the
// objects OUR files create on their own — a missing or Basic-resolving
// reference inside a style file would leave them Basic's, unseen by it.
void UiStyleTest::nestedDefaultsAreOurs()
{
    // Dialog: the default footer (standardButtons on the Dialog, as main.qml
    // does), its standard buttons, the title label.
    QObject* dialog = find(QStringLiteral("probe_dialogDefault"));
    QVERIFY(dialog);
    QObject* footer = dialog->property("footer").value<QObject*>();
    QVERIFY(footer && footer->inherits("QQuickDialogButtonBox"));
    QVERIFY2(footer->property("unabaraStyled").toBool(), "Dialog's default footer is not our DialogButtonBox");
    for (const char* which : { "okButton", "cancelButton" }) {
        QObject* button = returnedObject(dialog, which);
        QVERIFY2(button, which);
        QVERIFY2(button->property("unabaraStyled").toBool(), which);
        QVERIFY2((button->property("focusPolicy").toInt() & int(Qt::StrongFocus)) == int(Qt::StrongFocus), which);
    }
    auto* header = qobject_cast<QQuickItem*>(dialog->property("header").value<QObject*>());
    QVERIFY(header);
    QQuickItem* titleLabel = firstText(header);
    QVERIFY2(titleLabel && titleLabel->property("unabaraStyled").toBool(), "the dialog title is not our Label");
    QCOMPARE(titleLabel->property("text").toString(), QStringLiteral("Export"));

    // Menu: the rows the delegate makes (an Action, a submenu).
    QObject* menu = find(QStringLiteral("ratchet_Menu"));
    QVERIFY(menu);
    QQuickItem* actionRow = menuItemAt(menu, 4);
    QQuickItem* subMenuRow = menuItemAt(menu, 5);
    QVERIFY(actionRow && subMenuRow);
    QCOMPARE(actionRow->property("text").toString(), QStringLiteral("From an Action"));
    QVERIFY2(actionRow->property("unabaraStyled").toBool(), "Menu.delegate is not our MenuItem");
    QVERIFY2(subMenuRow->property("unabaraStyled").toBool(), "a submenu's row is not our MenuItem");
    QObject* subMenu = subMenuRow->property("subMenu").value<QObject*>();
    QVERIFY(subMenu);
    QVERIFY2(subMenu->property("unabaraStyled").toBool(), "the submenu is not our Menu");

    // The ONE instance behind every attached ToolTip.* in the app.
    QObject* tipButton = find(QStringLiteral("probe_tipButton"));
    QVERIFY(tipButton);
    QObject* shared = tipButton->property("sharedTip").value<QObject*>();
    QVERIFY(shared);
    QVERIFY2(shared->property("unabaraStyled").toBool(), "the shared attached ToolTip is not ours");
    QCOMPARE(shared->property("popupType").toInt(), 0);
}

// The attached form (~150 app sites): ours, themed and re-themed live while
// shown, wrapped at the width cap, above its item — and never moving focus:
// a SpinBox value half-typed elsewhere stays pending (it commits on focus
// loss, so a tooltip that took focus would apply it behind the user's back).
void UiStyleTest::attachedToolTips()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    QQuickItem* button = item(QStringLiteral("probe_tipButton"));
    QQuickItem* longButton = item(QStringLiteral("probe_tipLong"));
    QVERIFY(button && longButton);
    QObject* tip = button->property("sharedTip").value<QObject*>();
    QVERIFY(tip);
    QVERIFY(!tip->property("visible").toBool());

    QQuickItem* mapped = item(QStringLiteral("probe_spinMapped"));
    QVERIFY(mapped);
    QObject* field = mapped->property("contentItem").value<QObject*>();
    m_window->setProperty("mappedBacking", 270);
    settle();
    const QString typed = QStringLiteral("4") + QLocale().decimalPoint() + QStringLiteral("5");
    typeInto(mapped, typed);
    QQuickItem* const focusBefore = m_window->activeFocusItem();
    QCOMPARE(static_cast<QObject*>(focusBefore), field);
    const auto stillPending = [&](const char* where) {
        QVERIFY2(m_window->activeFocusItem() == focusBefore, where);
        QVERIFY2(field->property("text").toString() == typed, where);
        QVERIFY2(mapped->property("value").toInt() == 270, where);
    };

    // Hover (two moves: the first event is only the enter): shown after the
    // site's delay, above the button and centred on it.
    const QPoint at = sceneCenter(button).toPoint();
    QTest::mouseMove(m_window, at - QPoint(2, 0));
    QTest::mouseMove(m_window, at);
    QTRY_VERIFY(tip->property("opened").toBool());
    QCOMPARE(tip->property("text").toString(), QStringLiteral("Attached ToolTip (the form the app uses)"));
    stillPending("short tip shown");
    if (QTest::currentTestFailed())
        return;
    const QRectF tipRect = sceneRectOf(popupItemOf(tip));
    const QRectF buttonRect = sceneRectOf(button);
    QVERIFY2(qAbs(tipRect.bottom() - (buttonRect.top() - 3)) <= 0.5,
             qPrintable(QStringLiteral("tip bottom %1, button top %2").arg(tipRect.bottom()).arg(buttonRect.top())));
    // Centred on the button — or, should the button ever sit near a window
    // edge (the gallery row it is in wraps with the font), pushed inside by
    // the tip's 6 px margins.
    const qreal centredX = buttonRect.center().x() - tipRect.width() / 2;
    const qreal expectedX = qBound(6.0, centredX, m_window->width() - tipRect.width() - 6.0);
    QVERIFY2(qAbs(tipRect.x() - expectedX) <= 1,
             qPrintable(QStringLiteral("tip x %1, expected %2 (button centre %3)")
                            .arg(tipRect.x()).arg(expectedX).arg(buttonRect.center().x())));

    // Re-themed live while shown, in every combination.
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString id = c.look + QLatin1Char('-') + c.scheme;
        QVERIFY2(tip->property("visible").toBool(), qPrintable(id));
        QVERIFY2(hex(propertyAt(tip, { "background" }, "color")) == hex(theme("panel")), qPrintable(id));
        QVERIFY2(hex(propertyAt(tip, { "background", "border" }, "color")) == hex(theme("ctlBorder")), qPrintable(id));
        QVERIFY2(hex(propertyAt(tip, { "contentItem" }, "color")) == hex(theme("text")), qPrintable(id));
        QCOMPARE(propertyAt(tip, { "background" }, "radius").toReal(), theme("radius").toReal());
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    stillPending("after the switches");

    // A sentence-long tip with no site delay: shown at once, wrapped at the
    // 320 px cap instead of running across the window.
    const QPoint longAt = sceneCenter(longButton).toPoint();
    QTest::mouseMove(m_window, longAt - QPoint(2, 0));
    QTest::mouseMove(m_window, longAt);
    QTRY_VERIFY(tip->property("visible").toBool()
                && tip->property("text").toString().startsWith(QLatin1String("A long attached tooltip")));
    auto* text = qobject_cast<QQuickItem*>(tip->property("contentItem").value<QObject*>());
    QVERIFY(text);
    QVERIFY2(text->width() <= 320.0, qPrintable(QString::number(text->width())));
    QVERIFY2(text->property("lineCount").toInt() > 1, "the long tip did not wrap");
    QVERIFY2(popupItemOf(tip)->width() <= 320.0 + 16 + 0.5, qPrintable(QString::number(popupItemOf(tip)->width())));
    // Wholly inside the window.
    QVERIFY(QRectF(0, 0, m_window->width(), m_window->height()).contains(sceneRectOf(popupItemOf(tip))));
    stillPending("long tip shown");

    moveMouseAway();
    QTRY_VERIFY(!tip->property("visible").toBool());
    stillPending("tip hidden");
    m_window->setProperty("mappedBacking", 200);
    clearFocus();
    m_window->setProperty("mappedBacking", 200);
    settle();
}

// The gallery menu: popup-family surface, 28 px rows that highlight under
// the mouse and the keyboard (accent + textOnAccent), a disabled row that
// never does, the check / submenu glyphs in reserved room, keyboard
// navigation — and focus taken on OPEN, so a value half-typed in a SpinBox
// is committed before any row's onTriggered runs (the clip card's menu
// opens from a MouseArea, which takes no focus by itself).
void UiStyleTest::menuRowsKeysAndFocus()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    QObject* menu = find(QStringLiteral("ratchet_Menu"));
    QQuickItem* mapped = item(QStringLiteral("probe_spinMapped"));
    QVERIFY(menu && mapped);
    const QString dp = QLocale().decimalPoint();
    const auto openMenu = [&] {
        QMetaObject::invokeMethod(m_window, "openMenu");
        return QTest::qWaitFor([&] { return menu->property("opened").toBool(); }, 3000);
    };
    const auto closeMenu = [&] {
        QMetaObject::invokeMethod(menu, "close");
        return QTest::qWaitFor([&] { return !menu->property("visible").toBool(); }, 3000);
    };

    // 1. Focus on open: the typed value is committed by the opening itself.
    m_window->setProperty("mappedBacking", 260);
    settle();
    typeInto(mapped, QStringLiteral("3") + dp + QStringLiteral("5"));
    QCOMPARE(mapped->property("value").toInt(), 260);
    QVERIFY(openMenu());
    QCOMPARE(mapped->property("value").toInt(), 35);
    QQuickItem* popupItem = popupItemOf(menu);
    QVERIFY(popupItem);
    QVERIFY2(m_window->activeFocusItem() && (m_window->activeFocusItem() == popupItem
                                             || popupItem->isAncestorOf(m_window->activeFocusItem())),
             "the open menu does not hold focus");

    // An item of THIS window, inside it.
    QCOMPARE(menu->property("popupType").toInt(), 0);
    QCOMPARE(popupItem->window(), static_cast<QQuickWindow*>(m_window));
    QVERIFY(QRectF(0, 0, m_window->width(), m_window->height()).contains(sceneRectOf(popupItem)));

    // Geometry: 28 px rows, 9 px separator, as wide as the widest row
    // (+ the 1 px edge each side), 4 px top/bottom room for the corners.
    qreal widest = 0;
    for (int i = 0; i < 6; ++i) {
        QQuickItem* r = menuItemAt(menu, i);
        QVERIFY(r);
        if (r->inherits("QQuickMenuSeparator")) {
            QCOMPARE(r->height(), 9.0);
            continue;
        }
        QCOMPARE(r->height(), theme("ctlHeight").toReal());
        widest = std::max(widest, r->implicitWidth());
    }
    QCOMPARE(menu->property("width").toReal(), std::ceil(widest) + 2);
    QCOMPARE(menu->property("topPadding").toReal(), 4.0);
    QCOMPARE(menu->property("bottomPadding").toReal(), 4.0);

    // Checkable row: the check glyph, in room of its own (not under the text).
    QQuickItem* checkable = item(QStringLiteral("probe_menuCheckable"));
    QVERIFY(checkable);
    auto* check = qobject_cast<QQuickItem*>(checkable->property("indicator").value<QObject*>());
    auto* checkText = qobject_cast<QQuickItem*>(checkable->property("contentItem").value<QObject*>());
    QVERIFY(check && checkText);
    QVERIFY(check->isVisible() && check->inherits("QQuickShape"));
    QVERIFY2(checkText->x() >= check->x() + check->width(),
             qPrintable(QStringLiteral("text at %1, check ends at %2").arg(checkText->x()).arg(check->x() + check->width())));
    // Submenu row: the arrow, at the right, clear of the text.
    QQuickItem* subRow = menuItemAt(menu, 5);
    auto* arrow = qobject_cast<QQuickItem*>(subRow->property("arrow").value<QObject*>());
    auto* subText = qobject_cast<QQuickItem*>(subRow->property("contentItem").value<QObject*>());
    QVERIFY(arrow && subText && arrow->isVisible() && arrow->inherits("QQuickShape"));
    QVERIFY(subText->x() + subText->width() <= arrow->x());

    // 2. Mouse: hover highlights (accent + textOnAccent), press darkens,
    // the disabled row never highlights; release triggers with the value
    // committed on open.
    QQuickItem* first = item(QStringLiteral("ratchet_MenuItem"));
    QQuickItem* disabled = item(QStringLiteral("probe_menuDisabled"));
    QVERIFY(first && disabled);
    const auto fill = [](QQuickItem* r) { return hex(propertyAt(r, { "background" }, "color")); };
    const auto ink = [](QQuickItem* r) { return hex(propertyAt(r, { "contentItem", "@text" }, "color")); };
    QPoint at = sceneCenter(disabled).toPoint();
    QTest::mouseMove(m_window, at - QPoint(2, 0));
    QTest::mouseMove(m_window, at);
    settle();
    QVERIFY(!disabled->property("highlighted").toBool());
    QCOMPARE(ink(disabled), hex(theme("off")));
    at = sceneCenter(first).toPoint();
    QTest::mouseMove(m_window, at - QPoint(2, 0));
    QTest::mouseMove(m_window, at);
    settle();
    QVERIFY(first->property("highlighted").toBool());
    QCOMPARE(fill(first), hex(theme("accent")));
    QCOMPARE(ink(first), hex(theme("textOnAccent")));
    QVERIFY(contrast(theme("accent").value<QColor>(), theme("textOnAccent").value<QColor>()) >= 4.5);
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QCOMPARE(fill(first), hex(theme("accentPressed")));
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QCOMPARE(first->property("seenOnTrigger").toInt(), 35);
    moveMouseAway();

    // Negative control: a menu that does NOT take focus leaves the typed
    // value pending when it opens (so the check above is the style's
    // and Qt's focus doing the work, not something else).
    m_window->setProperty("mappedBacking", 265);
    settle();
    typeInto(mapped, QStringLiteral("2") + dp + QStringLiteral("5"));
    menu->setProperty("focus", false);
    QVERIFY(openMenu());
    QCOMPARE(mapped->property("value").toInt(), 265);
    QVERIFY(closeMenu());
    menu->setProperty("focus", true);
    clearFocus();

    // 3. Keyboard: Down / Up skip the separator and the disabled row,
    // Return triggers (a checkable row toggles), Escape closes.
    QVERIFY(openMenu());
    QCOMPARE(menu->property("currentIndex").toInt(), -1);
    QTest::keyClick(m_window, Qt::Key_Down);
    QTest::keyClick(m_window, Qt::Key_Down);
    settle();
    QCOMPARE(menu->property("currentIndex").toInt(), 1);
    QVERIFY(checkable->property("highlighted").toBool());
    QCOMPARE(ink(checkable), hex(theme("textOnAccent")));
    QCOMPARE(hex(check->property("color")), hex(theme("textOnAccent")));
    QTest::keyClick(m_window, Qt::Key_Down);
    settle();
    QCOMPARE(menu->property("currentIndex").toInt(), 4);
    QTest::keyClick(m_window, Qt::Key_Up);
    settle();
    QCOMPARE(menu->property("currentIndex").toInt(), 1);
    QTest::keyClick(m_window, Qt::Key_Return);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QCOMPARE(checkable->property("checked").toBool(), false);
    checkable->setProperty("checked", true);
    QVERIFY(openMenu());
    QTest::keyClick(m_window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());

    m_window->setProperty("mappedBacking", 200);
    moveMouseAway();
    clearFocus();
}

// Dialogs: centred in the WINDOW by default (also after a resize), a site's
// own position or anchors.centerIn winning silently; the modal scrim; the
// fixed title strip and no empty bands; the explicit contentHeight the
// export dialog sets honoured (the Qt 6.10 size formula collapses it on
// 6.8); OUR right-aligned buttons — and a click on OK commits a value
// half-typed in a SpinBox BEFORE onAccepted reads it.
void UiStyleTest::dialogsCentreAndCommit()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    const qsizetype warningsBefore = g_warnings.size();
    QObject* dialog = find(QStringLiteral("probe_dialogDefault"));
    QQuickItem* spin = item(QStringLiteral("probe_dialogSpin"));
    QVERIFY(dialog && spin);
    const auto open = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "open");
        return QTest::qWaitFor([d] { return d->property("opened").toBool(); }, 3000);
    };
    const auto closed = [](QObject* d) {
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };
    const auto centredInWindow = [&](QObject* d) {
        const QPointF c = sceneRectOf(popupItemOf(d)).center();
        return qAbs(c.x() - m_window->width() / 2.0) <= 1 && qAbs(c.y() - m_window->height() / 2.0) <= 1;
    };

    QVERIFY(open(dialog));
    QVERIFY2(centredInWindow(dialog),
             qPrintable(QStringLiteral("dialog at %1,%2").arg(sceneRectOf(popupItemOf(dialog)).x())
                            .arg(sceneRectOf(popupItemOf(dialog)).y())));
    // ...whole pixels (a half-pixel position blurs the edge and the text).
    QCOMPARE(popupItemOf(dialog)->x(), std::round(popupItemOf(dialog)->x()));
    QCOMPARE(popupItemOf(dialog)->y(), std::round(popupItemOf(dialog)->y()));
    // ...and still after the window is resized.
    const QSize windowSize = m_window->size();
    m_window->resize(1500, 900);
    QTRY_COMPARE(m_window->height(), 900);
    QTRY_VERIFY2(centredInWindow(dialog), "not centred after a resize");
    m_window->resize(windowSize);
    QTRY_COMPARE(m_window->size(), windowSize);
    settle();

    // The modal scrim: one veil over the window, in Theme.scrim.
    QQuickItem* overlay = popupItemOf(dialog)->parentItem();
    QVERIFY(overlay && overlay->inherits("QQuickOverlay"));
    QStringList veils;
    for (QQuickItem* child : overlay->childItems())
        if (child != popupItemOf(dialog) && child->isVisible() && child->property("color").isValid())
            veils << hexWithAlpha(child->property("color"));
    QCOMPARE(veils, QStringList{ hexWithAlpha(theme("scrim")) });

    // Size: the explicit contentHeight (120) + 2 x 12 padding + the 42 px
    // title strip + the 52 px button row; the content gets its 120 px.
    QCOMPARE(dialog->property("implicitHeaderHeight").toReal(), 42.0);
    QCOMPARE(dialog->property("implicitFooterHeight").toReal(), 52.0);
    QCOMPARE(dialog->property("implicitHeight").toReal(), 120.0 + 24 + 42 + 52);
    QCOMPARE(propertyAt(dialog, { "contentItem" }, "height").toReal(), 120.0);

    // The footer: OUR buttons, 28 px, natural width, right-aligned, the
    // accept-role one highlighted.
    QObject* footer = dialog->property("footer").value<QObject*>();
    QVERIFY(footer && footer->property("visible").toBool());
    auto* ok = qobject_cast<QQuickItem*>(returnedObject(dialog, "okButton"));
    auto* cancel = qobject_cast<QQuickItem*>(returnedObject(dialog, "cancelButton"));
    QVERIFY(ok && cancel);
    auto* footerItem = qobject_cast<QQuickItem*>(footer);
    for (QQuickItem* b : { ok, cancel }) {
        QCOMPARE(b->height(), 28.0);
        QCOMPARE(b->width(), b->implicitWidth());
    }
    const qreal rightmost = std::max(ok->mapToItem(footerItem, QPointF(ok->width(), 0)).x(),
                                     cancel->mapToItem(footerItem, QPointF(cancel->width(), 0)).x());
    QCOMPARE(rightmost, footerItem->width() - 12);
    {
        QQuickItem* left = ok->mapToItem(footerItem, QPointF(0, 0)).x() < cancel->mapToItem(footerItem, QPointF(0, 0)).x()
                               ? ok : cancel;
        QQuickItem* right = left == ok ? cancel : ok;
        QCOMPARE(right->mapToItem(footerItem, QPointF(0, 0)).x() - left->mapToItem(footerItem, QPointF(left->width(), 0)).x(),
                 8.0);
    }
    QCOMPARE(ok->property("highlighted").toBool(), true);
    QCOMPARE(cancel->property("highlighted").toBool(), false);

    // OK commits the typed value before onAccepted reads it...
    typeInto(spin, QStringLiteral("60"));
    QCOMPARE(spin->property("value").toInt(), 30);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(ok).toPoint());
    QVERIFY(closed(dialog));
    QCOMPARE(dialog->property("seenOnAccept").toInt(), 60);
    QCOMPARE(spin->property("value").toInt(), 60);
    // ...negative control: an OK button that takes focus only from the
    // keyboard (Qt's own default on macOS) lets onAccepted read the old one.
    spin->setProperty("value", 30);
    QVERIFY(open(dialog));
    const QVariant policy = ok->property("focusPolicy");
    ok->setProperty("focusPolicy", int(Qt::TabFocus));
    typeInto(spin, QStringLiteral("45"));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(ok).toPoint());
    QVERIFY(closed(dialog));
    QCOMPARE(dialog->property("seenOnAccept").toInt(), 30);
    ok->setProperty("focusPolicy", policy);
    spin->setProperty("value", 30);
    moveMouseAway();
    clearFocus();

    // A site's own x / y wins (window-relative), no title strip lost, and
    // no empty button band without buttons.
    QObject* siteXY = find(QStringLiteral("probe_dialogSiteXY"));
    QVERIFY(siteXY);
    QVERIFY(open(siteXY));
    QCOMPARE(sceneRectOf(popupItemOf(siteXY)).topLeft(), QPointF(40, 60));
    QCOMPARE(siteXY->property("implicitHeaderHeight").toReal(), 42.0);
    QCOMPARE(propertyAt(siteXY, { "footer" }, "visible").toBool(), false);
    const qreal siteContent = siteXY->property("contentHeight").toReal();
    QCOMPARE(siteXY->property("implicitHeight").toReal(), siteContent + 24 + 42);
    QMetaObject::invokeMethod(siteXY, "close");
    QVERIFY(closed(siteXY));

    // WhatsNewDialog's form (anchors.centerIn: parent) still centres, and
    // an empty title draws no strip.
    QObject* centerIn = find(QStringLiteral("probe_dialogCenterIn"));
    QVERIFY(centerIn);
    QVERIFY(open(centerIn));
    QVERIFY2(centredInWindow(centerIn), "anchors.centerIn site not centred");
    QCOMPARE(centerIn->property("implicitHeaderHeight").toReal(), 0.0);
    QCOMPARE(propertyAt(centerIn, { "header" }, "visible").toBool(), false);
    const qreal centerContent = centerIn->property("contentHeight").toReal();
    QCOMPARE(centerIn->property("implicitHeight").toReal(), centerContent + 24);
    QMetaObject::invokeMethod(centerIn, "close");
    QVERIFY(closed(centerIn));

    // None of the site forms produced a warning (positioner conflicts).
    QVERIFY2(g_warnings.size() == warningsBefore, qPrintable(g_warnings.mid(warningsBefore).join(QLatin1Char('\n'))));
    moveMouseAway();
    clearFocus();
}

// Return / keypad Enter in a dialog = a click on its accept button (the
// highlighted Accept / Yes one), when that button is enabled — from the
// opening on, from a check box, after a Tab. A control that uses Return
// itself keeps it and the dialog does NOT also accept: a field whose
// onAccepted accepts (the Save-preset name: ONE accept), a SpinBox
// committing typed text, an open ComboBox list, a focused button that is
// not the accept one. A held Return (auto-repeat) accepts nothing; a dialog
// without an accept button (Cancel only: the progress dialogs) ignores it.
void UiStyleTest::dialogReturnPressesTheAcceptButton()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    const qsizetype warningsBefore = g_warnings.size();
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 0; y: 0; width: 10; height: 10
    property alias form: form
    property alias cancelOnly: cancelOnly
    Dialog {
        id: form
        title: "Form"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        property int acceptedCount: 0
        property int rejectedCount: 0
        onAccepted: acceptedCount++
        onRejected: rejectedCount++
        function okButton() { return standardButton(Dialog.Ok) }
        function cancelButton() { return standardButton(Dialog.Cancel) }
        Column {
            spacing: 4
            TextField { objectName: "field"; width: 200; onAccepted: form.accept() }
            SpinBox { objectName: "spin"; editable: true; from: 1; to: 99; value: 5 }
            ComboBox { objectName: "combo"; model: ["one", "two", "three"] }
            CheckBox { objectName: "check"; text: "Remember" }
            Button { objectName: "other"; text: "Other" }
        }
    }
    Dialog {
        id: cancelOnly
        title: "Working"
        modal: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.Cancel
        property int rejectedCount: 0
        onRejected: rejectedCount++
        function cancelButton() { return standardButton(Dialog.Cancel) }
        property bool extraLine: false
        Column {
            width: parent.width
            Label { text: "Busy" }
            Label { text: "One more line"; visible: cancelOnly.extraLine }
        }
    }
}
)QML"));
    QVERIFY(probe);
    QObject* form = probe->property("form").value<QObject*>();
    QObject* cancelOnly = probe->property("cancelOnly").value<QObject*>();
    QVERIFY(form && cancelOnly);
    QQuickItem* content = form->property("contentItem").value<QQuickItem*>();
    QQuickItem* field = findItem(content, QStringLiteral("field"));
    QQuickItem* spin = findItem(content, QStringLiteral("spin"));
    QQuickItem* combo = findItem(content, QStringLiteral("combo"));
    QQuickItem* check = findItem(content, QStringLiteral("check"));
    QQuickItem* other = findItem(content, QStringLiteral("other"));
    auto* ok = qobject_cast<QQuickItem*>(returnedObject(form, "okButton"));
    auto* cancel = qobject_cast<QQuickItem*>(returnedObject(form, "cancelButton"));
    QVERIFY(field && spin && combo && check && other && ok && cancel);
    const auto open = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "open");
        const bool up = QTest::qWaitFor([d] { return d->property("opened").toBool(); }, 3000);
        settle();
        return up;
    };
    const auto isOpen = [](QObject* d) { return d->property("visible").toBool(); };
    const auto closed = [](QObject* d) {
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };
    const auto accepted = [form] { return form->property("acceptedCount").toInt(); };
    const auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(m_window, k, m);
        settle();
    };
    const auto shut = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "close");
        QVERIFY(closed(d));
    };

    // Return right at the opening (nothing focused by hand), then keypad
    // Enter: each accepts once.
    QVERIFY(open(form));
    key(Qt::Key_Return);
    QVERIFY2(closed(form), "Return at the opening does not accept");
    QCOMPARE(accepted(), 1);
    QVERIFY(open(form));
    key(Qt::Key_Enter, Qt::KeypadModifier);
    QVERIFY2(closed(form), "keypad Enter does not accept");
    QCOMPARE(accepted(), 2);
    // From a check box (Return is not its key): accepts.
    QVERIFY(open(form));
    check->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Return);
    QVERIFY2(closed(form), "Return on a check box does not accept");
    QCOMPARE(accepted(), 3);
    // A field whose onAccepted accepts the dialog: ONE accept, not two.
    QVERIFY(open(form));
    field->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_X);
    key(Qt::Key_Return);
    QVERIFY(closed(form));
    QCOMPARE(accepted(), 4);
    // A SpinBox commits its typed text on Return; the dialog stays.
    QVERIFY(open(form));
    typeInto(spin, QStringLiteral("42"));
    key(Qt::Key_Return);
    QCOMPARE(spin->property("value").toInt(), 42);
    QVERIFY2(isOpen(form), "Return in a SpinBox also accepted the dialog");
    QCOMPARE(accepted(), 4);
    // An open ComboBox list takes Return (it picks the row); the dialog stays.
    combo->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QObject* list = combo->property("popup").value<QObject*>();
    QVERIFY(list);
    QMetaObject::invokeMethod(list, "open");
    QTRY_VERIFY(list->property("opened").toBool());
    key(Qt::Key_Down);
    key(Qt::Key_Return);
    QTRY_VERIFY(!list->property("visible").toBool());
    QCOMPARE(combo->property("currentIndex").toInt(), 1);
    QVERIFY2(isOpen(form), "Return in an open ComboBox list also accepted the dialog");
    QCOMPARE(accepted(), 4);
    // A focused button that is not the accept one: Return does not accept
    // (Cancel, or any other button of the content).
    for (QQuickItem* b : { cancel, other }) {
        b->forceActiveFocus(Qt::TabFocusReason);
        settle();
        key(Qt::Key_Return);
        QVERIFY2(isOpen(form), qPrintable(QStringLiteral("Return on the focused %1 accepted the dialog")
                                              .arg(b->property("text").toString())));
    }
    QCOMPARE(accepted(), 4);
    QCOMPARE(form->property("rejectedCount").toInt(), 0);
    // The accept button disabled: nothing.
    ok->setEnabled(false);
    check->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Return);
    QVERIFY2(isOpen(form), "Return accepted through a disabled OK");
    ok->setEnabled(true);
    // A held Return (auto-repeat) accepts nothing. The repeated press goes
    // the window system's way (QTest::simulateEvent), as a real key does:
    // an event sent straight to the window never reaches a Shortcut, and
    // the check would pass whatever the Shortcut's autoRepeat says.
    const auto heldReturn = [&] {
        QTest::simulateEvent(m_window, true, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"), true);
        QTest::simulateEvent(m_window, false, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"), true);
        settle();
    };
    heldReturn();
    QVERIFY2(isOpen(form), "an auto-repeated Return accepted the dialog");
    QCOMPARE(accepted(), 4);
    // ...also with the keyboard on OK itself (the footer's own handling).
    ok->forceActiveFocus(Qt::TabFocusReason);
    settle();
    heldReturn();
    QVERIFY2(isOpen(form), "an auto-repeated Return on OK accepted the dialog");
    QCOMPARE(accepted(), 4);
    shut(form);
    QCOMPARE(accepted(), 4);

    // No accept button (Cancel only): Return neither cancels nor closes,
    // at the opening or on the focused Cancel.
    auto* onlyCancel = qobject_cast<QQuickItem*>(returnedObject(cancelOnly, "cancelButton"));
    QVERIFY(onlyCancel);
    QVERIFY(open(cancelOnly));
    key(Qt::Key_Return);
    key(Qt::Key_Enter, Qt::KeypadModifier);
    QVERIFY2(isOpen(cancelOnly), "Return closed a dialog without an accept button");
    onlyCancel->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Return);
    QVERIFY2(isOpen(cancelOnly), "Return on the focused Cancel closed the dialog");
    QCOMPARE(cancelOnly->property("rejectedCount").toInt(), 0);
    // The dialog still sizes to its content's single child, also when that
    // child grows (the video progress dialog's batch line): a first version
    // of the Return handling replaced the content item and lost this.
    const qreal before = cancelOnly->property("height").toReal();
    cancelOnly->setProperty("extraLine", true);
    settle();
    QVERIFY2(cancelOnly->property("height").toReal() > before, "the dialog does not grow with its content");
    cancelOnly->setProperty("extraLine", false);
    settle();
    QCOMPARE(cancelOnly->property("height").toReal(), before);
    shut(cancelOnly);

    QVERIFY2(g_warnings.size() == warningsBefore, qPrintable(g_warnings.mid(warningsBefore).join(QLatin1Char('\n'))));
    moveMouseAway();
    clearFocus();
}

// At EVERY opening the keyboard focus is on the accept button, with the
// focus ring showing (a keyboard focus reason) — not on the button that
// had it when the dialog last closed; Return then accepts exactly once.
// A dialog without an enabled accept button keeps the focus off its
// buttons: an accidental Space or Return must not press Cancel (the
// progress dialogs).
void UiStyleTest::dialogOpensWithItsAcceptButtonFocused()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("light"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    const qsizetype warningsBefore = g_warnings.size();
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 0; y: 0; width: 10; height: 10
    property alias form: form
    property alias cancelOnly: cancelOnly
    Dialog {
        id: form
        title: "Form"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        property int acceptedCount: 0
        onAccepted: acceptedCount++
        function okButton() { return standardButton(Dialog.Ok) }
        function cancelButton() { return standardButton(Dialog.Cancel) }
        CheckBox { objectName: "check"; text: "Remember" }
    }
    Dialog {
        id: cancelOnly
        title: "Working"
        modal: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.Cancel
        property int rejectedCount: 0
        onRejected: rejectedCount++
        function cancelButton() { return standardButton(Dialog.Cancel) }
        Label { text: "Busy" }
    }
}
)QML"));
    QVERIFY(probe);
    QObject* form = probe->property("form").value<QObject*>();
    QObject* cancelOnly = probe->property("cancelOnly").value<QObject*>();
    QVERIFY(form && cancelOnly);
    auto* ok = qobject_cast<QQuickItem*>(returnedObject(form, "okButton"));
    auto* cancel = qobject_cast<QQuickItem*>(returnedObject(form, "cancelButton"));
    auto* onlyCancel = qobject_cast<QQuickItem*>(returnedObject(cancelOnly, "cancelButton"));
    QVERIFY(ok && cancel && onlyCancel);
    const auto open = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "open");
        const bool up = QTest::qWaitFor([d] { return d->property("opened").toBool(); }, 3000);
        settle();
        return up;
    };
    const auto shut = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "close");
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };
    const auto focusName = [&] {
        QQuickItem* f = m_window->activeFocusItem();
        return f ? QStringLiteral("%1 \"%2\"").arg(QLatin1String(f->metaObject()->className()), f->property("text").toString())
                 : QStringLiteral("nothing");
    };

    for (int round = 0; round < 2; ++round) {
        QVERIFY(open(form));
        QVERIFY2(m_window->activeFocusItem() == ok, qPrintable(QStringLiteral("round %1: the focus at the opening is on %2, not OK")
                                                                   .arg(round).arg(focusName())));
        QVERIFY2(ok->property("visualFocus").toBool(), "OK has the focus but no focus ring (not a keyboard focus reason)");
        // The user moves on (Tab to Cancel), the dialog closes: the next
        // opening must not start on Cancel.
        cancel->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY(shut(form));
    }
    // Focus on OK: Return accepts once.
    QVERIFY(open(form));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QTRY_VERIFY(!form->property("visible").toBool());
    QCOMPARE(form->property("acceptedCount").toInt(), 1);
    // OK clicked with the MOUSE last time (it kept the focus, from a mouse
    // reason): the next opening still shows the ring on it.
    QVERIFY(open(form));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(ok).toPoint());
    settle();
    QTRY_VERIFY(!form->property("visible").toBool());
    QCOMPARE(form->property("acceptedCount").toInt(), 2);
    QVERIFY(open(form));
    QVERIFY2(m_window->activeFocusItem() == ok && ok->property("visualFocus").toBool(),
             qPrintable(QStringLiteral("after a mouse click on OK, the next opening has the focus on %1 (ring: %2)")
                            .arg(focusName()).arg(ok->property("visualFocus").toBool())));
    QVERIFY(shut(form));
    moveMouseAway();
    // OK disabled: the focus stays off both buttons.
    ok->setEnabled(false);
    QVERIFY(open(form));
    QVERIFY2(m_window->activeFocusItem() != ok && m_window->activeFocusItem() != cancel,
             qPrintable(QStringLiteral("OK disabled: the focus at the opening is on ") + focusName()));
    QVERIFY(shut(form));
    ok->setEnabled(true);

    // Opened while ANOTHER window has the keyboard (the real app: Qt's own
    // file dialog, closing, after which the import raises the error box or
    // the dive list): the window's activation then hands the focus back with
    // its own reason, which shows no ring — the dialog gives it back with a
    // keyboard reason (pass L, L0).
    {
        QWindow other;
        other.setGeometry(0, 0, 40, 40);
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        QVERIFY(open(form));
        m_window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(m_window));
        settle();
        QVERIFY2(m_window->activeFocusItem() == ok && ok->property("visualFocus").toBool(),
                 qPrintable(QStringLiteral("opened behind another window: the focus is on %1 (ring: %2)")
                                .arg(focusName()).arg(ok->property("visualFocus").toBool())));
        QVERIFY(shut(form));
        other.hide();
        QVERIFY(requireActiveWindow());
    }
    // The same, with the reason a Wayland compositor's activation carries:
    // Qt's Wayland plugin hands the focus back with OtherFocusReason, not
    // ActiveWindowFocusReason (xcb, offscreen, which the round above gets).
    // The offscreen platform never produces it, so the round reports the
    // focus change itself, the way a platform plugin does (a QPA header:
    // compiled in when Qt's private Gui module is there — always in CI).
#ifdef UNABARA_TEST_HAS_QPA
    {
        QWindow other;
        other.setGeometry(0, 0, 40, 40);
        other.show();
        other.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        QVERIFY(open(form));
        QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(m_window, Qt::OtherFocusReason);
        QVERIFY(QTest::qWaitForWindowActive(m_window));
        settle();
        QVERIFY2(m_window->activeFocusItem() == ok && ok->property("visualFocus").toBool(),
                 qPrintable(QStringLiteral("focus handed back with OtherFocusReason (Wayland): the focus is on %1 (ring: %2)")
                                .arg(focusName()).arg(ok->property("visualFocus").toBool())));
        QVERIFY(shut(form));
        other.hide();
        QVERIFY(requireActiveWindow());
    }
#endif

    // Cancel only: never on Cancel at the opening, even after the user gave
    // it the focus last time; Space then presses nothing.
    for (int round = 0; round < 2; ++round) {
        QVERIFY(open(cancelOnly));
        QVERIFY2(m_window->activeFocusItem() != onlyCancel, qPrintable(QStringLiteral("round %1: Cancel has the focus at the opening").arg(round)));
        QTest::keyClick(m_window, Qt::Key_Space);
        settle();
        QVERIFY2(cancelOnly->property("visible").toBool(), "Space at the opening closed a Cancel-only dialog");
        QCOMPARE(cancelOnly->property("rejectedCount").toInt(), 0);
        onlyCancel->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY(shut(cancelOnly));
    }

    QVERIFY2(g_warnings.size() == warningsBefore, qPrintable(g_warnings.mid(warningsBefore).join(QLatin1Char('\n'))));
    moveMouseAway();
    clearFocus();
}

// `keyboardDefault: false` (the update notice, which opens by itself): at
// EVERY opening the focus is in the dialog but on no button, and Return,
// keypad Enter and Space press nothing — also with the focus on a control
// of the content, where a dialog with a keyboard default accepts. A button
// the user has moved onto himself takes Return as everywhere.
void UiStyleTest::dialogWithoutAKeyboardDefaultPressesNothing()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    clearFocus();
    const qsizetype warningsBefore = g_warnings.size();
    QScopedPointer<QQuickItem> probe(makeProbe(R"QML(
import QtQuick
import QtQuick.Controls
Item {
    x: 0; y: 0; width: 10; height: 10
    property alias notice: notice
    Dialog {
        id: notice
        title: "Notice"
        modal: true
        keyboardDefault: false
        standardButtons: Dialog.Ok | Dialog.Cancel
        property int acceptedCount: 0
        property int rejectedCount: 0
        onAccepted: acceptedCount++
        onRejected: rejectedCount++
        function okButton() { return standardButton(Dialog.Ok) }
        function cancelButton() { return standardButton(Dialog.Cancel) }
        function check() { return check }
        CheckBox { id: check; text: "Remember" }
    }
}
)QML"));
    QVERIFY(probe);
    QObject* notice = probe->property("notice").value<QObject*>();
    QVERIFY(notice);
    auto* ok = qobject_cast<QQuickItem*>(returnedObject(notice, "okButton"));
    auto* cancel = qobject_cast<QQuickItem*>(returnedObject(notice, "cancelButton"));
    auto* check = qobject_cast<QQuickItem*>(returnedObject(notice, "check"));
    auto* content = notice->property("contentItem").value<QQuickItem*>();
    QVERIFY(ok && cancel && check && content);
    const auto open = [&] {
        QMetaObject::invokeMethod(notice, "open");
        const bool up = QTest::qWaitFor([&] { return notice->property("opened").toBool(); }, 3000);
        settle();
        return up;
    };
    const auto untouched = [&] {
        return notice->property("visible").toBool() && notice->property("acceptedCount").toInt() == 0
               && notice->property("rejectedCount").toInt() == 0 && !check->property("checked").toBool();
    };
    for (int opening = 0; opening < 2; ++opening) {
        notice->setProperty("acceptedCount", 0);
        QVERIFY(open());
        QQuickItem* focused = m_window->activeFocusItem();
        QVERIFY2(focused != ok && focused != cancel && !ok->property("visualFocus").toBool()
                     && !cancel->property("visualFocus").toBool(),
                 qPrintable(QStringLiteral("opening %1: a button has the keyboard focus").arg(opening + 1)));
        bool inside = false;
        for (QQuickItem* p = focused; p && !inside; p = p->parentItem())
            inside = p == content;
        QVERIFY2(inside, "the keyboard focus is not in the dialog");
        for (const Qt::Key key : { Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space }) {
            QTest::keyClick(m_window, key);
            settle();
            QVERIFY2(untouched(), qPrintable(QStringLiteral("opening %1: key 0x%2 at the opening did something")
                                                 .arg(opening + 1).arg(int(key), 0, 16)));
        }
        // On a control of the content: Return is still nobody's.
        check->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        QVERIFY2(untouched(), "Return on a control of the content accepted a dialog without a keyboard default");
        // On the accept button, by the user's own Tab: Return presses it.
        ok->forceActiveFocus(Qt::TabFocusReason);
        settle();
        QVERIFY(ok->property("visualFocus").toBool());
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        QTRY_VERIFY(!notice->property("visible").toBool());
        QCOMPARE(notice->property("acceptedCount").toInt(), 1);
        QCOMPARE(notice->property("rejectedCount").toInt(), 0);
    }
    QCOMPARE(g_warnings.size(), warningsBefore);
    clearFocus();
}

// The guard that replaces the ratchet: every Qt Quick Controls type named in
// the app's QML — as an element (`Type {`, also `component X: Type {` and
// `prop: Type {`), as an attached type (`ToolTip.text`, `ScrollBar.vertical`,
// `SplitView.fillWidth`, ...), or implicitly through one of OUR files (a
// ComboBox makes a Popup and ItemDelegates, a Dialog a DialogButtonBox) —
// has a control file in UnabaraStyle. The type list is the running Qt's own
// Basic style: a type the app starts using (Switch, TextArea, ...) fails
// here instead of silently falling back to Basic.
void UiStyleTest::everyUsedControlTypeHasAFile()
{
    QString qmldirPath = QLibraryInfo::path(QLibraryInfo::QmlImportsPath)
                         + QStringLiteral("/QtQuick/Controls/Basic/qmldir");
    if (!QFile::exists(qmldirPath))
        qmldirPath = QStringLiteral(":/qt-project.org/imports/QtQuick/Controls/Basic/qmldir");
    QFile qmldir(qmldirPath);
    QVERIFY2(qmldir.open(QIODevice::ReadOnly | QIODevice::Text),
             qPrintable(QStringLiteral("cannot read the Basic style's qmldir: ") + qmldirPath));
    QSet<QString> controlTypes;
    const QRegularExpression typeLine(QStringLiteral("^([A-Z]\\w*)\\s+\\d+\\.\\d+\\s+\\w+\\.qml\\s*$"));
    while (!qmldir.atEnd()) {
        const QRegularExpressionMatch m = typeLine.match(QString::fromUtf8(qmldir.readLine()).trimmed());
        if (m.hasMatch())
            controlTypes << m.captured(1);
    }
    QVERIFY2(controlTypes.size() >= 50 && controlTypes.contains(QStringLiteral("Switch"))
                 && controlTypes.contains(QStringLiteral("TextArea")) && controlTypes.contains(QStringLiteral("Button")),
             qPrintable(QStringLiteral("implausible type list from ") + qmldirPath));
    // Non-visual: nothing to draw, so no control file.
    const QSet<QString> nonVisual = { QStringLiteral("Action"), QStringLiteral("ActionGroup"),
                                      QStringLiteral("ButtonGroup") };

    const QDir styleDir(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/UnabaraStyle"));
    const QDir appDir(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/../qml"));
    const QStringList appFiles = appDir.entryList({ QStringLiteral("*.qml") }, QDir::Files, QDir::Name);
    const QStringList styleFiles = styleDir.entryList({ QStringLiteral("*.qml") }, QDir::Files, QDir::Name);
    QVERIFY2(appFiles.size() >= 15, qPrintable(appDir.absolutePath()));

    const auto codeOf = [](const QString& path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return QStringList();
        QString source = QString::fromUtf8(f.readAll());
        // Block comments out, their line breaks kept (reported line numbers).
        static const QRegularExpression block(QStringLiteral("/\\*.*?\\*/"),
                                              QRegularExpression::DotMatchesEverythingOption);
        for (QRegularExpressionMatch m = block.match(source); m.hasMatch(); m = block.match(source, m.capturedStart()))
            source.replace(m.capturedStart(), m.capturedLength(),
                           QString(m.captured().count(QLatin1Char('\n')), QLatin1Char('\n')));
        QStringList lines = source.split(QLatin1Char('\n'));
        for (QString& line : lines)
            line = line.section(QStringLiteral("//"), 0, 0);
        return lines;
    };
    // Unqualified only: `T.Button {` in a style file is the template, and
    // `Type.Uppercase` is an enum value (no instance).
    const QRegularExpression element(QStringLiteral("(?<![\\w.])([A-Z]\\w*)\\s*\\{"));
    const QRegularExpression attached(QStringLiteral("(?<![\\w.])([A-Z]\\w*)\\.[a-z]"));
    QHash<QString, QString> usedAt; // type -> first "file:line"
    const auto scan = [&](const QDir& dir, const QStringList& files, bool attachedToo) {
        for (const QString& name : files) {
            const QStringList lines = codeOf(dir.filePath(name));
            for (int i = 0; i < lines.size(); ++i) {
                QList<QRegularExpressionMatchIterator> its{ element.globalMatch(lines.at(i)) };
                if (attachedToo)
                    its << attached.globalMatch(lines.at(i));
                for (QRegularExpressionMatchIterator& it : its)
                    while (it.hasNext()) {
                        const QString type = it.next().captured(1);
                        if (controlTypes.contains(type) && !nonVisual.contains(type) && !usedAt.contains(type))
                            usedAt.insert(type, dir.dirName() + QLatin1Char('/') + name + QLatin1Char(':')
                                                    + QString::number(i + 1));
                    }
            }
        }
    };
    scan(appDir, appFiles, true);
    scan(styleDir, styleFiles, false);

    // The scan sees unqualified names only. So the app imports the controls
    // in the one form that goes through style selection: a qualified import
    // (`as QQC` -> `QQC.Switch {}`), a named style (QtQuick.Controls.Basic,
    // .Fusion, .impl ...) or the bare templates would each draw a control
    // past both this scan and our style.
    QStringList badImports;
    const QRegularExpression controlsImport(QStringLiteral("^\\s*import\\s+QtQuick\\.(Controls|Templates)\\b(.*)$"));
    for (const QString& name : appFiles) {
        const QStringList lines = codeOf(appDir.filePath(name));
        for (int i = 0; i < lines.size(); ++i) {
            const QRegularExpressionMatch m = controlsImport.match(lines.at(i));
            if (m.hasMatch() && (m.captured(1) != QLatin1String("Controls") || !m.captured(2).trimmed().isEmpty()))
                badImports << QStringLiteral("%1:%2: %3").arg(name).arg(i + 1).arg(lines.at(i).trimmed());
        }
    }
    QVERIFY2(badImports.isEmpty(),
             qPrintable(QStringLiteral("the app must import the controls as plain `import QtQuick.Controls`:\n")
                        + badImports.join(QLatin1Char('\n'))));

    QStringList missing;
    for (auto it = usedAt.cbegin(); it != usedAt.cend(); ++it)
        if (!styleFiles.contains(it.key() + QStringLiteral(".qml")))
            missing << it.key() + QStringLiteral(" (used at ") + it.value()
                           + QStringLiteral(") has no control file in UnabaraStyle: it falls back to Basic");
    // Sanity: the scan sees the app's use of the popup family.
    for (const char* t : { "ToolTip", "Menu", "MenuItem", "MenuSeparator", "Dialog", "DialogButtonBox", "SplitView",
                           "ScrollBar", "ApplicationWindow" })
        QVERIFY2(usedAt.contains(QLatin1String(t)), t);
    qInfo("control types used: %lld (%s)", qlonglong(usedAt.size()),
          qPrintable(QStringList(usedAt.keys()).join(QStringLiteral(", "))));
    QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QLatin1Char('\n'))));
}

// The four main tabs are content-width (the approved mockups): without a
// width, TabBar gives each an equal share of the window and the longest
// title elides in a narrow one. The gallery's probe_mainTabs replicates the
// bar; this pins the app's own lines.
void UiStyleTest::mainTabsAreContentWidth()
{
    QFile f(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/../qml/main.qml"));
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString source = QString::fromUtf8(f.readAll());
    const qsizetype start = source.indexOf(QLatin1String("id: contentTabs"));
    QVERIFY(start > 0);
    const qsizetype end = source.indexOf(QLatin1String("StackLayout"), start);
    QVERIFY(end > start);
    const QStringList lines = source.mid(start, end - start).split(QLatin1Char('\n'));
    int tabs = 0;
    for (const QString& line : lines) {
        if (!line.contains(QLatin1String("TabButton {")))
            continue;
        ++tabs;
        QVERIFY2(line.contains(QLatin1String("width: implicitWidth")), qPrintable(line.trimmed()));
    }
    QCOMPARE(tabs, 4);
}

// A wheel notch over the scroll bar lane scrolls to where the view itself
// stops — its origin and margins included (a ListView's origin moves, and
// its margins extend both ends) — and does nothing in a view whose wheel is
// switched off.
void UiStyleTest::scrollLaneStopsWhereTheViewStops()
{
    moveMouseAway();
    clearFocus();
    QScopedPointer<QQuickItem> probe(makeProbe(R"(
import QtQuick
import QtQuick.Controls
Rectangle {
    x: 600; y: 300; width: 360; height: 200; color: "black"
    ScrollView {
        objectName: "listView"
        width: 170; height: 200
        ListView {
            topMargin: 30; bottomMargin: 30
            model: 60
            delegate: Text {
                required property int index
                height: 20 + (index % 3) * 14
                text: "row " + index
                color: "white"
            }
        }
    }
    ScrollView {
        objectName: "wheelOff"
        x: 190; width: 170; height: 200
        wheelEnabled: false
        Column {
            Repeater { model: 30; Text { text: "line"; color: "white" } }
        }
    }
}
)"));
    QVERIFY(probe);
    QQuickItem* view = findItem(probe.data(), QStringLiteral("listView"));
    QVERIFY(view);
    auto* list = qobject_cast<QQuickItem*>(view->property("contentItem").value<QObject*>());
    QVERIFY(list && list->inherits("QQuickListView"));
    QQuickItem* lane = verticalBarOf(view);
    QVERIFY(lane);
    QTRY_VERIFY(lane->isVisible());
    const QPointF onLane = lane->mapToScene(QPointF(lane->width() / 2, lane->height() / 2));
    const auto contentY = [&] { return list->property("contentY").toReal(); };

    // At the top (the margin above the first row showing), a notch up
    // stays there.
    QVERIFY(list->property("atYBeginning").toBool());
    const qreal top = contentY();
    QCOMPARE(top, -30.0);
    sendWheelAt(onLane, 120);
    QCOMPARE(contentY(), top);
    QVERIFY(list->property("atYBeginning").toBool());
    // One notch down moves the view, one notch up brings it back to the top.
    sendWheelAt(onLane, -120);
    QTRY_VERIFY(contentY() > top);
    sendWheelAt(onLane, 120);
    sendWheelAt(onLane, 120);
    QTRY_COMPARE(contentY(), top);

    // At the end (rows of different heights: the list's origin has moved),
    // notches down stay at the view's own end, rows still showing.
    // The reference for "the end" is the view's own wheel handling: jump
    // near the end, then notch down over the CONTENT until it stops.
    QMetaObject::invokeMethod(list, "positionViewAtEnd");
    settle();
    const QPointF onContent = list->mapToScene(QPointF(40, list->height() / 2));
    for (int i = 0; i < 3; ++i)
        sendWheelAt(onContent, -120);
    QTRY_VERIFY(list->property("atYEnd").toBool());
    QTRY_VERIFY(!list->property("moving").toBool());
    const qreal end = contentY();
    for (int i = 0; i < 3; ++i)
        sendWheelAt(onLane, -120);
    QVERIFY2(qAbs(contentY() - end) < 0.5, qPrintable(QStringLiteral("end %1, now %2").arg(end).arg(contentY())));
    QVERIFY2(list->property("atYEnd").toBool(),
             qPrintable(QStringLiteral("end %1, now %2, originY %3, contentHeight %4, height %5")
                            .arg(end).arg(contentY()).arg(list->property("originY").toReal())
                            .arg(list->property("contentHeight").toReal()).arg(list->height())));
    sendWheelAt(onLane, 120);
    QTRY_VERIFY(contentY() < end);

    // wheelEnabled: false switches the lane off with the rest of the view.
    QQuickItem* off = findItem(probe.data(), QStringLiteral("wheelOff"));
    QVERIFY(off);
    auto* offFlick = qobject_cast<QQuickItem*>(off->property("contentItem").value<QObject*>());
    QQuickItem* offLane = verticalBarOf(off);
    QVERIFY(offFlick && offLane);
    QTRY_VERIFY(offLane->isVisible());
    sendWheelAt(offLane->mapToScene(QPointF(offLane->width() / 2, offLane->height() / 2)), -120);
    QCOMPARE(offFlick->property("contentY").toReal(), 0.0);
    moveMouseAway();
}

// A menu is as wide as its widest VISIBLE row, on whole pixels (a
// fractional width smears its right edge over two pixel columns).
void UiStyleTest::menuWidthWholePixelsVisibleRowsOnly()
{
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    QScopedPointer<QQuickItem> probe(makeProbe(R"(
import QtQuick
import QtQuick.Controls
Item {
    x: 600; y: 300; width: 10; height: 10
    Menu {
        objectName: "menu"
        MenuItem { text: "A row wide enough to pass the menu's minimum width" }
        MenuItem { text: "A hidden row, with a text that is far wider than any row this menu shows"; visible: false }
        MenuItem { text: "B" }
    }
}
)"));
    QVERIFY(probe);
    QObject* menu = probe->findChild<QObject*>(QStringLiteral("menu"));
    QVERIFY(menu);
    QMetaObject::invokeMethod(menu, "open");
    QTRY_VERIFY(menu->property("opened").toBool());
    QQuickItem* shown = menuItemAt(menu, 0);
    QQuickItem* hidden = menuItemAt(menu, 1);
    QVERIFY(shown && hidden);
    QVERIFY(shown->implicitWidth() > 170);
    QVERIFY(hidden->implicitWidth() > shown->implicitWidth() + 50);
    const qreal width = menu->property("width").toReal();
    QCOMPARE(width, std::ceil(shown->implicitWidth()) + 2);
    QCOMPARE(width, std::round(width));
    // A text change while open: still whole pixels, still the widest row.
    shown->setProperty("text", QStringLiteral("A row wide enough to pass the menu's minimum width, and longer"));
    QTRY_COMPARE(menu->property("width").toReal(), std::ceil(shown->implicitWidth()) + 2);
    QMetaObject::invokeMethod(menu, "close");
    QTRY_VERIFY(!menu->property("visible").toBool());
    moveMouseAway();
    clearFocus();
}

// Dialog buttons keep their natural width and sit right — unless the row
// would not fit the dialog: then they share its width (Qt's own layout)
// instead of spilling over its edge, where they were still clickable.
void UiStyleTest::narrowDialogKeepsItsButtonsInside()
{
    moveMouseAway();
    clearFocus();
    const qsizetype warningsBefore = g_warnings.size();
    QScopedPointer<QQuickItem> probe(makeProbe(R"(
import QtQuick
import QtQuick.Controls
Item {
    x: 0; y: 0; width: 10; height: 10
    Dialog {
        objectName: "narrow"
        title: "Narrow"
        width: 200
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        Label { text: "x" }
    }
    Dialog {
        objectName: "wide"
        title: "Wide"
        width: 420
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        Label { text: "x" }
    }
    // No width: the button row itself sets the dialog's width, which is
    // the width the row's layout is chosen from. It must settle on natural
    // widths, with no binding loop.
    Dialog {
        objectName: "implicit"
        title: "I"
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        Label { text: "x" }
    }
}
)"));
    QVERIFY(probe);
    for (const char* name : { "narrow", "wide", "implicit" }) {
        QObject* dialog = probe->findChild<QObject*>(QLatin1String(name));
        QVERIFY2(dialog, name);
        QMetaObject::invokeMethod(dialog, "open");
        QTRY_VERIFY2(dialog->property("opened").toBool(), name);
        settle();
        const QRectF panel = sceneRectOf(popupItemOf(dialog));
        QObject* footer = dialog->property("footer").value<QObject*>();
        QVERIFY2(footer, name);
        const int count = footer->property("count").toInt();
        QCOMPARE(count, 3);
        qreal lastRight = 0;
        for (int i = 0; i < count; ++i) {
            QQuickItem* button = nullptr;
            QMetaObject::invokeMethod(footer, "itemAt", Q_RETURN_ARG(QQuickItem*, button), Q_ARG(int, i));
            QVERIFY2(button, name);
            const QRectF r = sceneRectOf(button);
            QVERIFY2(r.left() >= panel.left() + 12 - 0.5 && r.right() <= panel.right() - 12 + 0.5,
                     qPrintable(QStringLiteral("%1: button %2 spans %3..%4, dialog %5..%6")
                                    .arg(QLatin1String(name)).arg(i).arg(r.left()).arg(r.right())
                                    .arg(panel.left()).arg(panel.right())));
            if (QLatin1String(name) != QLatin1String("narrow")) // natural width, not stretched
                QVERIFY2(qAbs(r.width() - button->implicitWidth()) < 0.5, name);
            lastRight = std::max(lastRight, r.right());
        }
        if (QLatin1String(name) != QLatin1String("narrow")) // right-aligned
            QVERIFY2(qAbs(lastRight - (panel.right() - 12)) < 0.5, name);
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY2(!dialog->property("visible").toBool(), name);
    }
    QVERIFY2(g_warnings.size() == warningsBefore, qPrintable(g_warnings.mid(warningsBefore).join(QLatin1Char('\n'))));
    moveMouseAway();
    clearFocus();
}

// The app's main split (content above the timeline) is VERTICAL: the same
// 1 px line with a grab zone, the other way round.
void UiStyleTest::verticalSplitHandle()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    QVERIFY(requireActiveWindow());
    moveMouseAway();
    QScopedPointer<QQuickItem> probe(makeProbe(R"(
import QtQuick
import QtQuick.Controls
SplitView {
    x: 600; y: 300; width: 200; height: 240
    orientation: Qt.Vertical
    Rectangle { objectName: "first"; SplitView.preferredHeight: 80; color: "#101010" }
    Rectangle { color: "#202020" }
}
)"));
    QVERIFY(probe);
    QQuickItem* first = findItem(probe.data(), QStringLiteral("first"));
    QQuickItem* handle = splitHandleOf(probe.data());
    QVERIFY(first && handle);
    QCOMPARE(handle->height(), 1.0);
    QCOMPARE(handle->width(), 200.0);
    const auto colour = [&] { return hex(handle->property("color")); };
    QCOMPARE(colour(), hex(theme("border")));
    const QPoint outside = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2 + 8)).toPoint();
    QTest::mouseMove(m_window, outside);
    settle();
    QTest::mouseMove(m_window, outside + QPoint(0, 1));
    settle();
    QCOMPARE(colour(), hex(theme("border")));
    QPoint at = outside - QPoint(0, 5); // 3 px below the line: inside the grab zone
    QTest::mouseMove(m_window, at);
    QTRY_COMPARE(colour(), hex(theme("dim")));
    const qreal heightBefore = first->height();
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
    QTRY_COMPARE(colour(), hex(theme("accent")));
    for (int i = 0; i < 2; ++i) {
        at += QPoint(0, 20);
        QTest::mouseMove(m_window, at);
        settle();
    }
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QVERIFY2(qAbs(first->height() - heightBefore - 40) <= 2,
             qPrintable(QStringLiteral("pane %1 -> %2").arg(heightBefore).arg(first->height())));
    moveMouseAway();
}

// The style's own rules, checked at the source for every control file: the
// root is T.<file name> carrying the marker; only the allowed imports (never
// QtQuick.Controls or its impl modules: our files draw everything with plain
// items); nothing tests the look (look differences are Theme tokens); no
// animation, Behavior or Transition except where the control cannot work
// without one.
void UiStyleTest::styleSourcesFollowTheRules()
{
    const QDir dir(QStringLiteral(STYLE_SOURCE_DIR) + QStringLiteral("/UnabaraStyle"));
    const QStringList files = dir.entryList({ QStringLiteral("*.qml") }, QDir::Files, QDir::Name);
    QVERIFY(files.size() >= 13);
    for (const QString& must : { QStringLiteral("Dialog.qml"), QStringLiteral("DialogButtonBox.qml"),
                                 QStringLiteral("Menu.qml"), QStringLiteral("MenuItem.qml"),
                                 QStringLiteral("MenuSeparator.qml"), QStringLiteral("ToolTip.qml") })
        if (!files.contains(must))
            QFAIL(qPrintable(must + QStringLiteral(" is missing")));
    const QSet<QString> allowedImports = {
        QStringLiteral("import QtQuick"), QStringLiteral("import QtQuick.Templates as T"),
        QStringLiteral("import UnabaraTheme"),
    };
    const QSet<QString> mayAnimate = { QStringLiteral("BusyIndicator.qml"), QStringLiteral("ProgressBar.qml") };
    // Controls with a hover look switch hover on themselves: Qt's default
    // follows the platform hint (off offscreen and in some sessions), and
    // inheriting it from an ancestor that sets it (the app's SplitViews do)
    // is not enough — a bar in a dialog has no such ancestor, and in the
    // gallery the inherited value hides a missing line from every runtime
    // check.
    const QSet<QString> mustHover = {
        QStringLiteral("Button.qml"),      QStringLiteral("CheckBox.qml"),    QStringLiteral("ComboBox.qml"),
        QStringLiteral("ItemDelegate.qml"), QStringLiteral("MenuItem.qml"),   QStringLiteral("RadioButton.qml"),
        QStringLiteral("ScrollBar.qml"),   QStringLiteral("Slider.qml"),      QStringLiteral("SpinBox.qml"),
        QStringLiteral("SplitView.qml"),   QStringLiteral("TabButton.qml"),   QStringLiteral("TextField.qml"),
        QStringLiteral("ToolButton.qml"),
    };
    // The popup family. Each states that it opens as an item of the window
    // (never a native menu or a separate window, on any OS: every key and
    // mouse behaviour here assumes one window) — Qt's default today, pinned
    // against a future default change. And each sizes itself with the Qt
    // 6.8 formula (contentWidth / contentHeight): the 6.10 one
    // (implicitContentWidth / Height) collapses the export dialog on 6.8,
    // the floor — invisible on a 6.10 machine.
    const QSet<QString> pinsPopupType = { QStringLiteral("Dialog.qml"), QStringLiteral("Menu.qml"),
                                          QStringLiteral("ToolTip.qml") };
    const QSet<QString> qt68SizeFormula = { QStringLiteral("Dialog.qml"), QStringLiteral("Menu.qml"),
                                            QStringLiteral("Popup.qml"), QStringLiteral("ToolTip.qml") };
    const QRegularExpression implicitContent(QStringLiteral("\\bimplicitContent(Width|Height)\\b"));
    // Colours come from Theme tokens only (the window's palette.shadow is
    // the one literal: no Theme token stands for "black").
    const QRegularExpression colourLiteral(QStringLiteral(
        "Qt\\.(rgba|hsla|hsva|darker|lighter|tint|color)\\s*\\(|\"#[0-9a-fA-F]{3,8}\""
        // a named colour, wherever it stands (a multi-line ternary puts it
        // on a line of its own); "transparent" is the one name allowed
        "|\"(white|black|gr[ae]y|silver|red|green|blue|yellow|orange|cyan|magenta|purple|pink|brown|navy"
        "|(light|dark)\\w+)\""),
        QRegularExpression::CaseInsensitiveOption);
    // Controls a user clicks take focus on the click on EVERY platform: Qt's
    // own default for buttons and sliders is tab-only on macOS, where a
    // click would then not commit a value half-typed in a SpinBox. No
    // runtime check can see a missing line on Linux or Windows (Qt's default
    // there is already click focus), so the line itself is required.
    const QSet<QString> mustClickFocus = {
        QStringLiteral("Button.qml"),   QStringLiteral("CheckBox.qml"), QStringLiteral("ComboBox.qml"),
        QStringLiteral("RadioButton.qml"), QStringLiteral("Slider.qml"), QStringLiteral("TabButton.qml"),
        QStringLiteral("ToolButton.qml"),
    };
    // The shared attached ToolTip takes delay and timeout from each site on
    // every show: a style value never reaches the ~150 attached uses, and it
    // delays every explicit open() (the gallery's).
    const QRegularExpression tipTiming(QStringLiteral("^(delay|timeout)\\s*:"));
    const QRegularExpression root(QStringLiteral("^T\\.(\\w+)\\s*\\{"));
    const QRegularExpression lookTest(QStringLiteral("\\bTheme\\.look(Id)?\\b|\\blookId\\b"));
    const QRegularExpression motion(QStringLiteral(
        "\\bBehavior\\b|\\bTransition\\b|\\btransitions\\s*:|\\bstates\\s*:|\\w*Animator\\b|\\w*Animation\\b"));
    // A property named on<Uppercase> reads back as a signal handler (the
    // `onAccent` token read #000000): never declare one.
    const QRegularExpression handlerName(QStringLiteral("\\bproperty\\s+\\w+\\s+on[A-Z]"));
    QStringList failures;
    for (const QString& name : files) {
        QFile f(dir.filePath(name));
        QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(name));
        const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        QString rootType;
        bool marker = false;
        bool hover = false;
        bool clickFocus = false;
        bool popupItemPinned = false;
        for (const QString& raw : lines) {
            const QString code = raw.section(QStringLiteral("//"), 0, 0).trimmed();
            if (code.isEmpty())
                continue;
            if (code.startsWith(QLatin1String("import ")) && !allowedImports.contains(code))
                failures << name + QStringLiteral(": ") + code;
            if (rootType.isEmpty()) {
                const QRegularExpressionMatch m = root.match(code);
                if (m.hasMatch())
                    rootType = m.captured(1);
            }
            if (code == QLatin1String("readonly property bool unabaraStyled: true"))
                marker = true;
            if (code == QLatin1String("hoverEnabled: true"))
                hover = true;
            if (code == QLatin1String("focusPolicy: Qt.StrongFocus"))
                clickFocus = true;
            if (code == QLatin1String("popupType: T.Popup.Item"))
                popupItemPinned = true;
            if (qt68SizeFormula.contains(name) && code.contains(implicitContent))
                failures << name + QStringLiteral(" uses the Qt 6.10 size formula: ") + code;
            if (code.contains(colourLiteral) && name != QLatin1String("ApplicationWindow.qml"))
                failures << name + QStringLiteral(" has a colour literal: ") + code;
            if (name == QLatin1String("ToolTip.qml") && code.contains(tipTiming))
                failures << name + QStringLiteral(" sets a style-level ") + code;
            // Centring by anchors would silently override a site's own x / y.
            if (name == QLatin1String("Dialog.qml") && code.contains(QLatin1String("anchors.centerIn")))
                failures << name + QStringLiteral(" centres with anchors: ") + code;
            if (code.contains(lookTest))
                failures << name + QStringLiteral(" tests the look: ") + code;
            if (code.contains(motion) && !mayAnimate.contains(name))
                failures << name + QStringLiteral(" animates: ") + code;
            if (code.contains(handlerName))
                failures << name + QStringLiteral(" declares an on<Uppercase> property: ") + code;
        }
        if (rootType + QStringLiteral(".qml") != name)
            failures << name + QStringLiteral(": root is T.") + rootType;
        if (!marker)
            failures << name + QStringLiteral(": no unabaraStyled marker");
        if (mustHover.contains(name) && !hover)
            failures << name + QStringLiteral(": has a hover look but does not set hoverEnabled: true");
        if (mustClickFocus.contains(name) && !clickFocus)
            failures << name + QStringLiteral(": is clicked but does not set focusPolicy: Qt.StrongFocus");
        if (pinsPopupType.contains(name) && !popupItemPinned)
            failures << name + QStringLiteral(": does not pin popupType: T.Popup.Item");
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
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
