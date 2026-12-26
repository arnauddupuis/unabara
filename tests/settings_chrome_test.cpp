// settings_chrome_test — the Settings tab and the dialogs (unified UI,
// chunk 7): what a restyle of them must not break, locked on the files as
// they are BEFORE the restyle.
//
// What it proves:
//   1. SettingsPanel.qml, loaded BY SOURCE PATH with QML stubs of `config`,
//      `ffmpegInfo` and `mainWindow` (never the real Config): every row
//      calls its Config setter once per gesture with the right value
//      (combos by keyboard, radios / check boxes / buttons by mouse, the two
//      frame-rate SpinBoxes by typed text committed on Return or focus loss
//      and clamped to 1-60); the two signals main.qml handles; every resync
//      channel works config -> control, including after the binding it
//      backs is gone (a model change, a JS write such as the KDE style's
//      SpinBox does); the unit radios' Binding elements (a source pin: a
//      click cannot tell them from a plain binding under this style).
//   2. WhatsNewDialog.qml through a wrapper scene: opens, "Show me" emits
//      showMeRequested(target), Close / Escape close it, the reading-progress
//      track shows only when the notes overflow.
//   3. Source pins on main.qml's export flow (it cannot be loaded outside the
//      app): codec / quality / frame rate set BEFORE createDefaultExportFile
//      on every path, the compositeMode / batchMode gates, the "What to
//      Export" handlers gated on chooseContent, onAccepted closing the dialog
//      before handleExport(), the toolbar's pre-open writes, the export
//      dialog's resync channels, and the progress dialogs' NoAutoClose.
//   4. no Qt/QML warning during the whole run (last slot).
//
// Known faults are NOT pinned here (Return accepting no dialog, the focus at
// open, the Select Dive scroll position, the Save-preset focus): they are
// open questions, not wanted behaviour.
//
// A separate executable (as video_chrome_test): app_chrome_test already
// takes most of its ctest TIMEOUT on the Windows CI job. The source scans of
// these files (appChromeUsesThemeTokens, appThemeTokensExist) stay in
// app_chrome_test.

#include <QJSEngine>
#include <QScopeGuard>
#include <QtTest>
#include <QDesktopServices>

#include "app_chrome_harness.h"

#include "include/core/units.h"

using namespace AppChrome;

class SettingsChromeTest : public AppChromeHarness
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // The Settings tab (SettingsPanel.qml).
    void settingsRowsCallTheirSetters();
    void settingsFollowConfigFromElsewhere();
    void settingsUnitRadiosKeepTheirBindingElements();
    void showMeFramesTheAppearanceGroup();

    // The release notes (WhatsNewDialog.qml).
    void whatsNewDialogKeepsItsContract();

    // main.qml's export flow (source pins).
    void exportSetsCodecQualityAndRateBeforeTheFileName();
    void exportDialogKeepsItsGates();
    void exportButtonResetsTheDialogBeforeOpening();
    void exportDialogKeepsItsResyncChannels();
    void progressDialogsIgnoreEscapeAndOutsideClicks();

    // Chunk 7, pass 0: the dialogs moved out of main.qml, loaded by source
    // path through a wrapper scene (as WhatsNewDialog).
    void infoDialogKeepsItsContract();
    void updateDialogKeepsItsContract();
    void exportProgressDialogKeepsItsContract();
    void videoExportProgressDialogKeepsItsContract();
    void templateColorsDialogKeepsItsContract();
    void diveSelectionDialogKeepsItsContract();
    void colorPickerDialogKeepsItsContract();
    void mainQmlKeepsTheDialogsOpenersAndCancelPaths();

    // Chunk 7, pass B: the owner's behaviour changes.
    void returnPressesTheAcceptButton();
    void dialogsOpenWithAVisibleFocus();
    void selectDiveNeedsAChosenRowAndStartsAtTheTop();
    void exportOverlayContentKeepsARangeChecked();
    void exportFrameRatesTakeTypingAndReachTheExporter();
    void loadTemplateReportsAFileThatFailsToLoad();

    // Chunk 7, pass L: the look of the Settings tab and the dialogs.
    void settingsLookFollowsTheTheme();
    void exportDialogSpeaksTheTabsVocabulary();
    void messageBoxGrowsWithItsMessage();
    void messageBoxNeverOutgrowsTheWindow();
    void toastNeverCoversAModalDialog();
    void pulseTrackFlashAndVeilFollowTheTheme();
    void whatsNewKeepsAMarginInASmallWindow();
    void messageBoxShowsItsFocusWhenOpenedBehindAnotherWindow();
    void selectDiveShowsItsFocusedRowWhenOpenedBehindAnotherWindow();

    // Follow-up pass F: the toolbar's Export button (main.qml).
    void exportButtonKeepsOneWidthOnEveryTab();
    void windowMinimumGivesWayOnASmallScreen();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();

public slots:
    // The handler of the test URL scheme (QDesktopServices::setUrlHandler):
    // what Qt.openUrlExternally() was asked to open.
    void openTestUrl(const QUrl& url) { m_openedUrls << url.toString(); }

private:
    QQmlContext* dialogContext();
    QObject* createDialog(const QByteArray& type, QScopedPointer<QQuickItem>& scene);
    bool openDialog(QObject* dialog);
    QQuickItem* dialogButton(QObject* dialog, const QString& text);
    void checkEscapeAndOutsideClick(QObject* dialog, bool rejects);
    bool platformPutsFirstLeft(const char* first, const char* second);
    void openBehindAnotherWindow(const std::function<void()>& openIt);
    QString focusName() const;
    QQmlContext* m_dialogContext = nullptr;
    QObject* m_dialogConfig = nullptr;
    QObject* m_dialogOverlayGenerator = nullptr;
    QObject* m_dialogProfileGenerator = nullptr;
    QObject* m_dialogMainWindow = nullptr;
    QStringList m_openedUrls;

    QQmlContext* settingsContext();
    void resetConfigStub();
    QStringList takeWrites();
    QQuickItem* createSettingsScene();
    void showInPanel(QQuickItem* panel, QQuickItem* item);
    void clickAt(QQuickItem* item);
    void comboKey(QQuickItem* combo, Qt::Key key);
    void typeInto(QQuickItem* box, const QString& text);

    QQmlContext* m_settingsContext = nullptr;
    QObject* m_configStub = nullptr;
    QObject* m_ffmpegStub = nullptr;
};

namespace {

// ── what SettingsPanel reads besides the harness's context ──────────────
// `config`: every property a Settings row binds and writes, and the camera
// pairings API. Each change of a written property is noted in `writes`
// (the test's own outside writes are noted too: it clears the list after
// them).
const char kSettingsConfigStub[] = R"QML(import QtQuick
QtObject {
    property var writes: []
    function note(k, v) { writes.push(k + "=" + v) }
    property string uiColorScheme
    property string uiLook
    property int unitSystem
    property bool checkUpdatesOnStartup
    property bool reopenLastDiveOnStartup
    property string templateDirectory
    property string profileColorSchemePolicy
    property string lastExportPath
    property double frameRate
    property string videoCodec
    property string videoQuality
    property double videoFrameRate
    property string ffmpegPath
    onUiColorSchemeChanged: note("uiColorScheme", uiColorScheme)
    onUiLookChanged: note("uiLook", uiLook)
    onUnitSystemChanged: note("unitSystem", unitSystem)
    onCheckUpdatesOnStartupChanged: note("checkUpdatesOnStartup", checkUpdatesOnStartup)
    onReopenLastDiveOnStartupChanged: note("reopenLastDiveOnStartup", reopenLastDiveOnStartup)
    onTemplateDirectoryChanged: note("templateDirectory", templateDirectory)
    onProfileColorSchemePolicyChanged: note("profileColorSchemePolicy", profileColorSchemePolicy)
    onLastExportPathChanged: note("lastExportPath", lastExportPath)
    onFrameRateChanged: note("frameRate", frameRate)
    onVideoCodecChanged: note("videoCodec", videoCodec)
    onVideoQualityChanged: note("videoQuality", videoQuality)
    onVideoFrameRateChanged: note("videoFrameRate", videoFrameRate)
    onFfmpegPathChanged: note("ffmpegPath", ffmpegPath)
    signal cameraPairingsChanged()
    property var pairs: ({})
    function cameraPairingNames() { return Object.keys(pairs) }
    function cameraCalibrationConstant(n) { return pairs[n] !== undefined ? pairs[n] : 0 }
    function removeCameraPairing(n) { note("removeCameraPairing", n); var p = pairs; delete p[n]; pairs = p; cameraPairingsChanged() }
    function reset(dir) {
        uiColorScheme = "dark"; uiLook = "unabara"; unitSystem = 0
        checkUpdatesOnStartup = true; reopenLastDiveOnStartup = true
        templateDirectory = dir; profileColorSchemePolicy = "ask"; lastExportPath = dir
        frameRate = 10; videoCodec = "vp9"; videoQuality = "standard"; videoFrameRate = 30
        ffmpegPath = "/opt/ffmpeg/bin/ffmpeg"
        pairs = ({ "GoPro Hero 12": 3.5, "Osmo Action": -1.25 })
        cameraPairingsChanged()
        writes = []
    }
}
)QML";

// `ffmpegInfo`: the FFmpeg row's text, its encoder marks (one absent: hevc)
// and the codec list (FfmpegInfo's order: vp9, prores, h264, hevc). The
// codecs' names are a marked transform of the id, NOT the real names (those
// are video_probe_test's): a row that shows "Name of <id>" shows what the
// one source returns, never a name map of its own.
const char kFfmpegInfoStub[] = R"QML(import QtQuick
QtObject {
    property bool available: true
    property string summaryText: "FFmpeg 8.1.2"
    property var capabilities: [ { name: "h264", present: true }, { name: "hevc", present: false },
                                 { name: "prores", present: true }, { name: "vp9", present: true } ]
    property var availableCodecs: ["vp9", "prores", "h264", "hevc"]
    function codecDisplayName(id) { return "Name of " + id }
}
)QML";

// `mainWindow`: the two path converters the folder / file dialogs use.
const char kMainWindowStub[] = R"QML(import QtQuick
QtObject {
    function urlToLocalFile(u) { return String(u).replace(/^file:\/\/\/?/, "/") }
    function localFileToUrl(p) { return "file:///" + String(p).replace(/^\/+/, "") }
}
)QML";

const char kSettingsScene[] = R"QML(import QtQuick
import QtQuick.Controls
Item {
    id: scene
    width: 900; height: 1060
    property alias panel: p
    property alias sink: s
    property int whatsNew: 0
    property int exportDir: 0
    SettingsPanel {
        id: p
        width: 900; height: 1000
        onShowWhatsNew: scene.whatsNew++
        onChooseExportDirectory: scene.exportDir++
    }
    TextField { id: s; x: 0; y: 1010; width: 100 }
}
)QML";

const char kWhatsNewScene[] = R"QML(import QtQuick
Item {
    width: 10; height: 10
    property alias dialog: d
    WhatsNewDialog { id: d }
}
)QML";

// The first descendant of `root` of class `cls` whose `text` is `text`
// (the `nth` one, in tree order).
QQuickItem* withText(QQuickItem* root, const char* cls, const QString& text, int nth = 0)
{
    for (QQuickItem* it : descendants(root))
        if (it->inherits(cls) && it->property("text").toString() == text && nth-- == 0)
            return it;
    return nullptr;
}

// The control declared right after the Label `text` (a GridLayout row).
QQuickItem* afterLabel(QQuickItem* root, const QString& text)
{
    QQuickItem* label = withText(root, "QQuickLabel", text);
    if (!label)
        return nullptr;
    const QList<QQuickItem*> siblings = label->parentItem()->childItems();
    const qsizetype at = siblings.indexOf(label);
    return at >= 0 && at + 1 < siblings.size() ? siblings.at(at + 1) : nullptr;
}

QList<QQuickItem*> visibleWithText(QQuickItem* root, const char* cls, const QString& text)
{
    QList<QQuickItem*> out;
    for (QQuickItem* it : descendants(root))
        if (it->inherits(cls) && it->isVisible() && it->property("text").toString() == text)
            out << it;
    return out;
}

// A src/ui/qml file's code: comments out, CRLF normalised.
QString qmlCode(const QString& name)
{
    bool ok = false;
    QString code = codeOfFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(name), &ok);
    if (!ok)
        return QString();
    code.remove(QLatin1Char('\r'));
    return code;
}

// The code of the dialog main.qml declares under `id`: its block in
// main.qml and, when that block instantiates an app type (a file of
// src/ui/qml) instead of a plain Dialog, that file's code after it — a pin
// follows the dialog into its own file.
QString dialogCode(const QString& main, const QString& id)
{
    const QString block = objectBlock(main, id);
    if (block.isEmpty())
        return QString();
    static const QRegularExpression typeBefore(QStringLiteral("([A-Z]\\w*)\\s*$"));
    const QString type = typeBefore.match(main.left(main.indexOf(block))).captured(1);
    if (type.isEmpty() || type == QLatin1String("Dialog"))
        return block;
    const QString file = qmlCode(type + QStringLiteral(".qml"));
    return file.isEmpty() ? QString() : block + QLatin1Char('\n') + file;
}

// QTest::keyClicks() takes a QWidget only.
void typeText(QQuickWindow* window, const QString& text)
{
    for (const QChar c : text)
        QTest::keyClick(window, c.toLatin1());
}

QVariantMap release(const QString& version, const QVariantList& highlights, int changes)
{
    QStringList list;
    for (int i = 0; i < changes; ++i)
        list << QStringLiteral("Change number %1 of this release, long enough to wrap a little in the dialog.").arg(i + 1);
    QVariantMap r;
    r.insert(QStringLiteral("version"), version);
    r.insert(QStringLiteral("highlights"), highlights);
    r.insert(QStringLiteral("changes"), list);
    return r;
}

QVariantMap highlight(const QString& title, const QString& showMe)
{
    QVariantMap h;
    h.insert(QStringLiteral("title"), title);
    h.insert(QStringLiteral("description"), QStringLiteral("What it does, in one sentence."));
    h.insert(QStringLiteral("showMe"), showMe);
    return h;
}

} // namespace

void SettingsChromeTest::initTestCase()
{
    initHarness([] {
        // SettingsPanel's unit radios read Units.Metric / Units.Imperial.
        qmlRegisterUncreatableMetaObject(Units::staticMetaObject, "Unabara.Core", 1, 0, "Units", QStringLiteral("enum only"));
    });
}

void SettingsChromeTest::cleanupTestCase()
{
    cleanupHarness();
}

// ── set-up ──────────────────────────────────────────────────────────────

QQmlContext* SettingsChromeTest::settingsContext()
{
    if (!m_settingsContext) {
        m_configStub = create(kSettingsConfigStub);
        m_ffmpegStub = create(kFfmpegInfoStub);
        QObject* mainWindow = create(kMainWindowStub);
        for (QObject* o : { m_configStub, m_ffmpegStub, mainWindow })
            if (o)
                o->setParent(this);
        m_settingsContext = new QQmlContext(m_engine->rootContext(), this);
        m_settingsContext->setContextProperty(QStringLiteral("config"), m_configStub);
        m_settingsContext->setContextProperty(QStringLiteral("ffmpegInfo"), m_ffmpegStub);
        m_settingsContext->setContextProperty(QStringLiteral("mainWindow"), mainWindow);
        resetConfigStub();
    }
    return m_settingsContext;
}

void SettingsChromeTest::resetConfigStub()
{
    QMetaObject::invokeMethod(m_configStub, "reset", Q_ARG(QVariant, QVariant(QDir(m_dir.path()).absolutePath())));
    m_ffmpegStub->setProperty("availableCodecs",
                              QStringList { QStringLiteral("vp9"), QStringLiteral("prores"), QStringLiteral("h264"), QStringLiteral("hevc") });
    settle();
    takeWrites();
}

QStringList SettingsChromeTest::takeWrites()
{
    const QStringList writes = m_configStub->property("writes").toStringList();
    m_configStub->setProperty("writes", QVariantList());
    return writes;
}

QQuickItem* SettingsChromeTest::createSettingsScene()
{
    QQmlContext* context = settingsContext();
    resetConfigStub();
    QQuickItem* scene = createScene(kSettingsScene, QStringLiteral("settings_chrome_test_settings_scene.qml"), context);
    takeWrites();
    return scene;
}

// Scrolls the Settings page so that `item` is inside the viewport.
void SettingsChromeTest::showInPanel(QQuickItem* panel, QQuickItem* item)
{
    QQuickItem* flick = firstOfClass(panel, "QQuickFlickable");
    if (!flick)
        return;
    QQuickItem* content = flick->property("contentItem").value<QQuickItem*>();
    const qreal y = item->mapToItem(content, QPointF(0, 0)).y();
    const qreal maxY = qMax(0.0, flick->property("contentHeight").toReal() - flick->height());
    flick->setProperty("contentY", qBound(0.0, y - 60, maxY));
    settle();
}

void SettingsChromeTest::clickAt(QQuickItem* item)
{
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(item).toPoint());
    settle();
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
    settle();
}

void SettingsChromeTest::comboKey(QQuickItem* combo, Qt::Key key)
{
    combo->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, key);
    settle();
}

// Replaces a SpinBox's text by `text` (typed, not committed).
void SettingsChromeTest::typeInto(QQuickItem* box, const QString& text)
{
    box->forceActiveFocus(Qt::TabFocusReason);
    settle();
    QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
    typeText(m_window, text);
    settle();
}

// ── the Settings tab (SettingsPanel.qml) ────────────────────────────────

// sites.md 6b: each row calls its own Config setter, once per gesture, with
// the right value; the two buttons that main.qml answers emit their signals.
void SettingsChromeTest::settingsRowsCallTheirSetters()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createSettingsScene());
    QVERIFY(scene);
    auto* panel = scene->property("panel").value<QQuickItem*>();
    auto* sink = scene->property("sink").value<QQuickItem*>();
    QVERIFY(panel && sink);
    const auto expect = [&](const QString& step, const QStringList& want) {
        const QStringList got = takeWrites();
        QVERIFY2(got == want, qPrintable(step + QStringLiteral(": wrote [") + got.join(QStringLiteral(", "))
                                         + QStringLiteral("], want [") + want.join(QStringLiteral(", ")) + QLatin1Char(']')));
    };

    // Appearance: the two combos, by keyboard.
    QQuickItem* scheme = afterLabel(panel, QStringLiteral("Theme"));
    QQuickItem* look = afterLabel(panel, QStringLiteral("Style"));
    QVERIFY(scheme && scheme->inherits("QQuickComboBox") && look && look->inherits("QQuickComboBox"));
    showInPanel(panel, scheme);
    QCOMPARE(scheme->property("currentIndex").toInt(), 2);
    comboKey(scheme, Qt::Key_Up);
    expect(QStringLiteral("Theme Up"), { QStringLiteral("uiColorScheme=light") });
    comboKey(scheme, Qt::Key_Up);
    expect(QStringLiteral("Theme Up again"), { QStringLiteral("uiColorScheme=system") });
    comboKey(scheme, Qt::Key_Down);
    comboKey(scheme, Qt::Key_Down);
    expect(QStringLiteral("Theme Down x2"), { QStringLiteral("uiColorScheme=light"), QStringLiteral("uiColorScheme=dark") });
    QCOMPARE(look->property("currentIndex").toInt(), 0);
    comboKey(look, Qt::Key_Down);
    expect(QStringLiteral("Style Down"), { QStringLiteral("uiLook=deepblue") });
    comboKey(look, Qt::Key_Down);
    expect(QStringLiteral("Style Down again"), { QStringLiteral("uiLook=neutral") });

    // General: the unit radios and the two check boxes, by mouse.
    QQuickItem* metric = withText(panel, "QQuickRadioButton", QStringLiteral("Metric (m, °C, bar)"));
    QQuickItem* imperial = withText(panel, "QQuickRadioButton", QStringLiteral("Imperial (ft, °F, psi)"));
    QVERIFY(metric && imperial);
    showInPanel(panel, metric);
    clickAt(imperial);
    expect(QStringLiteral("Imperial"), { QStringLiteral("unitSystem=1") });
    QVERIFY(imperial->property("checked").toBool() && !metric->property("checked").toBool());
    clickAt(metric);
    expect(QStringLiteral("Metric"), { QStringLiteral("unitSystem=0") });
    QVERIFY(metric->property("checked").toBool() && !imperial->property("checked").toBool());
    QQuickItem* updates = withText(panel, "QQuickCheckBox", QStringLiteral("Check for updates at startup"));
    QQuickItem* reopen = withText(panel, "QQuickCheckBox", QStringLiteral("Reopen the last dive at startup"));
    QVERIFY(updates && reopen);
    clickAt(updates);
    expect(QStringLiteral("Check for updates"), { QStringLiteral("checkUpdatesOnStartup=false") });
    clickAt(updates);
    expect(QStringLiteral("Check for updates again"), { QStringLiteral("checkUpdatesOnStartup=true") });
    clickAt(reopen);
    expect(QStringLiteral("Reopen last dive"), { QStringLiteral("reopenLastDiveOnStartup=false") });
    clickAt(reopen);
    expect(QStringLiteral("Reopen last dive again"), { QStringLiteral("reopenLastDiveOnStartup=true") });

    // "Show What's New..." asks main.qml to open the notes.
    QQuickItem* whatsNew = withText(panel, "QQuickButton", QStringLiteral("Show What's New..."));
    QVERIFY(whatsNew);
    clickAt(whatsNew);
    QCOMPARE(scene->property("whatsNew").toInt(), 1);
    expect(QStringLiteral("Show What's New"), {});

    // Templates: the colour-scheme policy combo.
    QQuickItem* policy = afterLabel(panel, QStringLiteral("When a template carries profile colors"));
    QVERIFY(policy && policy->inherits("QQuickComboBox"));
    showInPanel(panel, policy);
    comboKey(policy, Qt::Key_Down);
    expect(QStringLiteral("Policy Down"), { QStringLiteral("profileColorSchemePolicy=always") });
    comboKey(policy, Qt::Key_Down);
    expect(QStringLiteral("Policy Down again"), { QStringLiteral("profileColorSchemePolicy=never") });
    comboKey(policy, Qt::Key_Up);
    comboKey(policy, Qt::Key_Up);
    expect(QStringLiteral("Policy Up x2"), { QStringLiteral("profileColorSchemePolicy=always"), QStringLiteral("profileColorSchemePolicy=ask") });

    // Camera Profiles: Delete removes THAT profile, and its row goes.
    QCOMPARE(visibleWithText(panel, "QQuickButton", QStringLiteral("Delete")).size(), 2);
    QQuickItem* osmoName = withText(panel, "QQuickLabel", QStringLiteral("Osmo Action"));
    QVERIFY(osmoName);
    QQuickItem* osmoDelete = withText(osmoName->parentItem(), "QQuickButton", QStringLiteral("Delete"));
    QVERIFY(osmoDelete);
    showInPanel(panel, osmoDelete);
    clickAt(osmoDelete);
    expect(QStringLiteral("Delete Osmo Action"), { QStringLiteral("removeCameraPairing=Osmo Action") });
    QCOMPARE(visibleWithText(panel, "QQuickButton", QStringLiteral("Delete")).size(), 1);
    QVERIFY(!withText(panel, "QQuickLabel", QStringLiteral("Osmo Action")));

    // Export Defaults: Browse... (the second one) asks main.qml for its
    // folder dialog.
    QQuickItem* exportBrowse = withText(panel, "QQuickButton", QStringLiteral("Browse..."), 1);
    QVERIFY(exportBrowse);
    QCOMPARE(afterLabel(panel, QStringLiteral("Export directory")), exportBrowse->parentItem());
    showInPanel(panel, exportBrowse);
    clickAt(exportBrowse);
    QCOMPARE(scene->property("exportDir").toInt(), 1);
    expect(QStringLiteral("Export directory Browse"), {});

    // The two frame-rate boxes: typed text commits on Return or on focus
    // loss only, clamped to 1-60.
    const struct {
        const char* label;
        const char* key;
        int start;
    } boxes[] = { { "Image sequence frame rate", "frameRate", 10 }, { "Video frame rate", "videoFrameRate", 30 } };
    for (const auto& b : boxes) {
        QQuickItem* box = afterLabel(panel, QLatin1String(b.label));
        QVERIFY2(box && box->inherits("QQuickSpinBox"), b.label);
        showInPanel(panel, box);
        const QString key = QLatin1String(b.key) + QLatin1Char('=');
        QCOMPARE(box->property("value").toInt(), b.start);
        typeInto(box, QStringLiteral("25"));
        expect(QLatin1String(b.key) + QStringLiteral(" typed"), {});
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" Return"), { key + QStringLiteral("25") });
        typeInto(box, QStringLiteral("99"));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" 99 Return"), { key + QStringLiteral("60") });
        QCOMPARE(box->property("value").toInt(), 60);
        typeInto(box, QStringLiteral("0"));
        expect(QLatin1String(b.key) + QStringLiteral(" 0 typed"), {});
        sink->forceActiveFocus();
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" 0 focus loss"), { key + QStringLiteral("1") });
        QCOMPARE(box->property("value").toInt(), 1);
        typeInto(box, QStringLiteral("12"));
        sink->forceActiveFocus();
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" 12 focus loss"), { key + QStringLiteral("12") });
        // A number longer than the limit keeps every typed digit and
        // clamps (the style's validator; "100" stopped at "10" and was
        // stored as 10).
        typeInto(box, QStringLiteral("100"));
        QCOMPARE(box->property("contentItem").value<QQuickItem*>()->property("text").toString(), QStringLiteral("100"));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" 100 Return"), { key + QStringLiteral("60") });
        QCOMPARE(box->property("value").toInt(), 60);
        QCOMPARE(box->property("contentItem").value<QQuickItem*>()->property("text").toString(), QStringLiteral("60"));
        typeInto(box, QStringLiteral("12"));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        expect(QLatin1String(b.key) + QStringLiteral(" 12 Return"), { key + QStringLiteral("12") });
    }

    // The codec combo SHOWS the codec's name (ffmpegInfo.codecDisplayName)
    // and writes its id; the quality combo writes its tier id.
    QQuickItem* codec = afterLabel(panel, QStringLiteral("Video codec"));
    QQuickItem* quality = afterLabel(panel, QStringLiteral("Video quality"));
    QVERIFY(codec && codec->inherits("QQuickComboBox") && quality && quality->inherits("QQuickComboBox"));
    showInPanel(panel, codec);
    QCOMPARE(codec->property("displayText").toString(), QStringLiteral("Name of vp9"));
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("vp9"));
    comboKey(codec, Qt::Key_Down);
    expect(QStringLiteral("Codec Down"), { QStringLiteral("videoCodec=prores") });
    QCOMPARE(codec->property("displayText").toString(), QStringLiteral("Name of prores"));
    comboKey(codec, Qt::Key_Down);
    expect(QStringLiteral("Codec Down again"), { QStringLiteral("videoCodec=h264") });
    // A click on an entry of the open list: the rows show the names, the
    // one clicked reaches Config as its id.
    clickAt(codec);
    QObject* codecPopup = codec->property("popup").value<QObject*>();
    QTRY_VERIFY2(codecPopup->property("opened").toBool(), "the codec list did not open");
    QStringList rowTexts;
    QQuickItem* hevcRow = nullptr;
    for (QQuickItem* it : descendants(codecPopup->property("contentItem").value<QQuickItem*>())) {
        if (!it->inherits("QQuickItemDelegate") || !it->isVisible())
            continue;
        rowTexts << it->property("text").toString();
        if (rowTexts.last() == QLatin1String("Name of hevc"))
            hevcRow = it;
    }
    QCOMPARE(rowTexts, (QStringList { QStringLiteral("Name of vp9"), QStringLiteral("Name of prores"),
                                      QStringLiteral("Name of h264"), QStringLiteral("Name of hevc") }));
    clickAt(hevcRow);
    expect(QStringLiteral("Codec clicked"), { QStringLiteral("videoCodec=hevc") });
    QCOMPARE(codec->property("displayText").toString(), QStringLiteral("Name of hevc"));
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("hevc"));
    QCOMPARE(quality->property("currentIndex").toInt(), 2);
    comboKey(quality, Qt::Key_Down);
    expect(QStringLiteral("Quality Down"), { QStringLiteral("videoQuality=small") });
    comboKey(quality, Qt::Key_Up);
    comboKey(quality, Qt::Key_Up);
    comboKey(quality, Qt::Key_Up);
    expect(QStringLiteral("Quality Up x3"), { QStringLiteral("videoQuality=standard"), QStringLiteral("videoQuality=high"),
                                              QStringLiteral("videoQuality=best") });

    // FFmpeg: Clear empties the override, then disables itself.
    QQuickItem* clear = withText(panel, "QQuickButton", QStringLiteral("Clear"));
    QVERIFY(clear);
    showInPanel(panel, clear);
    QVERIFY(clear->isEnabled());
    clickAt(clear);
    expect(QStringLiteral("FFmpeg Clear"), { QStringLiteral("ffmpegPath=") });
    QVERIFY(!clear->isEnabled());
    clickAt(clear);
    expect(QStringLiteral("FFmpeg Clear while empty"), {});

    sink->forceActiveFocus();
    settle();
}

// sites.md 6a, config -> control: every row follows a setting changed from
// elsewhere — after a user gesture, and where a resync channel backs it,
// after the binding it backs is gone.
void SettingsChromeTest::settingsFollowConfigFromElsewhere()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createSettingsScene());
    QVERIFY(scene);
    auto* panel = scene->property("panel").value<QQuickItem*>();
    auto* sink = scene->property("sink").value<QQuickItem*>();
    QVERIFY(panel && sink);
    // A JS assignment, as the KDE style's SpinBox makes while typing: it
    // removes the plain binding of that property.
    const auto jsWrite = [](QQuickItem* item, const QString& assignment) {
        QQmlExpression e(qmlContext(item), item, assignment);
        e.evaluate();
        QVERIFY2(!e.hasError(), qPrintable(e.error().toString()));
    };

    // The Theme / Style combos: an outside change moves them; a new model
    // (re-translation) re-derives the index (a JS write: the currentIndex
    // binding is gone), and the Connections still moves them afterwards.
    const struct {
        const char* label;
        const char* key;
        const char* ids[3];
    } combos[] = { { "Theme", "uiColorScheme", { "system", "light", "dark" } },
                   { "Style", "uiLook", { "unabara", "deepblue", "neutral" } } };
    for (const auto& c : combos) {
        QQuickItem* combo = afterLabel(panel, QLatin1String(c.label));
        QVERIFY2(combo, c.label);
        m_configStub->setProperty(c.key, QLatin1String(c.ids[1]));
        settle();
        QVERIFY2(combo->property("currentIndex").toInt() == 1, c.key);
        const QStringList model = combo->property("model").toStringList();
        QCOMPARE(model.size(), 3);
        combo->setProperty("model", QStringList(model));
        settle();
        QVERIFY2(combo->property("currentIndex").toInt() == 1, qPrintable(QLatin1String(c.key) + QStringLiteral(" after a model change")));
        m_configStub->setProperty(c.key, QLatin1String(c.ids[2]));
        settle();
        QVERIFY2(combo->property("currentIndex").toInt() == 2, qPrintable(QLatin1String(c.key) + QStringLiteral(" no longer follows config after a model change")));
        m_configStub->setProperty(c.key, QLatin1String(c.ids[0]));
        settle();
        QVERIFY2(combo->property("currentIndex").toInt() == 0, c.key);
    }

    // The codec combo: an outside change moves it; a new codec list keeps
    // the CODEC (not the numeric index); later outside changes still move
    // it (the Connections, the binding being gone).
    QQuickItem* codec = afterLabel(panel, QStringLiteral("Video codec"));
    QVERIFY(codec);
    m_configStub->setProperty("videoCodec", QStringLiteral("prores"));
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("prores"));
    QCOMPARE(codec->property("currentIndex").toInt(), 1);
    QCOMPARE(codec->property("displayText").toString(), QStringLiteral("Name of prores"));
    m_ffmpegStub->setProperty("availableCodecs", QStringList { QStringLiteral("prores"), QStringLiteral("vp9") });
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("prores"));
    m_ffmpegStub->setProperty("availableCodecs", QStringList { QStringLiteral("h264"), QStringLiteral("vp9"), QStringLiteral("prores") });
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("prores"));
    m_configStub->setProperty("videoCodec", QStringLiteral("vp9"));
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("vp9"));
    // ... and after a JS write of its index (the binding certainly gone).
    jsWrite(codec, QStringLiteral("currentIndex = 0"));
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("h264"));
    m_configStub->setProperty("videoCodec", QStringLiteral("prores"));
    settle();
    QCOMPARE(codec->property("codecId").toString(), QStringLiteral("prores"));

    // The frame-rate boxes: an outside change moves them after a typed
    // commit, and after a JS write of `value` (the KDE style's typing).
    const struct {
        const char* label;
        const char* key;
    } boxes[] = { { "Image sequence frame rate", "frameRate" }, { "Video frame rate", "videoFrameRate" } };
    for (const auto& b : boxes) {
        QQuickItem* box = afterLabel(panel, QLatin1String(b.label));
        QVERIFY2(box, b.label);
        showInPanel(panel, box);
        typeInto(box, QStringLiteral("17"));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        QVERIFY2(m_configStub->property(b.key).toInt() == 17, b.key);
        m_configStub->setProperty(b.key, 25.0);
        settle();
        QVERIFY2(box->property("value").toInt() == 25, qPrintable(QLatin1String(b.key) + QStringLiteral(" after a typed commit")));
        jsWrite(box, QStringLiteral("value = 7"));
        settle();
        QVERIFY2(box->property("value").toInt() == 7, b.key);
        m_configStub->setProperty(b.key, 33.0);
        settle();
        QVERIFY2(box->property("value").toInt() == 33, qPrintable(QLatin1String(b.key) + QStringLiteral(" after a JS write of value")));
        sink->forceActiveFocus();
        settle();
    }

    // The radios after a click; the check boxes, the policy and quality
    // combos after a gesture (their plain bindings survive it).
    QQuickItem* metric = withText(panel, "QQuickRadioButton", QStringLiteral("Metric (m, °C, bar)"));
    QQuickItem* imperial = withText(panel, "QQuickRadioButton", QStringLiteral("Imperial (ft, °F, psi)"));
    QVERIFY(metric && imperial);
    showInPanel(panel, metric);
    clickAt(imperial);
    QCOMPARE(m_configStub->property("unitSystem").toInt(), 1);
    m_configStub->setProperty("unitSystem", 0);
    settle();
    QVERIFY2(metric->property("checked").toBool() && !imperial->property("checked").toBool(), "the radios no longer follow config after a click");
    clickAt(imperial);
    clickAt(metric);
    m_configStub->setProperty("unitSystem", 1);
    settle();
    QVERIFY2(imperial->property("checked").toBool() && !metric->property("checked").toBool(), "the radios no longer follow config after a click");

    QQuickItem* updates = withText(panel, "QQuickCheckBox", QStringLiteral("Check for updates at startup"));
    QQuickItem* reopen = withText(panel, "QQuickCheckBox", QStringLiteral("Reopen the last dive at startup"));
    QVERIFY(updates && reopen);
    clickAt(updates);
    clickAt(reopen);
    m_configStub->setProperty("checkUpdatesOnStartup", true);
    m_configStub->setProperty("reopenLastDiveOnStartup", true);
    settle();
    QVERIFY(updates->property("checked").toBool() && reopen->property("checked").toBool());
    m_configStub->setProperty("checkUpdatesOnStartup", false);
    m_configStub->setProperty("reopenLastDiveOnStartup", false);
    settle();
    QVERIFY(!updates->property("checked").toBool() && !reopen->property("checked").toBool());

    QQuickItem* policy = afterLabel(panel, QStringLiteral("When a template carries profile colors"));
    QQuickItem* quality = afterLabel(panel, QStringLiteral("Video quality"));
    QVERIFY(policy && quality);
    comboKey(policy, Qt::Key_Down);
    m_configStub->setProperty("profileColorSchemePolicy", QStringLiteral("never"));
    settle();
    QCOMPARE(policy->property("currentIndex").toInt(), 2);
    comboKey(quality, Qt::Key_Down);
    m_configStub->setProperty("videoQuality", QStringLiteral("best"));
    settle();
    QCOMPARE(quality->property("currentIndex").toInt(), 0);

    // The read-only path fields show config.
    m_configStub->setProperty("ffmpegPath", QStringLiteral("/usr/local/bin/ffmpeg"));
    settle();
    QVERIFY(withText(panel, "QQuickTextField", QStringLiteral("/usr/local/bin/ffmpeg")));

    // Camera profiles: the list follows cameraPairingsChanged (its model is
    // a plain property the Connections reassigns).
    QCOMPARE(visibleWithText(panel, "QQuickButton", QStringLiteral("Delete")).size(), 2);
    QMetaObject::invokeMethod(m_configStub, "removeCameraPairing", Q_ARG(QVariant, QVariant(QStringLiteral("GoPro Hero 12"))));
    settle();
    QCOMPARE(visibleWithText(panel, "QQuickButton", QStringLiteral("Delete")).size(), 1);
    QVERIFY(!withText(panel, "QQuickLabel", QStringLiteral("GoPro Hero 12")));
    QMetaObject::invokeMethod(m_configStub, "removeCameraPairing", Q_ARG(QVariant, QVariant(QStringLiteral("Osmo Action"))));
    settle();
    QVERIFY(visibleWithText(panel, "QQuickButton", QStringLiteral("Delete")).isEmpty());
    QCOMPARE(visibleWithText(panel, "QQuickLabel", QStringLiteral("No camera profiles saved yet.")).size(), 1);

    sink->forceActiveFocus();
    settle();
    resetConfigStub();
}

// The unit radios: a click assigns `checked`, so they follow config through
// Binding elements. Under this test's style a click does not break a plain
// `checked:` binding either, so only the source can tell them apart.
// What's New: the 0.4.0 note about the new interface points at the
// Appearance group, not at the whole Settings tab — the tab hands the group
// to main.qml (showMeTarget) and scrolls itself to it for the flash
// (ensureItemVisible, the call ShowMeFlash makes on its panel).
void SettingsChromeTest::showMeFramesTheAppearanceGroup()
{
    QFile notes(QDir(QStringLiteral(APP_QML_DIR)).filePath(QStringLiteral("../../../resources/whatsnew.json")));
    QVERIFY2(notes.open(QIODevice::ReadOnly), qPrintable(notes.fileName()));
    const QString json = QString::fromUtf8(notes.readAll());
    const qsizetype at = json.indexOf(QLatin1String("\"title\": \"A new interface, the same on every computer\""));
    QVERIFY2(at > 0, "the release note about the new interface is gone");
    static const QRegularExpression showMeRx(QStringLiteral("\"showMe\":\\s*\"([^\"]*)\""));
    QCOMPARE(showMeRx.match(json, at).captured(1), QStringLiteral("settings_appearance"));

    const QString main = qmlCode(QStringLiteral("main.qml"));
    QVERIFY2(main.contains(QLatin1String("case \"settings_appearance\":")), "main.qml has no case for the Appearance target");
    QVERIFY2(main.contains(QLatin1String("settingsPanel.showMeTarget(target)")), "Show me no longer asks the Settings tab for its target");
    QVERIFY2(main.contains(QLatin1String("showMeFlash.flash(group, settingsPanel)")), "Show me no longer scrolls the Settings tab");

    QScopedPointer<QQuickItem> scene(createSettingsScene());
    QVERIFY(scene);
    auto* panel = scene->property("panel").value<QQuickItem*>();
    QVERIFY(panel);
    QVariant ret;
    QVERIFY(QMetaObject::invokeMethod(panel, "showMeTarget", Q_RETURN_ARG(QVariant, ret),
                                      Q_ARG(QVariant, QStringLiteral("settings_appearance"))));
    auto* group = ret.value<QQuickItem*>();
    QVERIFY2(group, "showMeTarget(\"settings_appearance\") returned nothing");
    QVERIFY(group->inherits("QQuickGroupBox"));
    QCOMPARE(group->property("title").toString(), QStringLiteral("Appearance"));
    QVERIFY(QMetaObject::invokeMethod(panel, "showMeTarget", Q_RETURN_ARG(QVariant, ret),
                                      Q_ARG(QVariant, QStringLiteral("no_such_target"))));
    QVERIFY(!ret.value<QQuickItem*>());

    // With the page scrolled to its end the group is out of view; the
    // flash's scroll call brings it back whole.
    QQuickItem* flick = firstOfClass(panel, "QQuickFlickable");
    QVERIFY(flick);
    const qreal maxY = flick->property("contentHeight").toReal() - flick->height();
    QVERIFY2(maxY > 50, "the Settings page does not scroll in this scene: nothing to prove");
    flick->setProperty("contentY", maxY);
    settle();
    QVERIFY2(group->mapToItem(flick, QPointF(0, 0)).y() < 0, "the group is still in view at the end of the page");
    QVERIFY(QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue(group))));
    settle();
    const qreal top = group->mapToItem(flick, QPointF(0, 0)).y();
    QVERIFY2(top >= 0 && top + group->height() <= flick->height(),
             qPrintable(QStringLiteral("after ensureItemVisible the group spans %1 .. %2 of a %3 px view")
                            .arg(top).arg(top + group->height()).arg(flick->height())));
}

void SettingsChromeTest::settingsUnitRadiosKeepTheirBindingElements()
{
    const QString code = qmlCode(QStringLiteral("SettingsPanel.qml"));
    QVERIFY(!code.isEmpty());
    QStringList problems;
    problems << bindingChannelProblem(code, QStringLiteral("metricRadio"), QStringLiteral("checked"),
                                      QStringLiteral("config ? config.unitSystem === Units.Metric : true"));
    problems << bindingChannelProblem(code, QStringLiteral("imperialRadio"), QStringLiteral("checked"),
                                      QStringLiteral("config ? config.unitSystem === Units.Imperial : false"));
    problems.removeAll(QString());
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
}

// ── the release notes (WhatsNewDialog.qml) ──────────────────────────────

void SettingsChromeTest::whatsNewDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene(createScene(kWhatsNewScene, QStringLiteral("settings_chrome_test_whatsnew_scene.qml")));
    QVERIFY(scene);
    QObject* dialog = scene->property("dialog").value<QObject*>();
    QVERIFY(dialog);
    QSignalSpy showMe(dialog, SIGNAL(showMeRequested(QString)));
    QVERIFY(showMe.isValid());
    const auto open = [&] {
        QMetaObject::invokeMethod(dialog, "open");
        QTRY_VERIFY(dialog->property("opened").toBool());
        settle();
    };
    const auto track = [&]() -> QQuickItem* {
        // The reading-progress track: the 6 px rounded bar of the footer row.
        for (QQuickItem* it : descendants(dialog->property("footer").value<QQuickItem*>()))
            if (it->inherits("QQuickRectangle") && qFuzzyCompare(it->property("radius").toReal(), 3.0)
                    && it->parentItem()->inherits("QQuickRowLayout"))
                return it;
        return nullptr;
    };

    // Short notes: one "Show me" (the empty one hidden), no progress track.
    dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"),
                                                           QVariantList { highlight(QStringLiteral("Videos"), QStringLiteral("video")),
                                                                          highlight(QStringLiteral("Quiet"), QString()) },
                                                           1) });
    open();
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QVERIFY(content);
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Version 9.9.0")));
    const QList<QQuickItem*> showMeButtons = visibleWithText(content, "QQuickButton", QStringLiteral("Show me"));
    QCOMPARE(showMeButtons.size(), 1);
    QVERIFY(track());
    QVERIFY2(!track()->isVisible(), "the reading-progress track shows although the notes fit");
    clickAt(showMeButtons.first());
    QCOMPARE(showMe.size(), 1);
    QCOMPARE(showMe.first().first().toString(), QStringLiteral("video"));
    // Close closes.
    QQuickItem* close = withText(dialog->property("footer").value<QQuickItem*>(), "QQuickButton", QStringLiteral("Close"));
    QVERIFY(close);
    clickAt(close);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    // Escape closes.
    open();
    QTest::keyClick(m_window, Qt::Key_Escape);
    settle();
    QTRY_VERIFY(!dialog->property("visible").toBool());

    // Long notes: the track shows.
    dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"), QVariantList(), 40),
                                                   release(QStringLiteral("9.8.0"), QVariantList(), 40) });
    open();
    QVERIFY(track());
    QVERIFY2(track()->isVisible(), "the reading-progress track is hidden although the notes overflow");
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(showMe.size(), 1);
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// ── main.qml's export flow (source pins) ────────────────────────────────

// sites.md 6c: codec / quality / frame rate reach the exporter BEFORE
// createDefaultExportFile() names the file (its extension follows the
// codec) on each path, the batch queue's included; the dialog closes before
// the export runs (an image export runs synchronously inside handleExport).
void SettingsChromeTest::exportSetsCodecQualityAndRateBeforeTheFileName()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    QVERIFY(!main.isEmpty());
    const QString body = functionBody(main, QStringLiteral("handleExport"));
    QVERIFY2(!body.isEmpty(), "no handleExport() in main.qml");
    const qsizetype compositeAt = body.indexOf(QLatin1String("if (exportImagesDialog.compositeMode)"));
    const qsizetype imagesAt = body.indexOf(QLatin1String("else if (exportTypeImages.checked)"));
    QVERIFY2(compositeAt >= 0 && imagesAt > compositeAt, "handleExport() lost its composite / images / video branches");
    const QString composite = body.mid(compositeAt, imagesAt - compositeAt);
    const QString rest = body.mid(imagesAt);

    // The composite path (single clip and batch).
    const qsizetype quality = composite.indexOf(QLatin1String("videoExporter.videoQuality = config.videoQuality"));
    const qsizetype codec = composite.indexOf(QLatin1String("videoExporter.videoCodec = codecComboBox.codecId"));
    const qsizetype size = composite.indexOf(QLatin1String("videoExporter.customResolution = Qt.size(0, 0)"));
    const qsizetype batch = composite.indexOf(QLatin1String("clipExportQueue.start(overlaysOnly)"));
    const qsizetype file = composite.indexOf(QLatin1String("videoExporter.createDefaultExportFile("));
    QVERIFY2(quality >= 0 && codec >= 0 && size >= 0, "the composite path no longer sets quality, codec and size");
    QVERIFY2(batch > 0 && file > 0, "the composite path no longer starts the batch / names the file");
    QVERIFY2(qMax(quality, qMax(codec, size)) < qMin(batch, file), "the composite path names the file / starts the batch before setting codec and quality");
    static const QRegularExpression batchBranch(QStringLiteral(
        "if \\(exportImagesDialog\\.batchMode\\) \\{\\s*clipExportQueue\\.start\\(overlaysOnly\\);?\\s*return;?\\s*\\}"));
    QVERIFY2(composite.contains(batchBranch), "the batch branch is no longer gated on batchMode");
    // ... and the queue names each clip's file before exporting it.
    const QString next = functionBody(main, QStringLiteral("startNext"));
    const qsizetype nextFile = next.indexOf(QLatin1String("videoExporter.createDefaultExportFile("));
    const qsizetype nextExport = next.indexOf(QLatin1String("videoExporter.exportComposite("));
    QVERIFY2(nextFile > 0 && nextExport > nextFile, "the batch queue no longer names a clip's file before its export");

    // The overlay-only video path (after the images path).
    const qsizetype dir = rest.indexOf(QLatin1String("imageExporter.createDefaultExportDir("));
    const qsizetype rate = rest.indexOf(QLatin1String("videoExporter.frameRate = videoFrameRateSpinBox.value"));
    const qsizetype vQuality = rest.indexOf(QLatin1String("videoExporter.videoQuality = config.videoQuality"));
    const qsizetype vCodec = rest.indexOf(QLatin1String("videoExporter.videoCodec = codecComboBox.codecId"));
    const qsizetype vFile = rest.indexOf(QLatin1String("videoExporter.createDefaultExportFile("));
    QVERIFY2(dir > 0 && vFile > dir, "handleExport() lost its images or overlay-video path");
    QVERIFY2(rate > dir && vQuality > dir && vCodec > dir, "the overlay-video path no longer sets frame rate, quality and codec");
    QVERIFY2(qMax(rate, qMax(vQuality, vCodec)) < vFile, "the overlay-video path names the file before setting frame rate, quality and codec");

    // The dialog closes, then the export runs.
    static const QRegularExpression accepted(QStringLiteral(
        "onAccepted: \\{\\s*exportImagesDialog\\.accept\\(\\);?\\s*handleExport\\(\\);?\\s*\\}"));
    QVERIFY2(objectBlock(main, QStringLiteral("exportImagesDialog")).contains(accepted),
             "the export dialog's onAccepted no longer closes the dialog before handleExport()");
}

// sites.md 6c: compositeMode is gated on chooseContent && compositeCapable
// (stale radio state can never flip a tab-0/1 export into composite mode),
// batchMode on compositeMode; the four "What to Export" radios act only in
// a chooser (tab 2) open.
void SettingsChromeTest::exportDialogKeepsItsGates()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    const QString dialog = objectBlock(main, QStringLiteral("exportImagesDialog"));
    QVERIFY(!dialog.isEmpty());
    static const QRegularExpression compositeMode(QStringLiteral(
        "readonly property bool compositeMode:\\s*chooseContent && compositeCapable\\s*"
        "&& \\(exportModeComposited\\.checked \\|\\| exportModePlaced\\.checked\\)\\s"));
    static const QRegularExpression batchMode(QStringLiteral(
        "readonly property bool batchMode:\\s*compositeMode && exportEveryClipCheckbox\\.checked\\s"));
    QVERIFY2(dialog.contains(compositeMode), "compositeMode lost its chooseContent && compositeCapable gate");
    QVERIFY2(dialog.contains(batchMode), "batchMode lost its compositeMode gate");
    static const QRegularExpression gated(QStringLiteral("onCheckedChanged: \\{\\s*if \\(checked && exportImagesDialog\\.chooseContent\\)"));
    for (const char* id : { "exportModeComposited", "exportModePlaced", "exportContentComputer", "exportContentProfile" }) {
        const QString block = objectBlock(main, QLatin1String(id));
        QVERIFY2(!block.isEmpty(), id);
        QVERIFY2(block.contains(gated), qPrintable(QLatin1String(id) + QStringLiteral(": its change handler is not gated on chooseContent")));
    }
}

// sites.md 6c: the toolbar's Export button sets every dialog property and
// resets every inner control it resets today, per tab, BEFORE open().
void SettingsChromeTest::exportButtonResetsTheDialogBeforeOpening()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    const qsizetype start = main.indexOf(QLatin1String("exportImagesDialog.chooseContent = contentTabs.currentIndex === 2"));
    QVERIFY2(start > 0, "the Export button no longer sets chooseContent first");
    const qsizetype openAt = main.indexOf(QLatin1String("exportImagesDialog.open()"), start);
    QVERIFY(openAt > start);
    const QString handler = main.mid(start, openAt - start);
    const qsizetype tab1 = handler.indexOf(QLatin1String("} else if (contentTabs.currentIndex === 1) {"));
    const qsizetype tab0 = handler.indexOf(QLatin1String("} else {"), tab1);
    QVERIFY2(handler.contains(QLatin1String("if (contentTabs.currentIndex === 2) {")) && tab1 > 0 && tab0 > tab1,
             "the Export button lost its per-tab branches");
    const QString video = handler.left(tab1);
    const QString profile = handler.mid(tab1, tab0 - tab1);
    const QString overlay = handler.mid(tab0);
    const auto has = [](const QString& where, const QString& pattern) {
        return where.contains(QRegularExpression(pattern));
    };
    // Tab 2 (Video): capability, generator, content, title, clip count, the
    // batch box unchecked, and the mode / range radios by capability.
    const QStringList videoWrites = {
        QStringLiteral("exportImagesDialog\\.compositeCapable =\\s*clipList\\.activeClip !== null\\s*&& clipList\\.activeClip\\.width > 0\\s*"
                       "&& clipList\\.activeClip\\.durationSeconds > 0"),
        QStringLiteral("exportImagesDialog\\.targetGenerator = overlayGenerator"),
        QStringLiteral("exportImagesDialog\\.contentType = \"dive_computer\""),
        QStringLiteral("exportImagesDialog\\.title = qsTr\\(\"Export for Video\"\\)"),
        QStringLiteral("exportImagesDialog\\.enabledClipCount =\\s*clipList\\.clipsInDiveOrder\\(true\\)\\.length"),
        QStringLiteral("exportEveryClipCheckbox\\.checked = false"),
        QStringLiteral("if \\(exportImagesDialog\\.compositeCapable\\) \\{\\s*exportModeComposited\\.checked = true\\s*"
                       "compositeRangeWhole\\.checked = true\\s*\\} else \\{\\s*exportContentComputer\\.checked = true\\s*"
                       "exportImagesDialog\\.checkDefaultOverlayRange\\(\\)\\s*\\}"),
    };
    for (const QString& w : videoWrites)
        QVERIFY2(has(video, w), qPrintable(QStringLiteral("tab 2: missing ") + w));
    const QStringList profileWrites = {
        QStringLiteral("exportImagesDialog\\.targetGenerator = profileGenerator"),
        QStringLiteral("exportImagesDialog\\.contentType = \"dive_profile\""),
        QStringLiteral("exportImagesDialog\\.title = qsTr\\(\"Export Dive Profile\"\\)"),
        QStringLiteral("exportFullDive\\.checked = true"),
    };
    for (const QString& w : profileWrites)
        QVERIFY2(has(profile, w), qPrintable(QStringLiteral("tab 1: missing ") + w));
    const QStringList overlayWrites = {
        QStringLiteral("exportImagesDialog\\.targetGenerator = overlayGenerator"),
        QStringLiteral("exportImagesDialog\\.contentType = \"dive_computer\""),
        QStringLiteral("exportImagesDialog\\.title = qsTr\\(\"Export Dive Computer Overlay\"\\)"),
        QStringLiteral("exportFullDive\\.checked = true"),
    };
    for (const QString& w : overlayWrites)
        QVERIFY2(has(overlay, w), qPrintable(QStringLiteral("tab 0: missing ") + w));
}

// sites.md 6a / 6c: the export dialog's resync channels (its two frame-rate
// boxes, the codec combo re-deriving its index on a model change and
// following config.videoCodec) and the quality combo writing config (the
// export reads config.videoQuality, not the combo).
void SettingsChromeTest::exportDialogKeepsItsResyncChannels()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    const struct {
        const char* id;
        const char* pattern;
    } channels[] = {
        { "frameRateSpinBox", "Connections \\{\\s*target: config\\s*enabled: config !== null\\s*function onFrameRateChanged\\(\\) \\{\\s*"
                              "frameRateSpinBox\\.value = Math\\.round\\(config\\.frameRate\\)\\s*\\}\\s*\\}" },
        { "videoFrameRateSpinBox", "Connections \\{\\s*target: config\\s*enabled: config !== null\\s*function onVideoFrameRateChanged\\(\\) \\{\\s*"
                                   "videoFrameRateSpinBox\\.value = Math\\.round\\(config\\.videoFrameRate\\)\\s*\\}\\s*\\}" },
        { "videoFrameRateSpinBox", "onValueModified: \\{\\s*if \\(config\\)\\s*config\\.videoFrameRate = value\\s*\\}" },
        { "codecComboBox", "function syncToConfig\\(\\) \\{\\s*var idx = codecIds\\.indexOf\\(config \\? config\\.videoCodec : \"vp9\"\\)\\s*"
                           "currentIndex = idx >= 0 \\? idx : 0\\s*\\}" },
        { "codecComboBox", "onModelChanged: syncToConfig\\(\\)" },
        { "codecComboBox", "Connections \\{\\s*target: config\\s*enabled: config !== null\\s*"
                           "function onVideoCodecChanged\\(\\) \\{ codecComboBox\\.syncToConfig\\(\\) \\}\\s*\\}" },
        { "codecComboBox", "onActivated: \\{\\s*if \\(config\\)\\s*config\\.videoCodec = codecId\\s*\\}" },
        // Shows names, acts on ids: the list is built from codecIds through
        // the one C++ source, and every reader of the choice takes codecId.
        { "codecComboBox", "model: codecIds\\.map\\(function\\(c\\) \\{ return ffmpegInfo\\.codecDisplayName\\(c\\) \\}\\)" },
        { "codecComboBox", "readonly property string codecId: currentIndex >= 0 && currentIndex < codecIds\\.length\\s*"
                           "\\? codecIds\\[currentIndex\\] : \"\"" },
        { "codecComboBox", "currentIndex: Math\\.max\\(0, codecIds\\.indexOf\\(config \\? config\\.videoCodec : \"vp9\"\\)\\)" },
        { "qualityCombo", "readonly property var tiers: \\[\"best\", \"high\", \"standard\", \"small\"\\]" },
        { "qualityCombo", "onActivated: \\{\\s*if \\(config\\)\\s*config\\.videoQuality = tiers\\[currentIndex\\]\\s*\\}" },
    };
    for (const auto& c : channels) {
        const QString block = objectBlock(main, QLatin1String(c.id));
        QVERIFY2(!block.isEmpty(), c.id);
        QVERIFY2(block.contains(QRegularExpression(QLatin1String(c.pattern))),
                 qPrintable(QLatin1String(c.id) + QStringLiteral(": missing ") + QLatin1String(c.pattern)));
    }
    // The codec combo's currentText is the codec's NAME: nothing may read
    // it as the id (the export, the tooltip, the alpha and audio rows read
    // codecId).
    QVERIFY2(!main.contains(QLatin1String("codecComboBox.currentText")), "main.qml reads the codec combo's shown name as its id");
    QVERIFY2(!objectBlock(main, QStringLiteral("codecComboBox")).contains(QLatin1String("currentText")),
             "the codec combo reads its shown name as its id");
    const QString settings = qmlCode(QStringLiteral("SettingsPanel.qml"));
    // objectBlock() is empty for an id it does not find: a renamed combo
    // must not make the two checks pass on nothing.
    QVERIFY2(!objectBlock(main, QStringLiteral("codecComboBox")).isEmpty(), "main.qml has no codecComboBox");
    QVERIFY2(!objectBlock(settings, QStringLiteral("videoCodecCombo")).isEmpty(), "SettingsPanel.qml has no videoCodecCombo");
    QVERIFY2(!objectBlock(settings, QStringLiteral("videoCodecCombo")).contains(QLatin1String("currentText")),
             "the Settings codec combo reads its shown name as its id");
}

// sites.md 6d: the two progress dialogs ignore Escape and a click outside
// (closePolicy NoAutoClose): their Cancel button is the only way to stop an
// export.
void SettingsChromeTest::progressDialogsIgnoreEscapeAndOutsideClicks()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    static const QRegularExpression noAutoClose(QStringLiteral("\\bclosePolicy: Popup\\.NoAutoClose\\b"));
    for (const char* id : { "exportProgressDialog", "videoExportProgressDialog" }) {
        const QString code = dialogCode(main, QLatin1String(id));
        QVERIFY2(!code.isEmpty(), id);
        QVERIFY2(code.count(noAutoClose) == 1, qPrintable(QLatin1String(id) + QStringLiteral(": not closePolicy: Popup.NoAutoClose")));
    }
}

// ── the dialogs moved out of main.qml (chunk 7, pass 0) ─────────────────

namespace {

// What the moved dialogs read from the app's context: `appVersion`
// (UpdateDialog), `config` / `overlayGenerator` / `profileGenerator`
// (TemplateColorsDialog), `mainWindow` (DiveSelectionDialog). Calls are
// noted in each stub's `calls`.
const char kDialogConfigStub[] = R"QML(import QtQuick
QtObject {
    property string profileColorSchemePolicy: "ask"
    // The colour dialog's Recent row. The stub notes the call and keeps
    // the list as the test set it.
    property var recentColors: []
    property var calls: []
    function addRecentColor(c) { calls.push("addRecentColor:" + c) }
}
)QML";
const char kDialogOverlayGeneratorStub[] = R"QML(import QtQuick
QtObject {
    property color primaryColor: "#123456"
    property color secondaryColor: "#abcdef"
    // The colour dialog's Template row.
    property color labelColor: "#3182bc"
    property color valueColor: "#f0f0f0"
    property color shadowColor: "#202020"
    property bool hasPrimaryColor: false
    property bool hasSecondaryColor: false
}
)QML";
const char kDialogProfileGeneratorStub[] = R"QML(import QtQuick
QtObject {
    property var calls: []
    function applyColorScheme(p, s) { calls.push("applyColorScheme:" + p + "," + s) }
}
)QML";
const char kDialogMainWindowStub[] = R"QML(import QtQuick
QtObject {
    property var calls: []
    function selectDiveByIndex(i) { calls.push("selectDiveByIndex:" + i) }
}
)QML";

QVariantMap dive(int number, const QString& site, int index)
{
    QVariantMap d;
    d.insert(QStringLiteral("diveNumber"), number);
    // The name as the parsers give it (parse_utils::diveName).
    d.insert(QStringLiteral("diveName"), number > 0 ? QStringLiteral("Dive #%1").arg(number) : QStringLiteral("Dive"));
    d.insert(QStringLiteral("startText"), QStringLiteral("2026-07-%1 10:00").arg(index));
    d.insert(QStringLiteral("diveSiteName"), site);
    d.insert(QStringLiteral("location"), QString());
    d.insert(QStringLiteral("index"), index);
    return d;
}

} // namespace

QQmlContext* SettingsChromeTest::dialogContext()
{
    if (!m_dialogContext) {
        m_dialogConfig = create(kDialogConfigStub);
        m_dialogOverlayGenerator = create(kDialogOverlayGeneratorStub);
        m_dialogProfileGenerator = create(kDialogProfileGeneratorStub);
        m_dialogMainWindow = create(kDialogMainWindowStub);
        for (QObject* o : { m_dialogConfig, m_dialogOverlayGenerator, m_dialogProfileGenerator, m_dialogMainWindow })
            if (o)
                o->setParent(this);
        m_dialogContext = new QQmlContext(m_engine->rootContext(), this);
        m_dialogContext->setContextProperty(QStringLiteral("config"), m_dialogConfig);
        m_dialogContext->setContextProperty(QStringLiteral("overlayGenerator"), m_dialogOverlayGenerator);
        m_dialogContext->setContextProperty(QStringLiteral("profileGenerator"), m_dialogProfileGenerator);
        m_dialogContext->setContextProperty(QStringLiteral("mainWindow"), m_dialogMainWindow);
        m_dialogContext->setContextProperty(QStringLiteral("appVersion"), QStringLiteral("1.2.3"));
    }
    return m_dialogContext;
}

// `type` (a src/ui/qml dialog file) in a wrapper scene, as main.qml
// declares it: the instance with no property set.
QObject* SettingsChromeTest::createDialog(const QByteArray& type, QScopedPointer<QQuickItem>& scene)
{
    scene.reset(createScene("import QtQuick\nItem {\n    width: 10; height: 10\n    property alias dialog: d\n    " + type
                                + " { id: d }\n}\n",
                            QStringLiteral("settings_chrome_test_dialog_scene.qml"), dialogContext()));
    return scene ? scene->property("dialog").value<QObject*>() : nullptr;
}

bool SettingsChromeTest::openDialog(QObject* dialog)
{
    QMetaObject::invokeMethod(dialog, "open");
    if (!QTest::qWaitFor([&] { return dialog->property("opened").toBool(); }, 3000))
        return false;
    settle();
    return true;
}

// The button `text` of an open dialog: in its content or its footer.
QQuickItem* SettingsChromeTest::dialogButton(QObject* dialog, const QString& text)
{
    for (const char* part : { "contentItem", "footer" })
        if (QQuickItem* b = withText(dialog->property(part).value<QQuickItem*>(), "QQuickAbstractButton", text))
            return b;
    return nullptr;
}

// The x order the PLATFORM gives two standard buttons (`first` / `second`,
// DialogButtonBox enum names, e.g. "Ok" / "Cancel"): true when `first` sits
// left of `second` in a reference box laid out like any dialog footer.
// Tests compare with this, never with a literal order (code.md 1.6).
bool SettingsChromeTest::platformPutsFirstLeft(const char* first, const char* second)
{
    QScopedPointer<QQuickItem> scene(createScene(
        QStringLiteral("import QtQuick\nimport QtQuick.Controls\nItem {\n    width: 400; height: 60\n    property alias box: b\n"
                       "    DialogButtonBox { id: b; width: 400; standardButtons: DialogButtonBox.%1 | DialogButtonBox.%2\n"
                       "        function x0() { return standardButton(DialogButtonBox.%1).x }\n"
                       "        function x1() { return standardButton(DialogButtonBox.%2).x } }\n}\n")
            .arg(QLatin1String(first), QLatin1String(second)).toUtf8(),
        QStringLiteral("settings_chrome_test_reference_box.qml")));
    QObject* box = scene ? scene->property("box").value<QObject*>() : nullptr;
    if (!box) {
        // No reference, no verdict: a silent `false` would turn the order
        // check into a fixed "accept on the right".
        QTest::qFail("the reference button box did not load", __FILE__, __LINE__);
        return false;
    }
    settle();
    QVariant a, b;
    QMetaObject::invokeMethod(box, "x0", Q_RETURN_ARG(QVariant, a));
    QMetaObject::invokeMethod(box, "x1", Q_RETURN_ARG(QVariant, b));
    return a.toReal() < b.toReal();
}

// Escape, then a click outside the dialog (on the modal scrim): both reject
// and close it — or, for a NoAutoClose dialog, both do nothing.
void SettingsChromeTest::checkEscapeAndOutsideClick(QObject* dialog, bool rejects)
{
    QSignalSpy rejected(dialog, SIGNAL(rejected()));
    QSignalSpy accepted(dialog, SIGNAL(accepted()));
    QVERIFY(openDialog(dialog));
    QTest::keyClick(m_window, Qt::Key_Escape);
    settle();
    if (rejects) {
        QTRY_VERIFY2(!dialog->property("visible").toBool(), "Escape does not close the dialog");
        QCOMPARE(rejected.size(), 1);
        QVERIFY(openDialog(dialog));
    } else {
        QVERIFY2(dialog->property("visible").toBool(), "Escape closes a NoAutoClose dialog");
        QCOMPARE(rejected.size(), 0);
    }
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
    settle();
    if (rejects) {
        QTRY_VERIFY2(!dialog->property("visible").toBool(), "a click outside does not close the dialog");
        QCOMPARE(rejected.size(), 2);
    } else {
        QVERIFY2(dialog->property("visible").toBool(), "a click outside closes a NoAutoClose dialog");
        QCOMPARE(rejected.size(), 0);
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
    QCOMPARE(accepted.size(), 0);
}

// The message box: 400 wide and as tall as its message (pass L, L3: no
// fixed 200 px — a long message ran under OK), its title and message as
// set, OK accepts and closes; Escape and a click outside reject it.
void SettingsChromeTest::infoDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("InfoDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QString());
    dialog->setProperty("title", QStringLiteral("Import Error"));
    dialog->setProperty("message", QStringLiteral("Unsupported file format: junk.ssrf"));
    QVERIFY(dialog->property("modal").toBool());
    QVERIFY(openDialog(dialog));
    QCOMPARE(dialog->property("width").toReal(), 400.0);
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    QVERIFY2(dialog->property("height").toReal() < 200.0, "the message box still has its fixed 200 px height");
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QQuickItem* text = withText(content, "QQuickLabel", QStringLiteral("Unsupported file format: junk.ssrf"));
    QVERIFY2(text && text->isVisible(), "the message is not shown");
    QVERIFY(withText(dialog->property("header").value<QQuickItem*>(), "QQuickLabel", QStringLiteral("Import Error")));
    dialog->setProperty("message", QStringLiteral("Failed to create export file"));
    settle();
    QVERIFY2(withText(content, "QQuickLabel", QStringLiteral("Failed to create export file")), "the message does not follow its property");
    QQuickItem* ok = dialogButton(dialog, QStringLiteral("OK"));
    QVERIFY(ok && !dialogButton(dialog, QStringLiteral("Cancel")));
    QSignalSpy accepted(dialog, SIGNAL(accepted()));
    clickAt(ok);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(accepted.size(), 1);
    checkEscapeAndOutsideClick(dialog, true);
}

// The update notice: 450 wide and as tall as its content (B5: no fixed
// 200 px), the two versions in its text; its two buttons are the footer's
// (B5), in the PLATFORM's order for an accept / reject pair, "Open
// Downloads" the highlighted one; Dismiss closes, "Open Downloads" opens
// releaseUrl and closes; Escape and a click outside close it.
// NO KEYBOARD DEFAULT (owner's decision of 2026-12-08): the notice opens by
// itself, a moment after start-up, so a Return or a Space typed for
// something else must open nothing — at the opening no button has the
// focus and Return / Space press nothing, at every opening. Once the user
// has moved onto "Open Downloads" himself (Tab), Return presses it.
void SettingsChromeTest::updateDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("light"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QDesktopServices::setUrlHandler(QStringLiteral("unabara-test"), this, "openTestUrl");
    m_openedUrls.clear();
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("UpdateDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QStringLiteral("Update Available"));
    dialog->setProperty("latestVersion", QStringLiteral("9.9.9"));
    dialog->setProperty("releaseUrl", QStringLiteral("unabara-test://releases/9.9.9"));
    QVERIFY(openDialog(dialog));
    QCOMPARE(dialog->property("width").toReal(), 450.0);
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    QVERIFY2(dialog->property("height").toReal() < 200.0, "the update notice still has its fixed 200 px height");
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QVERIFY2(withText(content, "QQuickLabel", QStringLiteral("A new version of Unabara (9.9.9) is available!\n\nYou are currently running version 1.2.3.")),
             "the notice does not show the two versions");
    QQuickItem* footer = dialog->property("footer").value<QQuickItem*>();
    QQuickItem* dismiss = withText(footer, "QQuickAbstractButton", QStringLiteral("Dismiss"));
    QQuickItem* download = withText(footer, "QQuickAbstractButton", QStringLiteral("Open Downloads"));
    QVERIFY2(dismiss && download, "the two buttons are not the footer's");
    QVERIFY(!withText(content, "QQuickAbstractButton", QStringLiteral("Dismiss")));
    QVERIFY(download->property("highlighted").toBool() && !dismiss->property("highlighted").toBool());
    QVERIFY2((download->x() < dismiss->x()) == platformPutsFirstLeft("Ok", "Cancel"),
             "Open Downloads / Dismiss are not in the platform's accept / reject order");
    for (int opening = 0; opening < 2; ++opening) {
        const QString round = QStringLiteral("opening %1: ").arg(opening + 1);
        QQuickItem* focused = m_window->activeFocusItem();
        QVERIFY2(focused != download && focused != dismiss,
                 qPrintable(round + QStringLiteral("a button of the update notice has the keyboard focus (%1)")
                                        .arg(focused ? focused->property("text").toString() : QString())));
        QVERIFY2(!download->property("visualFocus").toBool() && !dismiss->property("visualFocus").toBool(),
                 qPrintable(round + QStringLiteral("a button shows a focus ring")));
        // The keyboard is in the dialog all the same (Escape closes it, Tab
        // reaches its buttons), not left in the window behind.
        bool inside = false;
        for (QQuickItem* p = focused; p && !inside; p = p->parentItem())
            inside = p == content;
        QVERIFY2(inside, qPrintable(round + QStringLiteral("the keyboard focus is not in the dialog")));
        // Return, keypad Enter and Space press nothing.
        for (const Qt::Key key : { Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space }) {
            QTest::keyClick(m_window, key);
            settle();
            QTest::qWait(60);
            QVERIFY2(dialog->property("visible").toBool() && m_openedUrls.isEmpty(),
                     qPrintable(round + QStringLiteral("key 0x%1 at the opening %2").arg(int(key), 0, 16)
                                    .arg(m_openedUrls.isEmpty() ? QStringLiteral("closed the notice")
                                                                : QStringLiteral("opened the downloads page"))));
        }
        // The user Tabs onto Open Downloads himself: Return presses it (once).
        bool reached = false;
        for (int i = 0; i < 4 && !reached; ++i) {
            QTest::keyClick(m_window, Qt::Key_Tab);
            settle();
            reached = m_window->activeFocusItem() == download;
        }
        QVERIFY2(reached && download->property("visualFocus").toBool(),
                 qPrintable(round + QStringLiteral("Tab does not reach Open Downloads (with its ring)")));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(m_openedUrls, QStringList { QStringLiteral("unabara-test://releases/9.9.9") });
        m_openedUrls.clear();
        // (The second opening starts with the focus scope remembering Open
        // Downloads: it must not come back there.)
        QVERIFY(openDialog(dialog));
    }
    clickAt(dismiss);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(m_openedUrls.isEmpty());
    QVERIFY(openDialog(dialog));
    clickAt(dialogButton(dialog, QStringLiteral("Open Downloads")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(m_openedUrls, QStringList { QStringLiteral("unabara-test://releases/9.9.9") });
    checkEscapeAndOutsideClick(dialog, true);
    QCOMPARE(m_openedUrls.size(), 1);
    QDesktopServices::unsetUrlHandler(QStringLiteral("unabara-test"));
}

// The image-export progress: 400 wide and as tall as its content (pass L,
// L3: no fixed 200 px), the bar follows `value` (0-100),
// Cancel rejects (main.qml stops the exporter there); Escape and a click
// outside do nothing.
void SettingsChromeTest::exportProgressDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("ExportProgressDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QStringLiteral("Exporting Images"));
    QVERIFY(dialog->property("modal").toBool());
    dialog->setProperty("value", 40);
    QVERIFY(openDialog(dialog));
    QCOMPARE(dialog->property("width").toReal(), 400.0);
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    QVERIFY2(dialog->property("height").toReal() < 200.0, "the image-export progress still has its fixed 200 px height");
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Generating overlay images...")));
    QQuickItem* bar = firstOfClass(content, "QQuickProgressBar");
    QVERIFY(bar);
    QCOMPARE(bar->property("value").toReal(), 0.4);
    dialog->setProperty("value", 75);
    settle();
    QCOMPARE(bar->property("value").toReal(), 0.75);
    // The remaining-time line: the exporter's text as it is, in the dim
    // colour; the line holds its place while empty, so the dialog does not
    // change height when the estimate arrives or goes.
    {
        QQuickItem* remaining = namedItem(content, QStringLiteral("remainingLabel"));
        QVERIFY2(remaining, "no remaining-time line");
        QVERIFY(remaining->isVisible());
        QCOMPARE(dialog->property("remainingText").toString(), QString());
        QCOMPARE(remaining->property("text").toString(), QString());
        const qreal emptyHeight = dialog->property("height").toReal();
        const qreal lineHeight = remaining->height();
        QVERIFY2(lineHeight >= 12.0, qPrintable(QStringLiteral("the empty line is %1 px high").arg(lineHeight)));
        for (const QString& text : { QStringLiteral("Estimating the remaining time…"), QStringLiteral("About 1 h 05 min remaining"),
                                     QString() }) {
            dialog->setProperty("remainingText", text);
            settle();
            QCOMPARE(remaining->property("text").toString(), text);
            QCOMPARE(remaining->property("lineCount").toInt(), 1);
            QCOMPARE(remaining->height(), lineHeight);
            QCOMPARE(dialog->property("height").toReal(), emptyHeight);
            QCOMPARE(remaining->property("color").value<QColor>(), m_theme->property("dim").value<QColor>());
        }
    }
    QVERIFY(!dialogButton(dialog, QStringLiteral("OK")));
    QSignalSpy rejected(dialog, SIGNAL(rejected()));
    clickAt(dialogButton(dialog, QStringLiteral("Cancel")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(rejected.size(), 1);
    checkEscapeAndOutsideClick(dialog, false);
}

// The video-export progress: 500 wide, as tall as its content; status, bar,
// percentage and the batch line follow their properties (the batch line
// only while a batch runs); the pulse only while the bar has not moved yet
// (value 0: once the bar moves and the frame counts run, they show the
// activity); Cancel rejects; Escape and a click outside do nothing.
void SettingsChromeTest::videoExportProgressDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("deepblue"), QStringLiteral("light"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("VideoExportProgressDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QStringLiteral("Exporting Video"));
    QCOMPARE(dialog->property("statusText").toString(), QStringLiteral("Preparing..."));
    QVERIFY(openDialog(dialog));
    QCOMPARE(dialog->property("width").toReal(), 500.0);
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    const qreal singleHeight = dialog->property("height").toReal();
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Preparing...")));
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Progress: 0%")));
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("This process can take several minutes depending on video length and settings.\nDo not close the application during export.")));
    QQuickItem* bar = firstOfClass(content, "QQuickProgressBar");
    QVERIFY(bar);
    QQuickItem* pulse = nullptr;
    for (QQuickItem* it : bar->childItems())
        if (it->inherits("QQuickRectangle"))
            pulse = it;
    QVERIFY2(pulse, "no pulse on the bar");
    QVERIFY2(pulse->isVisible(), "no pulse while the bar has not moved yet");
    {
        bool running = false;
        for (QObject* o : pulse->findChildren<QObject*>())
            if (o->inherits("QQuickSequentialAnimation"))
                running = o->property("running").toBool();
        QVERIFY2(running, "the pulse does not travel at 0 %");
    }
    dialog->setProperty("value", 1);
    settle();
    QVERIFY2(!pulse->isVisible(), "the pulse is still shown once the bar moves");
    dialog->setProperty("value", 0);   // the next clip of a batch starts again at 0
    settle();
    QVERIFY2(pulse->isVisible(), "no pulse when the next run starts at 0 %");
    dialog->setProperty("value", 42);
    dialog->setProperty("statusText", QStringLiteral("Encoding frame 126 of 300"));
    settle();
    QCOMPARE(bar->property("value").toReal(), 0.42);
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Progress: 42%")));
    QVERIFY(withText(content, "QQuickLabel", QStringLiteral("Encoding frame 126 of 300")));
    QVERIFY2(!pulse->isVisible(), "the pulse is still shown while the bar moves");
    dialog->setProperty("value", 0);
    settle();
    // Two tones (chunk 8): the Theme.text core alone was 1.78-2.82:1 on the
    // accent fill; a 1 px Theme.textOnAccent edge just outside it reads
    // there. On the track AND on the fill one tone reads >= 3:1, in the
    // four palettes; the edge is drawn only.
    {
        QQuickItem* edge = nullptr;
        for (QQuickItem* it : pulse->childItems())
            if (it->objectName() == QLatin1String("pulseEdge"))
                edge = it;
        QVERIFY2(edge, "no pulseEdge on the pulse");
        QCOMPARE(edge->mapRectToItem(pulse, QRectF(0, 0, edge->width(), edge->height())),
                 QRectF(-1, -1, pulse->width() + 2, pulse->height() + 2));
        QCOMPARE(edge->acceptedMouseButtons(), Qt::NoButton);
        QCOMPARE(edge->property("color").value<QColor>().alpha(), 0);
        // The pulse travels INSIDE the bar, its edge included: from 1 px
        // in to 1 px short of the end (it ran from 0 to the end, and the
        // edge then stuck out of the bar by a pixel on either side).
        {
            int legs = 0;
            for (QObject* o : pulse->findChildren<QObject*>()) {
                if (!o->inherits("QQuickPropertyAnimation"))
                    continue;
                ++legs;
                for (const char* end : { "from", "to" }) {
                    const qreal x = o->property(end).toReal();
                    QVERIFY2(x >= 1.0 && x + pulse->width() <= bar->width() - 1.0,
                             qPrintable(QStringLiteral("the pulse's travel has an end at x = %1 (pulse %2 wide, bar %3)")
                                            .arg(x).arg(pulse->width()).arg(bar->width())));
                }
            }
            QCOMPARE(legs, 2);
        }
        QCOMPARE(edge->property("border").value<QObject*>()->property("width").toReal(), 1.0);
        QStringList faults;
        for (const char* look : { "neutral", "unabara" })
            for (const char* scheme : { "light", "dark" }) {
                setLookAndScheme(QLatin1String(look), QLatin1String(scheme));
                const QColor core = pulse->property("color").value<QColor>();
                const QColor rim = edge->property("border").value<QObject*>()->property("color").value<QColor>();
                const QString combo = QLatin1String(look) + QLatin1Char('-') + QLatin1String(scheme);
                if (core != m_theme->property("text").value<QColor>() || rim != m_theme->property("textOnAccent").value<QColor>())
                    faults << combo + QStringLiteral(": core %1 / edge %2").arg(core.name(), rim.name());
                for (const char* ground : { "border", "accent" }) { // the track, the fill
                    const QColor g = m_theme->property(ground).value<QColor>();
                    const double best = std::max(contrastRatio(core, g), contrastRatio(rim, g));
                    qInfo("%s: pulse on %s: core %.2f, edge %.2f", qPrintable(combo), ground, contrastRatio(core, g),
                          contrastRatio(rim, g));
                    if (best < 3.0)
                        faults << QStringLiteral("%1: pulse on %2 at best %3:1").arg(combo, QLatin1String(ground)).arg(best);
                }
            }
        setLookAndScheme(QStringLiteral("deepblue"), QStringLiteral("light"));
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QLatin1Char('\n'))));
    }
    dialog->setProperty("value", 100);
    settle();
    QVERIFY(!pulse->isVisible());
    // The batch line: hidden for a single clip, shown with the queue's
    // position while a batch runs; the dialog grows with it.
    const QString batchText = QStringLiteral("Clip 2 of 5 — GX010042.MP4");
    QVERIFY(visibleWithText(content, "QQuickLabel", batchText).isEmpty());
    dialog->setProperty("batchPosition", 2);
    dialog->setProperty("batchTotal", 5);
    dialog->setProperty("batchName", QStringLiteral("GX010042.MP4"));
    settle();
    QVERIFY2(visibleWithText(content, "QQuickLabel", batchText).isEmpty(), "the batch line shows for a single clip");
    QCOMPARE(dialog->property("height").toReal(), singleHeight);
    dialog->setProperty("batchActive", true);
    settle();
    QCOMPARE(visibleWithText(content, "QQuickLabel", batchText).size(), 1);
    QVERIFY2(dialog->property("height").toReal() > singleHeight, "the dialog does not grow with the batch line");
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    dialog->setProperty("batchActive", false);
    settle();
    // The remaining-time line: the exporter's text as it is, in the dim
    // colour; the line holds its place while empty, so the dialog does not
    // change height when the estimate arrives or goes.
    {
        QQuickItem* remaining = namedItem(content, QStringLiteral("remainingLabel"));
        QVERIFY2(remaining, "no remaining-time line");
        QVERIFY(remaining->isVisible());
        QCOMPARE(dialog->property("remainingText").toString(), QString());
        QCOMPARE(remaining->property("text").toString(), QString());
        const qreal emptyHeight = dialog->property("height").toReal();
        const qreal lineHeight = remaining->height();
        QVERIFY2(lineHeight >= 12.0, qPrintable(QStringLiteral("the empty line is %1 px high").arg(lineHeight)));
        for (const QString& text : { QStringLiteral("Estimating the remaining time…"), QStringLiteral("About 1 h 05 min remaining"),
                                     QString() }) {
            dialog->setProperty("remainingText", text);
            settle();
            QCOMPARE(remaining->property("text").toString(), text);
            QCOMPARE(remaining->property("lineCount").toInt(), 1);
            QCOMPARE(remaining->height(), lineHeight);
            QCOMPARE(dialog->property("height").toReal(), emptyHeight);
            QCOMPARE(remaining->property("color").value<QColor>(), m_theme->property("dim").value<QColor>());
        }
    }
    QVERIFY(!dialogButton(dialog, QStringLiteral("OK")));
    QSignalSpy rejected(dialog, SIGNAL(rejected()));
    clickAt(dialogButton(dialog, QStringLiteral("Cancel")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(rejected.size(), 1);
    checkEscapeAndOutsideClick(dialog, false);
}

// The template-colours question: 450 wide, as tall as its content, the
// template's name in its text; its two buttons are the footer's (B5), in
// the PLATFORM's order for a yes / no pair, Apply the highlighted one with
// the keyboard focus at the opening (B2) and pressed by Return (B1);
// "Remember" is unchecked at every opening;
// No writes "never" only when remembered and never applies; Apply applies
// the overlay generator's two colours and writes "always" only when
// remembered; Escape and a click outside close it with nothing written.
void SettingsChromeTest::templateColorsDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("TemplateColorsDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QStringLiteral("Apply Template Colors?"));
    dialog->setProperty("templateName", QStringLiteral("HUD Sonar Reticle"));
    const auto applied = [&] {
        const QStringList calls = m_dialogProfileGenerator->property("calls").toStringList();
        m_dialogProfileGenerator->setProperty("calls", QVariantList());
        return calls;
    };
    const auto policy = [&] { return m_dialogConfig->property("profileColorSchemePolicy").toString(); };
    const QString apply = QStringLiteral("applyColorScheme:#123456,#abcdef");
    m_dialogConfig->setProperty("profileColorSchemePolicy", QStringLiteral("ask"));
    applied();

    const struct {
        const char* button;
        bool remember;
        const char* policyAfter;
        bool applies;
    } cases[] = { { "No", false, "ask", false }, { "No", true, "never", false },
                  { "Apply", false, "ask", true }, { "Apply", true, "always", true } };
    for (const auto& c : cases) {
        const QString tag = QLatin1String(c.button) + (c.remember ? QStringLiteral(" + Remember: ") : QStringLiteral(": "));
        m_dialogConfig->setProperty("profileColorSchemePolicy", QStringLiteral("ask"));
        QVERIFY(openDialog(dialog));
        QCOMPARE(dialog->property("width").toReal(), 450.0);
        QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
        QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
        QVERIFY(withText(content, "QQuickLabel",
                         QStringLiteral("The template \"HUD Sonar Reticle\" comes with a color scheme.\n\nApply it to the dive profile "
                                        "(curve, indicator, grid and deco zone colors)?")));
        QQuickItem* remember = withText(content, "QQuickCheckBox", QStringLiteral("Remember my choice for all templates"));
        QVERIFY(remember);
        QVERIFY2(!remember->property("checked").toBool(), qPrintable(tag + QStringLiteral("Remember is checked at opening")));
        QQuickItem* footer = dialog->property("footer").value<QQuickItem*>();
        QQuickItem* applyButton = withText(footer, "QQuickAbstractButton", QStringLiteral("Apply"));
        QQuickItem* noButton = withText(footer, "QQuickAbstractButton", QStringLiteral("No"));
        QVERIFY2(applyButton && noButton, "the two buttons are not the footer's");
        QVERIFY(applyButton->property("highlighted").toBool() && !noButton->property("highlighted").toBool());
        QVERIFY2((applyButton->x() < noButton->x()) == platformPutsFirstLeft("Yes", "No"),
                 "Apply / No are not in the platform's yes / no order");
        QVERIFY2(m_window->activeFocusItem() == applyButton && applyButton->property("visualFocus").toBool(),
                 qPrintable(tag + QStringLiteral("Apply does not have the focus (with its ring) at the opening")));
        if (c.remember)
            clickAt(remember);
        QCOMPARE(remember->property("checked").toBool(), c.remember);
        clickAt(dialogButton(dialog, QLatin1String(c.button)));
        QTRY_VERIFY2(!dialog->property("visible").toBool(), qPrintable(tag + QStringLiteral("still open")));
        QVERIFY2(policy() == QLatin1String(c.policyAfter), qPrintable(tag + QStringLiteral("policy ") + policy()));
        const QStringList calls = applied();
        QVERIFY2(calls == (c.applies ? QStringList { apply } : QStringList()), qPrintable(tag + calls.join(QStringLiteral(", "))));
    }
    // Return applies (Apply has the focus), Remember unchecked: nothing written.
    m_dialogConfig->setProperty("profileColorSchemePolicy", QStringLiteral("ask"));
    QVERIFY(openDialog(dialog));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(policy(), QStringLiteral("ask"));
    QCOMPARE(applied(), QStringList { apply });
    // Remember checked, then Escape, then a click outside: each closes it
    // with nothing written (No's role is a reject too: its "never" must stay
    // in No's own click, B5), nothing applied.
    for (const bool escape : { true, false }) {
        m_dialogConfig->setProperty("profileColorSchemePolicy", QStringLiteral("ask"));
        QVERIFY(openDialog(dialog));
        clickAt(withText(dialog->property("contentItem").value<QQuickItem*>(), "QQuickCheckBox", QStringLiteral("Remember my choice for all templates")));
        if (escape)
            QTest::keyClick(m_window, Qt::Key_Escape);
        else
            QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
        settle();
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY2(policy() == QLatin1String("ask"), qPrintable(QStringLiteral("Remember + %1 wrote the policy '%2'")
                                                                  .arg(escape ? QStringLiteral("Escape") : QStringLiteral("a click outside"), policy())));
        QVERIFY(applied().isEmpty());
    }
    // Remember checked, then Escape / a click outside: closed, nothing
    // written, nothing applied — and Remember is unchecked at the next opening.
    m_dialogConfig->setProperty("profileColorSchemePolicy", QStringLiteral("ask"));
    QVERIFY(openDialog(dialog));
    clickAt(withText(dialog->property("contentItem").value<QQuickItem*>(), "QQuickCheckBox", QStringLiteral("Remember my choice for all templates")));
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    checkEscapeAndOutsideClick(dialog, true);
    QCOMPARE(policy(), QStringLiteral("ask"));
    QVERIFY(applied().isEmpty());
}

// The Select Dive dialog: 500 x 400; show() lists the dives and resets the
// selection; a click selects (the highlighted row); OK with a row chosen
// selects that dive; a double click selects and accepts; Cancel, Escape
// and a click outside close it with nothing selected.
void SettingsChromeTest::diveSelectionDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("light"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("DiveSelectionDialog", scene);
    QVERIFY(dialog);
    QCOMPARE(dialog->property("title").toString(), QStringLiteral("Select Dive"));
    const auto selected = [&] {
        const QStringList calls = m_dialogMainWindow->property("calls").toStringList();
        m_dialogMainWindow->setProperty("calls", QVariantList());
        return calls;
    };
    selected();
    const QVariantList dives = { dive(441, QStringLiteral("Lobos"), 10), dive(442, QStringLiteral("Monastery"), 11),
                                 dive(443, QStringLiteral("Point Lobos"), 12) };
    const auto show = [&] {
        QMetaObject::invokeMethod(dialog, "show", Q_ARG(QVariant, QVariant(dives)));
        QTRY_VERIFY(dialog->property("opened").toBool());
        settle();
    };
    const auto rows = [&] {
        QList<QQuickItem*> out;
        for (QQuickItem* it : descendants(dialog->property("contentItem").value<QQuickItem*>()))
            if (it->inherits("QQuickItemDelegate") && it->isVisible())
                out << it;
        std::sort(out.begin(), out.end(), [](QQuickItem* a, QQuickItem* b) { return a->y() < b->y(); });
        return out;
    };
    const auto highlightedRows = [&] {
        int n = 0;
        for (QQuickItem* r : rows())
            n += r->property("highlighted").toBool() ? 1 : 0;
        return n;
    };

    show();
    QCOMPARE(dialog->property("width").toReal(), 500.0);
    QCOMPARE(dialog->property("height").toReal(), 400.0);
    QCOMPARE(rows().size(), 3);
    QVERIFY(withText(rows().at(1), "QQuickLabel", QStringLiteral("Dive #442")));
    QVERIFY(withText(rows().at(1), "QQuickLabel", QStringLiteral("2026-07-11 10:00 - Monastery")));
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), -1);
    QCOMPARE(highlightedRows(), 0);
    // A click selects; OK loads that dive.
    clickAt(rows().at(1));
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 1);
    QVERIFY(rows().at(1)->property("highlighted").toBool());
    QCOMPARE(highlightedRows(), 1);
    QVERIFY(dialog->property("visible").toBool());
    QVERIFY(selected().isEmpty());
    clickAt(dialogButton(dialog, QStringLiteral("OK")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(selected(), QStringList { QStringLiteral("selectDiveByIndex:11") });
    // show() again: the selection is reset.
    show();
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), -1);
    QCOMPARE(highlightedRows(), 0);
    // A click, then Cancel: nothing loaded.
    clickAt(rows().at(2));
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 2);
    clickAt(dialogButton(dialog, QStringLiteral("Cancel")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(selected().isEmpty());
    // A double click selects and accepts.
    show();
    QSignalSpy accepted(dialog, SIGNAL(accepted()));
    QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(rows().at(2)).toPoint());
    settle();
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(accepted.size(), 1);
    QCOMPARE(selected(), QStringList { QStringLiteral("selectDiveByIndex:12") });
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
    // Escape and a click outside reject, with a row chosen (open() keeps
    // the selection, show() would reset it): nothing loaded.
    show();
    clickAt(rows().at(0));
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 0);
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    checkEscapeAndOutsideClick(dialog, true);
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 0);
    QVERIFY(selected().isEmpty());
    // A row is named as its dive is — the parser's name, the one the
    // toolbar shows: a dive without a number reads "Dive" (it read
    // "Dive #0", built here from the number).
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    const QVariantList mixed = { dive(0, QStringLiteral("Lobos"), 20), dive(7, QStringLiteral("Monastery"), 21) };
    QMetaObject::invokeMethod(dialog, "show", Q_ARG(QVariant, QVariant(mixed)));
    QTRY_VERIFY(dialog->property("opened").toBool());
    settle();
    QCOMPARE(rows().size(), 2);
    QVERIFY(withText(rows().at(0), "QQuickLabel", QStringLiteral("Dive")));
    QVERIFY(!withText(rows().at(0), "QQuickLabel", QStringLiteral("Dive #0")));
    QVERIFY(withText(rows().at(1), "QQuickLabel", QStringLiteral("Dive #7")));
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
}

// The app's colour dialog (ColorPickerDialog.qml, the approved mock of
// 2026-12-11), used as Qt's ColorDialog was: the site writes selectedColor,
// opens, and reads selectedColor on accepted.
//  - A colour written, typed or clicked is kept to the bit (it is stored,
//    not computed from the marker); only the area and the hue strip compute.
//  - The hue handle stays where it is on a grey or on black.
//  - Hex and the three boxes commit on Return / focus loss and never accept
//    the dialog; text that is not a colour changes nothing and is replaced
//    by the stored colour.
//  - OK notes the colour as a recent one; Cancel, Escape and a click
//    outside note nothing.
void SettingsChromeTest::colorPickerDialogKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("light"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("ColorPickerDialog", scene);
    QVERIFY(dialog);
    dialog->setProperty("overlay", QVariant::fromValue(m_dialogOverlayGenerator));
    m_dialogConfig->setProperty("recentColors", QStringList { QStringLiteral("#e05050"), QStringLiteral("#3cb371") });
    const auto noted = [&] {
        const QStringList calls = m_dialogConfig->property("calls").toStringList();
        m_dialogConfig->setProperty("calls", QVariantList());
        return calls;
    };
    noted();
    const auto part = [&](const char* name) -> QQuickItem* {
        for (QQuickItem* it : descendants(dialog->property("contentItem").value<QQuickItem*>()))
            if (it->objectName() == QLatin1String(name))
                return it;
        return nullptr;
    };
    const auto swatches = [&](const char* row) {
        QList<QQuickItem*> out;
        for (QQuickItem* it : descendants(part(row)))
            if (it->inherits("QQuickButton") && it->isVisible())
                out << it;
        std::sort(out.begin(), out.end(), [](QQuickItem* a, QQuickItem* b) { return a->x() < b->x(); });
        return out;
    };
    const auto color = [&] { return dialog->property("selectedColor").value<QColor>(); };
    const auto name = [&] { return color().name(); };
    const auto openOn = [&](const char* hex) {
        dialog->setProperty("selectedColor", QColor(QLatin1String(hex)));
        return openDialog(dialog);
    };
    const auto clickIn = [&](QQuickItem* item, qreal x, qreal y) {
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(x, y)).toPoint());
        settle();
    };
    const auto key = [&](Qt::Key k) {
        QTest::keyClick(m_window, k);
        settle();
    };
    QSignalSpy accepted(dialog, SIGNAL(accepted()));
    QSignalSpy rejected(dialog, SIGNAL(rejected()));

    // Opens on the colour it was given; fits the smallest window.
    QVERIFY(openOn("#3182bc"));
    QCOMPARE(dialog->property("width").toReal(), 462.0);
    QVERIFY2(dialog->property("height").toReal() <= 480.0,
             qPrintable(QStringLiteral("%1 px high: more than a 520 px window shows").arg(dialog->property("height").toReal())));
    QQuickItem* area = part("colorArea");
    QQuickItem* strip = part("hueStrip");
    QQuickItem* hexField = part("hexField");
    QQuickItem* red = part("redBox");
    QQuickItem* green = part("greenBox");
    QQuickItem* blue = part("blueBox");
    QVERIFY(area && strip && hexField && red && green && blue && part("colorBefore") && part("colorAfter"));
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#3182BC"));
    QCOMPARE(red->property("value").toInt(), 0x31);
    QCOMPARE(green->property("value").toInt(), 0x82);
    QCOMPARE(blue->property("value").toInt(), 0xbc);
    QCOMPARE(part("colorBefore")->property("color").value<QColor>().name(), QStringLiteral("#3182bc"));
    QCOMPARE(part("colorAfter")->property("color").value<QColor>().name(), QStringLiteral("#3182bc"));
    // Return at the opening = OK: the colour comes back untouched, noted.
    key(Qt::Key_Return);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(accepted.size(), 1);
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QCOMPARE(noted(), QStringList { QStringLiteral("addRecentColor:#3182bc") });

    // The area: its right-top corner is the full colour of the hue, its
    // bottom black — and black leaves the hue handle where it was.
    QVERIFY(openOn("#3182bc"));
    const qreal hueBefore = dialog->property("hue").toReal();
    clickIn(area, area->width() - 1, 0);
    QCOMPARE(color().hsvSaturation(), 255);
    QCOMPARE(color().value(), 255);
    QVERIFY(qAbs(color().hsvHueF() - hueBefore) < 0.01);
    QCOMPARE(hexField->property("text").toString(), name().toUpper());
    QCOMPARE(part("colorBefore")->property("color").value<QColor>().name(), QStringLiteral("#3182bc"));
    QCOMPARE(part("colorAfter")->property("color").value<QColor>().name(), name());
    QVERIFY(area->hasActiveFocus());
    clickIn(area, 3, area->height() - 1);
    QCOMPARE(name(), QStringLiteral("#000000"));
    QCOMPARE(dialog->property("hue").toReal(), hueBefore);
    // The hue strip: a third of the way is green.
    clickIn(area, area->width() - 1, 0);
    clickIn(strip, (strip->width() - 1) / 3, strip->height() / 2);
    QVERIFY2(qAbs(color().hsvHue() - 120) <= 2, qPrintable(name()));
    QCOMPARE(color().hsvSaturation(), 255);
    QVERIFY(strip->hasActiveFocus());
    // Arrow keys: one step of the strip, one of the area.
    const qreal hueAt = dialog->property("hue").toReal();
    key(Qt::Key_Right);
    QVERIFY(qAbs(dialog->property("hue").toReal() - (hueAt + 1.0 / 360)) < 1e-6);
    key(Qt::Key_Left);
    QVERIFY(qAbs(dialog->property("hue").toReal() - hueAt) < 1e-6);
    area->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Left);
    key(Qt::Key_Down);
    QVERIFY(qAbs(dialog->property("sat").toReal() - 0.99) < 1e-6);
    QVERIFY(qAbs(dialog->property("val").toReal() - 0.99) < 1e-6);
    // Tab order: area, strip, hex, red, green, blue, the first swatch.
    key(Qt::Key_Tab);
    QVERIFY(strip->hasActiveFocus());
    key(Qt::Key_Tab);
    QVERIFY(hexField->hasActiveFocus());
    key(Qt::Key_Tab);
    QVERIFY(red->hasActiveFocus());
    key(Qt::Key_Tab);
    QVERIFY(green->hasActiveFocus());
    key(Qt::Key_Tab);
    QVERIFY(blue->hasActiveFocus());
    key(Qt::Key_Tab);
    QCOMPARE(swatches("templateColors").size(), 3);
    QVERIFY(swatches("templateColors").first()->hasActiveFocus());
    // Return on a swatch neither picks nor accepts; Space picks it.
    const QString beforeSwatch = name();
    key(Qt::Key_Return);
    QVERIFY(dialog->property("opened").toBool());
    QCOMPARE(name(), beforeSwatch);
    key(Qt::Key_Space);
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QVERIFY(dialog->property("opened").toBool());
    // Return with the keyboard on the area accepts.
    area->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Return);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(accepted.size(), 2);
    QCOMPARE(noted(), QStringList { QStringLiteral("addRecentColor:#3182bc") });

    // Hex: with or without "#", three or six digits, any case; Return
    // commits and does not accept.
    QVERIFY(openOn("#3182bc"));
    typeInto(hexField, QStringLiteral("#AbCdEf"));
    QCOMPARE(name(), QStringLiteral("#3182bc"));           // nothing while typing
    key(Qt::Key_Return);
    QVERIFY(dialog->property("opened").toBool());
    QCOMPARE(name(), QStringLiteral("#abcdef"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#ABCDEF"));
    QCOMPARE(red->property("value").toInt(), 0xab);
    QCOMPARE(blue->property("value").toInt(), 0xef);
    typeInto(hexField, QStringLiteral("123"));
    key(Qt::Key_Return);
    QCOMPARE(name(), QStringLiteral("#112233"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#112233"));
    // Not a colour: nothing changes, the field shows the stored colour
    // again (Return, then focus loss; the stored colour typed in lower
    // case too).
    typeInto(hexField, QStringLiteral("zzz"));
    key(Qt::Key_Return);
    QCOMPARE(name(), QStringLiteral("#112233"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#112233"));
    typeInto(hexField, QStringLiteral("#11223"));
    key(Qt::Key_Tab);
    QCOMPARE(name(), QStringLiteral("#112233"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#112233"));
    typeInto(hexField, QStringLiteral("#aabbcc"));
    key(Qt::Key_Return);
    typeInto(hexField, QStringLiteral("#aabbcc"));
    key(Qt::Key_Return);
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#AABBCC"));
    // A later change still shows: the field's binding is alive.
    dialog->setProperty("selectedColor", QColor(QStringLiteral("#010203")));
    settle();
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#010203"));
    // A grey and black are kept to the bit, and leave the hue handle alone.
    const qreal hueTyped = dialog->property("hue").toReal();
    typeInto(hexField, QStringLiteral("808080"));
    key(Qt::Key_Return);
    QCOMPARE(name(), QStringLiteral("#808080"));
    typeInto(hexField, QStringLiteral("000000"));
    key(Qt::Key_Return);
    QCOMPARE(name(), QStringLiteral("#000000"));
    QCOMPARE(dialog->property("hue").toReal(), hueTyped);

    // Red / Green / Blue: typed (clamped), stepped, exact.
    typeInto(red, QStringLiteral("300"));
    key(Qt::Key_Return);
    QVERIFY(dialog->property("opened").toBool());
    QCOMPARE(name(), QStringLiteral("#ff0000"));
    QCOMPARE(red->property("value").toInt(), 255);
    green->forceActiveFocus(Qt::TabFocusReason);
    settle();
    key(Qt::Key_Up);
    QCOMPARE(name(), QStringLiteral("#ff0100"));
    typeInto(blue, QStringLiteral("128"));
    key(Qt::Key_Tab);
    QCOMPARE(name(), QStringLiteral("#ff0180"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#FF0180"));
    typeInto(red, QStringLiteral("17"));
    key(Qt::Key_Return);
    QCOMPARE(name(), QStringLiteral("#110180"));
    // The boxes follow a colour set elsewhere (their bindings are alive).
    clickIn(part("colorBefore"), 5, 5);
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QCOMPARE(red->property("value").toInt(), 0x31);
    QCOMPARE(green->property("value").toInt(), 0x82);

    // A click on Before while the dialog still shows it: text typed and
    // not committed goes too (the click takes the focus first, as every
    // other click in the dialog does) — it would come back at OK.
    typeInto(hexField, QStringLiteral("#ff0000"));
    clickIn(part("colorBefore"), 5, 5);
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#3182BC"));
    typeInto(red, QStringLiteral("200"));
    clickIn(part("colorBefore"), 5, 5);
    QCOMPARE(name(), QStringLiteral("#3182bc"));
    QCOMPARE(red->property("displayText").toString(), QStringLiteral("49"));

    // The Template row: label, data, shadow; the scheme pair when set.
    QCOMPARE(swatches("templateColors").size(), 3);
    clickAt(swatches("templateColors").at(1));
    QCOMPARE(name(), QStringLiteral("#f0f0f0"));
    clickAt(swatches("templateColors").at(2));
    QCOMPARE(name(), QStringLiteral("#202020"));
    m_dialogOverlayGenerator->setProperty("hasPrimaryColor", true);
    m_dialogOverlayGenerator->setProperty("hasSecondaryColor", true);
    settle();
    QCOMPARE(swatches("templateColors").size(), 5);
    clickAt(swatches("templateColors").at(4));
    QCOMPARE(name(), QStringLiteral("#abcdef"));
    m_dialogOverlayGenerator->setProperty("hasPrimaryColor", false);
    m_dialogOverlayGenerator->setProperty("hasSecondaryColor", false);
    // The Recent row; "None yet" without any.
    QCOMPARE(swatches("recentColors").size(), 2);
    QVERIFY(!part("recentColorsHint")->isVisible());
    clickAt(swatches("recentColors").at(1));
    QCOMPARE(name(), QStringLiteral("#3cb371"));
    m_dialogConfig->setProperty("recentColors", QStringList());
    settle();
    QCOMPARE(swatches("recentColors").size(), 0);
    QVERIFY(part("recentColorsHint")->isVisible());
    m_dialogConfig->setProperty("recentColors", QStringList { QStringLiteral("#e05050"), QStringLiteral("#3cb371") });
    settle();

    // A hex typed and not committed, then a click on OK: the click takes
    // the focus, which commits, before the dialog accepts.
    typeInto(hexField, QStringLiteral("#445566"));
    QCOMPARE(name(), QStringLiteral("#3cb371"));
    QVERIFY(noted().isEmpty());
    clickAt(dialogButton(dialog, QStringLiteral("OK")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(accepted.size(), 3);
    QCOMPARE(noted(), QStringList { QStringLiteral("addRecentColor:#445566") });
    QCOMPARE(name(), QStringLiteral("#445566"));

    // Cancel notes nothing, whatever was picked.
    QVERIFY(openOn("#3182bc"));
    QCOMPARE(part("colorBefore")->property("color").value<QColor>().name(), QStringLiteral("#3182bc"));
    QCOMPARE(hexField->property("text").toString(), QStringLiteral("#3182BC"));
    clickIn(area, 40, 40);
    QVERIFY(name() != QStringLiteral("#3182bc"));
    clickAt(dialogButton(dialog, QStringLiteral("Cancel")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(rejected.size(), 1);
    QCOMPARE(accepted.size(), 3);
    QVERIFY(noted().isEmpty());
    // Escape and a click outside reject.
    checkEscapeAndOutsideClick(dialog, true);
    QVERIFY(noted().isEmpty());
    QTest::mouseMove(m_window, QPoint(m_window->width() - 4, m_window->height() - 4));
}

// What stayed in main.qml when the dialogs moved out (source pins): every
// opener sets what it set before, through the same property names; the
// image Cancel stops the image exporter; the video Cancel keeps its batch
// gap branch (reset the queue, say so) before stopping the video exporter;
// the batch line follows the clip export queue.
void SettingsChromeTest::mainQmlKeepsTheDialogsOpenersAndCancelPaths()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    QVERIFY(!main.isEmpty());
    // The message box: 11 openers, each setting title and message first.
    static const QRegularExpression messageOpener(QStringLiteral(
        "messageDialog\\.title = qsTr\\(\"[^\"]+\"\\);?\\s*messageDialog\\.message = [^\\n]+\\n(\\s*\\.arg\\([^\\n]*\\n)*\\s*messageDialog\\.open\\(\\);?"));
    QCOMPARE(main.count(QLatin1String("messageDialog.open()")), 11);
    QCOMPARE(main.count(messageOpener), 11);
    // The update notice: two openers (the update check, and the notice
    // held back while What's New was open), each setting both properties.
    static const QRegularExpression updateOpener(QStringLiteral(
        "updateDialog\\.latestVersion = [^\\n]+\\n\\s*updateDialog\\.releaseUrl = [^\\n]+\\n(\\s*[^\\n]*\\n)?\\s*updateDialog\\.open\\(\\)"));
    QCOMPARE(main.count(QLatin1String("updateDialog.open()")), 2);
    QCOMPARE(main.count(updateOpener), 2);
    // The template-colours question and the Select Dive dialog.
    QVERIFY(main.contains(QRegularExpression(QStringLiteral(
        "templateColorsDialog\\.templateName = overlayGenerator\\.templateDisplayName\\(filePath\\)\\s*templateColorsDialog\\.open\\(\\)"))));
    QCOMPARE(main.count(QLatin1String("diveSelectionDialog.show(dives)")), 1);
    // The progress dialogs: fed by the exporters' handlers.
    QVERIFY(main.contains(QLatin1String("exportProgressDialog.value = progress")));
    QVERIFY(main.contains(QLatin1String("videoExportProgressDialog.value = progress")));
    QVERIFY(main.contains(QLatin1String("videoExportProgressDialog.statusText = message")));
    // Their remaining-time line: each bound to its own exporter's.
    QVERIFY2(objectBlock(main, QStringLiteral("exportProgressDialog")).contains(QLatin1String("remainingText: imageExporter.remainingText")),
             "the image progress does not show the image exporter's remaining time");
    QVERIFY2(objectBlock(main, QStringLiteral("videoExportProgressDialog")).contains(QLatin1String("remainingText: videoExporter.remainingText")),
             "the video progress does not show the video exporter's remaining time");

    // The Cancel paths, in main.qml.
    const QString image = objectBlock(main, QStringLiteral("exportProgressDialog"));
    QVERIFY2(image.contains(QRegularExpression(QStringLiteral("onRejected: \\{\\s*imageExporter\\.cancelExport\\(\\)\\s*\\}"))),
             "the image progress Cancel no longer stops the image exporter");
    const QString video = objectBlock(main, QStringLiteral("videoExportProgressDialog"));
    static const QRegularExpression videoCancel(QStringLiteral(
        "onRejected: \\{\\s*if \\(clipExportQueue\\.active && !videoExporter\\.busy\\) \\{\\s*"
        "var done = clipExportQueue\\.exported\\s*var total = clipExportQueue\\.paths\\.length\\s*clipExportQueue\\.reset\\(\\)\\s*"
        "toast\\.show\\(qsTr\\(\"Export cancelled after %1 of %2 clips\\.\"\\)\\s*\\.arg\\(done\\)\\.arg\\(total\\)\\)\\s*return\\s*\\}\\s*"
        "videoExporter\\.cancelExport\\(\\);?\\s*\\}"));
    QVERIFY2(video.contains(videoCancel), "the video progress Cancel lost its batch-gap branch or its exporter cancel");
    for (const char* binding : { "batchActive: clipExportQueue.active", "batchPosition: clipExportQueue.position",
                                 "batchTotal: clipExportQueue.paths.length", "batchName: clipExportQueue.currentName" })
        QVERIFY2(video.contains(QLatin1String(binding)), binding);
}

// ── chunk 7, pass B: what the owner asked for ───────────────────────────

// B1: Return / keypad Enter in an app dialog = a click on its accept button
// — at the opening, with nothing focused by hand. Not on a focused Cancel;
// never in the progress dialogs (Cancel only: an accidental Return must not
// stop an export); What's New (its own footer, no accept button) unchanged.
void SettingsChromeTest::returnPressesTheAcceptButton()
{
    setLookAndScheme(QStringLiteral("deepblue"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(m_window, k, m);
        settle();
    };
    const auto closed = [](QObject* d) {
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };

    // The message box: Return, then keypad Enter, each accepts once.
    {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog("InfoDialog", scene);
        QVERIFY(dialog);
        dialog->setProperty("title", QStringLiteral("Import Error"));
        dialog->setProperty("message", QStringLiteral("Unsupported file format: junk.ssrf"));
        QSignalSpy accepted(dialog, SIGNAL(accepted()));
        QVERIFY(openDialog(dialog));
        key(Qt::Key_Return);
        QVERIFY2(closed(dialog), "Return does not accept the message box");
        QCOMPARE(accepted.size(), 1);
        QVERIFY(openDialog(dialog));
        key(Qt::Key_Enter, Qt::KeypadModifier);
        QVERIFY2(closed(dialog), "keypad Enter does not accept the message box");
        QCOMPARE(accepted.size(), 2);
    }

    // Select Dive with a row chosen: Return loads that dive; on the focused
    // Cancel it does nothing.
    {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog("DiveSelectionDialog", scene);
        QVERIFY(dialog);
        m_dialogMainWindow->setProperty("calls", QVariantList());
        const QVariantList dives = { dive(441, QStringLiteral("Lobos"), 10), dive(442, QStringLiteral("Monastery"), 11) };
        const auto show = [&] {
            QMetaObject::invokeMethod(dialog, "show", Q_ARG(QVariant, QVariant(dives)));
            QTRY_VERIFY(dialog->property("opened").toBool());
            settle();
        };
        const auto row = [&](int i) -> QQuickItem* {
            QList<QQuickItem*> rows;
            for (QQuickItem* it : descendants(dialog->property("contentItem").value<QQuickItem*>()))
                if (it->inherits("QQuickItemDelegate") && it->isVisible())
                    rows << it;
            std::sort(rows.begin(), rows.end(), [](QQuickItem* a, QQuickItem* b) { return a->y() < b->y(); });
            return i < rows.size() ? rows.at(i) : nullptr;
        };
        show();
        clickAt(row(1));
        key(Qt::Key_Return);
        QVERIFY2(closed(dialog), "Return does not accept Select Dive with a row chosen");
        QCOMPARE(m_dialogMainWindow->property("calls").toStringList(), QStringList { QStringLiteral("selectDiveByIndex:11") });
        m_dialogMainWindow->setProperty("calls", QVariantList());
        show();
        clickAt(row(0));
        QQuickItem* cancel = dialogButton(dialog, QStringLiteral("Cancel"));
        QVERIFY(cancel);
        cancel->forceActiveFocus(Qt::TabFocusReason);
        settle();
        key(Qt::Key_Return);
        QVERIFY2(dialog->property("visible").toBool(), "Return on the focused Cancel closed Select Dive");
        QVERIFY(m_dialogMainWindow->property("calls").toStringList().isEmpty());
        QMetaObject::invokeMethod(dialog, "close");
        QVERIFY(closed(dialog));
    }

    // The two progress dialogs: Return and Enter neither cancel nor close
    // them, at the opening or on the focused Cancel.
    for (const QByteArray type : { QByteArray("ExportProgressDialog"), QByteArray("VideoExportProgressDialog") }) {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog(type, scene);
        QVERIFY(dialog);
        QSignalSpy rejected(dialog, SIGNAL(rejected()));
        QSignalSpy accepted(dialog, SIGNAL(accepted()));
        QVERIFY(openDialog(dialog));
        key(Qt::Key_Return);
        key(Qt::Key_Enter, Qt::KeypadModifier);
        QVERIFY2(dialog->property("visible").toBool(), qPrintable(type + " closed on Return"));
        QQuickItem* cancel = dialogButton(dialog, QStringLiteral("Cancel"));
        QVERIFY(cancel);
        cancel->forceActiveFocus(Qt::TabFocusReason);
        settle();
        key(Qt::Key_Return);
        QVERIFY2(dialog->property("visible").toBool(), qPrintable(type + " closed on Return on its focused Cancel"));
        QCOMPARE(rejected.size(), 0);
        QCOMPARE(accepted.size(), 0);
        QMetaObject::invokeMethod(dialog, "close");
        QVERIFY(closed(dialog));
    }

    // What's New: Return does nothing (no accept button), as before.
    {
        QScopedPointer<QQuickItem> scene(createScene(kWhatsNewScene, QStringLiteral("settings_chrome_test_whatsnew_scene.qml")));
        QVERIFY(scene);
        QObject* dialog = scene->property("dialog").value<QObject*>();
        QVERIFY(dialog);
        dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"), QVariantList(), 1) });
        QVERIFY(openDialog(dialog));
        key(Qt::Key_Return);
        QVERIFY2(dialog->property("visible").toBool(), "Return closed What's New");
        QMetaObject::invokeMethod(dialog, "close");
        QVERIFY(closed(dialog));
    }
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// B2: at every opening the keyboard focus is where the user can act on it,
// with the focus ring showing: the accept button (the message box),
// What's New's Close (its own footer) — also after the focus was
// elsewhere when it last closed. The progress dialogs: never on Cancel,
// and Space presses nothing.
void SettingsChromeTest::dialogsOpenWithAVisibleFocus()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("light"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const auto focusName = [&] {
        QQuickItem* f = m_window->activeFocusItem();
        return f ? QStringLiteral("%1 \"%2\"").arg(QLatin1String(f->metaObject()->className()), f->property("text").toString())
                 : QStringLiteral("nothing");
    };
    const auto hasRing = [&](QQuickItem* b, const QString& what) {
        return m_window->activeFocusItem() == b && b->property("visualFocus").toBool()
                   ? QString()
                   : QStringLiteral("%1: the focus at the opening is on %2 (want %3 with a ring)")
                         .arg(what, focusName(), b ? b->property("text").toString() : QStringLiteral("?"));
    };
    const auto closed = [](QObject* d) {
        return QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
    };

    // The message box: OK, twice (the second time after the focus was moved).
    {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog("InfoDialog", scene);
        QVERIFY(dialog);
        dialog->setProperty("title", QStringLiteral("Template Error"));
        dialog->setProperty("message", QStringLiteral("Could not load the template."));
        for (int round = 0; round < 3; ++round) {
            QVERIFY(openDialog(dialog));
            const QString problem = hasRing(dialogButton(dialog, QStringLiteral("OK")), QStringLiteral("message box, round %1").arg(round));
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
            if (round == 0) {        // the focus moved elsewhere before it closed
                dialog->property("contentItem").value<QQuickItem*>()->forceActiveFocus();
                QMetaObject::invokeMethod(dialog, "close");
            } else {                 // OK clicked with the mouse (it keeps a mouse-reason focus)
                clickAt(dialogButton(dialog, QStringLiteral("OK")));
            }
            QVERIFY(closed(dialog));
        }
    }

    // What's New: Close, at every opening (it used to come back on the last
    // focused "Show me").
    {
        QScopedPointer<QQuickItem> scene(createScene(kWhatsNewScene, QStringLiteral("settings_chrome_test_whatsnew_scene.qml")));
        QVERIFY(scene);
        QObject* dialog = scene->property("dialog").value<QObject*>();
        QVERIFY(dialog);
        dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"),
                                                               QVariantList { highlight(QStringLiteral("Videos"), QStringLiteral("video")) }, 1) });
        for (int round = 0; round < 2; ++round) {
            QVERIFY(openDialog(dialog));
            QQuickItem* close = withText(dialog->property("footer").value<QQuickItem*>(), "QQuickButton", QStringLiteral("Close"));
            const QString problem = hasRing(close, QStringLiteral("What's New"));
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
            QQuickItem* showMe = withText(dialog->property("contentItem").value<QQuickItem*>(), "QQuickButton", QStringLiteral("Show me"));
            QVERIFY(showMe);
            showMe->forceActiveFocus(Qt::TabFocusReason);
            settle();
            QMetaObject::invokeMethod(dialog, "close");
            QVERIFY(closed(dialog));
        }
    }

    // The progress dialogs: the focus never on Cancel at the opening (also
    // after the user gave it the focus last time); Space presses nothing.
    for (const QByteArray type : { QByteArray("ExportProgressDialog"), QByteArray("VideoExportProgressDialog") }) {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog(type, scene);
        QVERIFY(dialog);
        QSignalSpy rejected(dialog, SIGNAL(rejected()));
        for (int round = 0; round < 2; ++round) {
            QVERIFY(openDialog(dialog));
            QQuickItem* cancel = dialogButton(dialog, QStringLiteral("Cancel"));
            QVERIFY(cancel);
            QVERIFY2(m_window->activeFocusItem() != cancel, qPrintable(type + ": Cancel has the focus at the opening"));
            QTest::keyClick(m_window, Qt::Key_Space);
            settle();
            QVERIFY2(dialog->property("visible").toBool(), qPrintable(type + ": Space at the opening closed it"));
            QCOMPARE(rejected.size(), 0);
            cancel->forceActiveFocus(Qt::TabFocusReason);
            settle();
            QMetaObject::invokeMethod(dialog, "close");
            QVERIFY(closed(dialog));
        }
    }
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// B3: Select Dive's OK is disabled until a row is chosen — a click, or the
// list's own arrow keys (the highlighted row is the chosen one) — so
// neither OK nor Return can close it with nothing chosen; with OK disabled
// the keyboard is on the list. Every show() starts at the top of the list.
void SettingsChromeTest::selectDiveNeedsAChosenRowAndStartsAtTheTop()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("DiveSelectionDialog", scene);
    QVERIFY(dialog);
    const auto calls = [&] {
        const QStringList c = m_dialogMainWindow->property("calls").toStringList();
        m_dialogMainWindow->setProperty("calls", QVariantList());
        return c;
    };
    calls();
    QVariantList dives;
    for (int i = 0; i < 14; ++i)
        dives << dive(500 + i, QStringLiteral("Site %1").arg(i), 100 + i);
    const auto show = [&] {
        QMetaObject::invokeMethod(dialog, "show", Q_ARG(QVariant, QVariant(dives)));
        QTRY_VERIFY(dialog->property("opened").toBool());
        settle();
    };
    const auto key = [&](Qt::Key k) {
        QTest::keyClick(m_window, k);
        settle();
    };
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QQuickItem* list = firstOfClass(content, "QQuickListView");
    QVERIFY(list);

    show();
    QQuickItem* ok = dialogButton(dialog, QStringLiteral("OK"));
    QVERIFY(ok);
    QVERIFY2(!ok->isEnabled(), "OK is enabled with no row chosen");
    const auto focusName = [&] {
        QQuickItem* f = m_window->activeFocusItem();
        return f ? QStringLiteral("%1 \"%2\"").arg(QLatin1String(f->metaObject()->className()), f->property("text").toString())
                 : QStringLiteral("nothing");
    };
    QVERIFY2(list->hasActiveFocus(), qPrintable(QStringLiteral("the keyboard is not on the list while OK is disabled, but on ") + focusName()));
    // (The list hands the keyboard to its first row, with the row's focus
    // ring: what the user sees at the opening.)
    QVERIFY2(m_window->activeFocusItem()->inherits("QQuickItemDelegate") && m_window->activeFocusItem()->property("visualFocus").toBool(),
             qPrintable(QStringLiteral("the list's focus is not on a row: ") + focusName()));
    // Neither Return nor a click on the disabled OK closes it.
    key(Qt::Key_Return);
    clickAt(ok);
    QVERIFY2(dialog->property("visible").toBool(), "Select Dive closed with no row chosen");
    QVERIFY(calls().isEmpty());
    // The list's arrow keys choose a row: OK enables, Return loads it.
    QVERIFY(list->hasActiveFocus());
    key(Qt::Key_Down);
    QCOMPARE(list->property("currentIndex").toInt(), 0);
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 0);
    QVERIFY2(ok->isEnabled(), "OK stays disabled after the arrow keys chose a row");
    key(Qt::Key_Down);
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 1);
    key(Qt::Key_Return);
    QTRY_VERIFY2(!dialog->property("visible").toBool(), "Return does not load the row chosen by the arrow keys");
    QCOMPARE(calls(), QStringList { QStringLiteral("selectDiveByIndex:101") });

    // show() again: no row, OK disabled again; a click enables it.
    show();
    QVERIFY(!ok->isEnabled());
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), -1);
    QVERIFY2(list->hasActiveFocus(), qPrintable(QStringLiteral("show() again: the keyboard is on ") + focusName()));
    // Space presses the focused row: it is chosen (OK enables), the dialog stays.
    key(Qt::Key_Space);
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 0);
    QVERIFY(ok->isEnabled());
    QVERIFY2(dialog->property("visible").toBool(), "Space on the focused row closed Select Dive");
    clickAt(dialogButton(dialog, QStringLiteral("Cancel")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    show();
    QVERIFY(!ok->isEnabled());

    // Scrolled to the end, then cancelled: the next show() starts at the top.
    const qreal top = list->property("originY").toReal();
    QCOMPARE(list->property("contentY").toReal(), top);
    QMetaObject::invokeMethod(list, "positionViewAtEnd");
    settle();
    QVERIFY2(list->property("contentY").toReal() > top + 100, "the list did not scroll (too few dives to test the reset)");
    QQuickItem* cancel = dialogButton(dialog, QStringLiteral("Cancel"));
    QVERIFY(cancel);
    clickAt(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    show();
    QCOMPARE(list->property("contentY").toReal(), list->property("originY").toReal());
    // ...and the keyboard is on the first row again, although that row was
    // scrolled out (and released by the list) when the dialog closed.
    QVERIFY2(m_window->activeFocusItem() && m_window->activeFocusItem()->inherits("QQuickItemDelegate")
                 && m_window->activeFocusItem()->property("visualFocus").toBool(),
             qPrintable(QStringLiteral("after a scrolled visit the list's focus is not on a row: ") + focusName()));
    key(Qt::Key_Down);
    QCOMPARE(dialog->property("selectedDiveIndex").toInt(), 0);
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(calls().isEmpty());
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// B4 (source pins: the export dialog cannot be loaded outside the app). The
// five range radios are ONE exclusive group; the composite modes hide the
// three overlay ones and check "whole clip". Switching back to "Dive
// computer / profile only" must leave one overlay range checked — the
// default the Export button gives a Video-tab open without a composite
// clip (the active clip's range when there is one, else the full dive),
// through ONE function both use — and must keep a range the user picked
// while staying within overlay content.
void SettingsChromeTest::exportOverlayContentKeepsARangeChecked()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    const QString dialog = objectBlock(main, QStringLiteral("exportImagesDialog"));
    QVERIFY(!dialog.isEmpty());
    static const QRegularExpression rule(QStringLiteral(
        "function checkDefaultOverlayRange\\(\\) \\{\\s*if \\(exportVideoRangeOnly\\.enabled\\)\\s*exportVideoRangeOnly\\.checked = true\\s*"
        "else\\s*exportFullDive\\.checked = true\\s*\\}"));
    static const QRegularExpression keep(QStringLiteral(
        "function keepAnOverlayRange\\(\\) \\{\\s*if \\(!exportFullDive\\.checked && !exportRangeOnly\\.checked && !exportVideoRangeOnly\\.checked\\)\\s*"
        "checkDefaultOverlayRange\\(\\)\\s*\\}"));
    QVERIFY2(dialog.count(rule) == 1, "the export dialog lost its one default-overlay-range rule");
    QVERIFY2(dialog.count(keep) == 1, "the export dialog lost keepAnOverlayRange()");
    // Both overlay-content radios keep a range checked, inside their
    // chooseContent gate (a tab-0/1 open never runs it).
    for (const char* id : { "exportContentComputer", "exportContentProfile" }) {
        static const QRegularExpression gated(QStringLiteral(
            "onCheckedChanged: \\{\\s*if \\(checked && exportImagesDialog\\.chooseContent\\) \\{[^}]*exportImagesDialog\\.keepAnOverlayRange\\(\\)\\s*\\}\\s*\\}"));
        QVERIFY2(objectBlock(main, QLatin1String(id)).contains(gated),
                 qPrintable(QLatin1String(id) + QStringLiteral(": does not keep an overlay range checked when it is chosen")));
    }
    // The rule is written once: no other site checks the video range or
    // the full dive on its own for a Video-tab open.
    QCOMPARE(main.count(QLatin1String("exportVideoRangeOnly.checked = true")), 1);
    // The five range radios still share one ColumnLayout (one exclusive
    // group: the premise of the fix).
    const QString range = dialog.mid(dialog.indexOf(QLatin1String("title: qsTr(\"Export Range\")")));
    QVERIFY(!range.isEmpty());
    for (const char* id : { "compositeRangeWhole", "compositeRangeVisible", "exportFullDive", "exportRangeOnly", "exportVideoRangeOnly" })
        QVERIFY2(range.contains(QRegularExpression(QStringLiteral("RadioButton \\{[^{}]*\\bid: %1\\b").arg(QLatin1String(id)))), id);
}

// B6a (source pins). The export dialog's two frame-rate boxes take typing
// like the Settings ones: editable, typed text committed on Return / focus
// loss by the style's SpinBox (clamped to 1-60), and a click on OK commits a
// half-typed rate before handleExport() reads the box — the footer is the
// style's DialogButtonBox (its buttons take the focus on click; proven on
// the gallery by ui_style_test dialogsCentreAndCommit) and no footer button
// overrides its focusPolicy. Their resync Connections stay (pinned by
// exportDialogKeepsItsResyncChannels). And the image export reads the
// rate from the box: the box's onValueChanged feeds the exporter only
// while the Images radio is checked, so a rate changed in the Settings tab
// while the radio stood on Video was never passed on.
void SettingsChromeTest::exportFrameRatesTakeTypingAndReachTheExporter()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    for (const char* id : { "frameRateSpinBox", "videoFrameRateSpinBox" }) {
        const QString block = objectBlock(main, QLatin1String(id));
        QVERIFY2(!block.isEmpty(), id);
        QVERIFY2(block.contains(QRegularExpression(QStringLiteral("^\\s*editable: true\\b"), QRegularExpression::MultilineOption)),
                 qPrintable(QLatin1String(id) + QStringLiteral(" is not editable")));
        QVERIFY2(block.contains(QRegularExpression(QStringLiteral("^\\s*from: 1\\s*to: 60\\s"), QRegularExpression::MultilineOption)),
                 qPrintable(QLatin1String(id) + QStringLiteral(" lost its 1-60 range")));
    }
    const QString dialog = objectBlock(main, QStringLiteral("exportImagesDialog"));
    const qsizetype footerAt = dialog.indexOf(QLatin1String("footer: DialogButtonBox {"));
    QVERIFY2(footerAt > 0, "the export dialog's footer is no longer the style's DialogButtonBox");
    QVERIFY2(!dialog.contains(QLatin1String("focusPolicy")), "a control of the export dialog overrides its focus policy");
    // The image path: the box's rate reaches the exporter before the export.
    const QString body = functionBody(main, QStringLiteral("handleExport"));
    const qsizetype imagesAt = body.indexOf(QLatin1String("else if (exportTypeImages.checked)"));
    QVERIFY(imagesAt > 0);
    const QString images = body.mid(imagesAt);
    const qsizetype rate = images.indexOf(QLatin1String("imageExporter.frameRate = frameRateSpinBox.value"));
    const qsizetype first = images.indexOf(QLatin1String("imageExporter.exportImageRange("));
    const qsizetype full = images.indexOf(QLatin1String("imageExporter.exportImages("));
    QVERIFY2(rate > 0, "the image export does not take its frame rate from the box");
    QVERIFY2(first > rate && full > rate, "the image export starts before it takes the box's frame rate");
}

// B6b (source pins: the FileDialog accept path cannot be driven offscreen).
// "Load Template..." on a file that fails to load reports it through the
// editor's templateLoadFailed signal — the one the template list already
// uses — which main.qml turns into the message box: one report, one text.
void SettingsChromeTest::loadTemplateReportsAFileThatFailsToLoad()
{
    const QString editor = qmlCode(QStringLiteral("OverlayEditor.qml"));
    const QString dialog = objectBlock(editor, QStringLiteral("loadTemplateDialog"));
    QVERIFY2(!dialog.isEmpty(), "no loadTemplateDialog in OverlayEditor.qml");
    static const QRegularExpression failed(QStringLiteral(
        "var success = generator\\.loadTemplateFromFile\\(localPath\\)\\s*if \\(success\\) \\{.*\\} else \\{\\s*root\\.templateLoadFailed\\(localPath\\)\\s*\\}"),
        QRegularExpression::DotMatchesEverythingOption);
    QVERIFY2(dialog.contains(failed), "\"Load Template...\" no longer reports a file that fails to load");
    QCOMPARE(editor.count(QRegularExpression(QStringLiteral("\\btemplateLoadFailed\\("))), 3);   // the signal + its two emitters
    const QString main = qmlCode(QStringLiteral("main.qml"));
    QCOMPARE(main.count(QLatin1String("onTemplateLoadFailed:")), 1);
    QCOMPARE(main.count(QLatin1String("The file may be corrupt or unreadable.")), 1);
}

// ── chunk 7, pass L: the look ───────────────────────────────────────────

// L1. The Settings tab in the tabs' vocabulary, in all six looks x schemes:
// the gridded rows (Appearance, Templates, Export Defaults — the three other
// groups have no labelled rows) share ONE label column: RowLabel (dim, no
// colon), 200 px, at one x, so every control of those rows starts at one x;
// "Image sequence frame rate" holds on one line, "When a template carries
// profile colors" wraps on two. Hints 12 px dim in the UI face; the camera
// offset and the FFmpeg encoder line in the number role; the rules on
// Theme.border; "Units" a bold caption in the UI face. The six groups stay
// one centred 640 px column.
void SettingsChromeTest::settingsLookFollowsTheTheme()
{
    QScopedPointer<QQuickItem> scene(createSettingsScene());
    QVERIFY(scene);
    auto* panel = scene->property("panel").value<QQuickItem*>();
    QVERIFY(panel);
    const auto sceneX = [](QQuickItem* it) { return it->mapToScene(QPointF(0, 0)).x(); };
    const auto fontOf = [](QQuickItem* it) { return it->property("font").value<QFont>(); };
    const QStringList wantLabels = { QStringLiteral("Theme"), QStringLiteral("Style"), QStringLiteral("Template directory"),
                                     QStringLiteral("When a template carries profile colors"), QStringLiteral("Export directory"),
                                     QStringLiteral("Image sequence frame rate"), QStringLiteral("Video codec"),
                                     QStringLiteral("Video quality"), QStringLiteral("Video frame rate") };
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        settle();
        const QString combo = c.look + QLatin1Char('-') + c.scheme;
        const QColor dim = m_theme->property("dim").value<QColor>();
        const QString ui = m_theme->property("uiFamily").toString();

        // The six groups: one centred column, 640 px.
        QList<QQuickItem*> groups;
        for (QQuickItem* it : descendants(panel))
            if (it->inherits("QQuickGroupBox"))
                groups << it;
        QCOMPARE(groups.size(), 6);
        for (QQuickItem* g : groups) {
            QCOMPARE(g->width(), 640.0);
            QCOMPARE(sceneX(g), sceneX(groups.first()));
        }

        // The label column and the controls after it.
        const QList<QQuickItem*> labels = namedItems(panel, QStringLiteral("rowLabel"));
        QStringList texts;
        for (QQuickItem* l : labels)
            texts << l->property("text").toString();
        QVERIFY2(texts == wantLabels, qPrintable(combo + QStringLiteral(": row labels [") + texts.join(QStringLiteral(", ")) + QLatin1Char(']')));
        for (QQuickItem* l : labels) {
            const QString tag = combo + QStringLiteral(" \"") + l->property("text").toString() + QLatin1Char('"');
            QVERIFY2(l->property("color").value<QColor>() == dim, qPrintable(tag + QStringLiteral(": not Theme.dim")));
            QVERIFY2(fontOf(l).family() == ui && !fontOf(l).bold(), qPrintable(tag + QStringLiteral(": not the UI face, regular")));
            QVERIFY2(qFuzzyCompare(l->width(), 200.0), qPrintable(tag + QStringLiteral(": %1 px wide").arg(l->width())));
            QVERIFY2(qFuzzyCompare(sceneX(l), sceneX(labels.first())), qPrintable(tag + QStringLiteral(": not in the one column")));
            QQuickItem* control = afterLabel(panel, l->property("text").toString());
            QVERIFY2(control, qPrintable(tag));
            QVERIFY2(qFuzzyCompare(sceneX(control), sceneX(labels.first()) + 210),
                     qPrintable(tag + QStringLiteral(": its control starts at %1, not %2").arg(sceneX(control)).arg(sceneX(labels.first()) + 210)));
        }
        QVERIFY2(withText(panel, "QQuickLabel", QStringLiteral("Image sequence frame rate"))->property("lineCount").toInt() == 1,
                 qPrintable(combo + QStringLiteral(": \"Image sequence frame rate\" does not hold on one line")));
        QVERIFY2(withText(panel, "QQuickLabel", QStringLiteral("When a template carries profile colors"))->property("lineCount").toInt() == 2,
                 qPrintable(combo + QStringLiteral(": \"When a template carries profile colors\" is not on two lines")));

        // Hints, readouts, rules, the Units caption.
        const QList<QQuickItem*> hints = namedItems(panel, QStringLiteral("settingsHint"));
        QCOMPARE(hints.size(), 5);
        for (QQuickItem* h : hints) {
            QVERIFY2(fontOf(h).pixelSize() == 12 && fontOf(h).family() == ui && h->property("color").value<QColor>() == dim,
                     qPrintable(combo + QStringLiteral(": hint \"%1\": %2 px %3, %4")
                                    .arg(h->property("text").toString().left(30)).arg(fontOf(h).pixelSize())
                                    .arg(fontOf(h).family(), h->property("color").value<QColor>().name())));
        }
        const QList<QQuickItem*> readouts = namedItems(panel, QStringLiteral("settingsReadout"));
        QCOMPARE(readouts.size(), 6);   // two camera offsets, the four FFmpeg encoder names
        for (QQuickItem* r : readouts) {
            QVERIFY2(fontOf(r).family() == m_theme->property("numFamily").toString()
                         && fontOf(r).pixelSize() == m_theme->property("numPx").toInt()
                         && r->property("color").value<QColor>() == dim,
                     qPrintable(combo + QStringLiteral(": readout \"%1\": %2 %3 px").arg(r->property("text").toString(), fontOf(r).family())
                                    .arg(fontOf(r).pixelSize())));
        }
        // The FFmpeg encoders: each name (a dim readout) is followed by its
        // mark — a tick in the "ok" colour for an encoder this FFmpeg has,
        // a cross in the "bad" colour for one it lacks. The mark is an icon
        // (3:1 on the Settings ground; the red is under 4.5:1 in the dark
        // palettes) and its drawing says it without the colour.
        {
            QQuickItem* row = namedItem(panel, QStringLiteral("ffmpegCapabilities"));
            QVERIFY2(row && row->isVisible(), "no encoder row in the FFmpeg group");
            const QList<QQuickItem*> marks = namedItems(row, QStringLiteral("codecMark"));
            const QList<QQuickItem*> names = namedItems(row, QStringLiteral("settingsReadout"));
            QCOMPARE(marks.size(), 4);
            QCOMPARE(names.size(), 4);
            const QColor ground = m_theme->property("bg").value<QColor>();
            const char* const expected[] = { "h264", "hevc", "prores", "vp9" };
            for (int i = 0; i < 4; ++i) {
                const bool present = i != 1;   // the stub's FFmpeg lacks hevc
                QCOMPARE(names.at(i)->property("text").toString(), QStringLiteral("Name of ") + QLatin1String(expected[i]));
                QQuickItem* mark = marks.at(i);
                QCOMPARE(mark->parentItem(), names.at(i)->parentItem());
                QVERIFY2(mark->x() > names.at(i)->x(), "a mark is not after its encoder's name");
                QCOMPARE(mark->property("name").toString(), present ? QStringLiteral("check") : QStringLiteral("close"));
                const QColor ink = mark->property("color").value<QColor>();
                QVERIFY2(ink == m_theme->property(present ? "okText" : "badText").value<QColor>(),
                         qPrintable(combo + QStringLiteral(": the %1 mark is %2").arg(QLatin1String(expected[i]), ink.name())));
                QVERIFY2(contrastRatio(ink, ground) >= 3.0,
                         qPrintable(combo + QStringLiteral(": the %1 mark is %2:1 on the Settings ground")
                                        .arg(QLatin1String(expected[i])).arg(contrastRatio(ink, ground))));
                // The mark sits on the name's line.
                const qreal nameMid = names.at(i)->y() + names.at(i)->height() / 2;
                const qreal markMid = mark->y() + mark->height() / 2;
                QVERIFY2(qAbs(nameMid - markMid) <= 1.5,
                         qPrintable(combo + QStringLiteral(": the %1 mark is %2 px off its name's middle")
                                        .arg(QLatin1String(expected[i])).arg(markMid - nameMid)));
            }
        }
        const QList<QQuickItem*> rules = namedItems(panel, QStringLiteral("settingsRule"));
        QCOMPARE(rules.size(), 2);
        for (QQuickItem* r : rules)
            QCOMPARE(r->property("color").value<QColor>(), m_theme->property("border").value<QColor>());
        QQuickItem* units = withText(panel, "QQuickLabel", QStringLiteral("Units"));
        QVERIFY(units && fontOf(units).bold() && fontOf(units).family() == ui);
        if (c.look == QLatin1String("unabara") && c.scheme == QLatin1String("dark")) {
            QStringList heights;
            for (QQuickItem* g : groups)
                heights << QString::number(g->height());
            qInfo("group heights: %s; \"Image sequence frame rate\" needs %.1f px", qPrintable(heights.join(QStringLiteral(" / "))),
                  withText(panel, "QQuickLabel", QStringLiteral("Image sequence frame rate"))->property("implicitWidth").toReal());
        }
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
}

// L2 (source pins: the export dialog cannot be loaded outside the app). Its
// rows in the side panels' vocabulary: RowLabel (dim, no colon, the 112 px
// column) for "Frame rate" (both), "Codec" and "Quality", their controls 10 px
// after it (the panels' column spacing); the image and the video frame-rate
// boxes laid out alike — the Settings tab's number rows: the label, then the
// box at its own width (neither fills the row). Hints and the detail lines
// under the radios 12 px Theme.dim; the three italic warnings in
// Theme.warnText (no "#FF8800"); the footer at the style's padding.
void SettingsChromeTest::exportDialogSpeaksTheTabsVocabulary()
{
    const QString main = qmlCode(QStringLiteral("main.qml"));
    const QString dialog = objectBlock(main, QStringLiteral("exportImagesDialog"));
    QVERIFY(!dialog.isEmpty());
    // Row labels.
    QVERIFY2(!dialog.contains(QRegularExpression(QStringLiteral("qsTr\\(\"(Frame rate|Codec|Quality):\"\\)"))), "a row label still ends with a colon");
    const auto rowLabels = [&](const QString& text) {
        return dialog.count(QRegularExpression(QStringLiteral("RowLabel \\{\\s*text: qsTr\\(\"%1\"\\)\\s*\\}").arg(text)));
    };
    QCOMPARE(rowLabels(QStringLiteral("Frame rate")), 2);
    QCOMPARE(rowLabels(QStringLiteral("Codec")), 1);
    QCOMPARE(rowLabels(QStringLiteral("Quality")), 1);
    QVERIFY2(!dialog.contains(QLatin1String("Layout.preferredWidth: 100")), "the old 100 px label column is still there");
    // Each labelled row: a RowLayout with the panels' 10 px spacing, the
    // RowLabel first; the frame-rate boxes at their own width.
    static const QRegularExpression row(QStringLiteral("RowLayout \\{[^{}]*?spacing: 10\\s*RowLabel \\{\\s*text: qsTr\\(\"(Frame rate|Codec|Quality)\"\\)"));
    QCOMPARE(dialog.count(row), 4);
    for (const char* id : { "frameRateSpinBox", "videoFrameRateSpinBox" }) {
        const QString box = objectBlock(main, QLatin1String(id));
        QVERIFY2(!box.isEmpty(), id);
        QVERIFY2(!box.contains(QLatin1String("Layout.fillWidth")), qPrintable(QLatin1String(id) + QStringLiteral(" fills its row")));
    }
    // Hints and detail lines: 12 px, dim.
    QVERIFY2(!dialog.contains(QLatin1String("font.pixelSize: 11")), "an 11 px hint is left in the export dialog");
    QCOMPARE(dialog.count(QRegularExpression(QStringLiteral("font\\.pixelSize: 12\\s*color: Theme\\.dim"))), 9);
    // Warnings: warnText, italic.
    QVERIFY2(!dialog.contains(QLatin1String("#FF8800"), Qt::CaseInsensitive), "an #FF8800 warning is left");
    QCOMPARE(dialog.count(QRegularExpression(QStringLiteral("color: Theme\\.warnText\\s*font\\.italic: true"))), 3);
    // The footer: the style's padding (12), not its own 10.
    const QString footer = dialog.mid(dialog.indexOf(QLatin1String("footer: DialogButtonBox {")));
    QVERIFY(!footer.isEmpty());
    QVERIFY(footer.indexOf(QLatin1String("\n        }\n")) > 0);
    QVERIFY2(!footer.left(footer.indexOf(QLatin1String("\n        }\n"))).contains(QRegularExpression(QStringLiteral("^\\s*padding:"), QRegularExpression::MultilineOption)),
             "the export dialog's footer keeps its own padding");
}

// L3. The message box grows with its message: the Template Error text
// (four source lines, more once wrapped at 400 px) ends above the footer
// instead of running under OK; a one-line message does not float in a
// 200 px box (its text starts at the top of the content).
void SettingsChromeTest::messageBoxGrowsWithItsMessage()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("InfoDialog", scene);
    QVERIFY(dialog);
    dialog->setProperty("title", QStringLiteral("Template Error"));
    const QString shortText = QStringLiteral("Unsupported file format: junk.ssrf");
    const QString longText = QStringLiteral("Could not load the template:\n%1\n\nThe file may be corrupt or unreadable.")
                                 .arg(QStringLiteral("/home/diver/.config/UnabaraProject/Unabara/templates/Club shared template (broken export).utp"));
    // How MUCH the box grows is the platform's text metrics (line height,
    // where the path wraps): the check is that it grows by exactly what its
    // text needs — the long message's extra lines — not by a pixel count.
    qreal shortHeight = 0;
    qreal shortTextHeight = 0;
    for (const QString& message : { shortText, longText }) {
        dialog->setProperty("message", message);
        QVERIFY(openDialog(dialog));
        QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
        QQuickItem* footer = dialog->property("footer").value<QQuickItem*>();
        QQuickItem* text = withText(content, "QQuickLabel", message);
        QVERIFY(text && footer);
        const qreal textTop = text->mapToScene(QPointF(0, 0)).y();
        const qreal textBottom = text->mapToScene(QPointF(0, text->height())).y();
        const qreal contentTop = content->mapToScene(QPointF(0, 0)).y();
        const qreal footerTop = footer->mapToScene(QPointF(0, 0)).y();
        QVERIFY2(textBottom <= footerTop, qPrintable(QStringLiteral("the message ends at %1, the footer starts at %2").arg(textBottom).arg(footerTop)));
        QVERIFY2(qAbs(textTop - contentTop) < 1, qPrintable(QStringLiteral("the message starts %1 px below the content's top").arg(textTop - contentTop)));
        QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
        if (message == shortText) {
            shortHeight = dialog->property("height").toReal();
            shortTextHeight = text->height();
            QCOMPARE(text->property("lineCount").toInt(), 1);
        } else {
            const qreal grown = dialog->property("height").toReal() - shortHeight;
            const qreal textGrown = text->height() - shortTextHeight;
            QVERIFY2(text->property("lineCount").toInt() >= 4,
                     qPrintable(QStringLiteral("the long message is laid out on %1 lines").arg(text->property("lineCount").toInt())));
            QVERIFY2(textGrown > 0 && qAbs(grown - textGrown) <= 1,
                     qPrintable(QStringLiteral("the box grew by %1 px for a message %2 px taller").arg(grown).arg(textGrown)));
        }
        qInfo("message box: %d lines -> %.0f px high", text->property("lineCount").toInt(), dialog->property("height").toReal());
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
}

// The message box is as tall as its message only as far as the window
// goes: a message too long for it (no call site has one today — the
// longest, an FFmpeg failure, needs about 490 px) leaves the box inside the
// window, 20 px clear above and below, OK on screen with the keyboard
// focus, and the text scrolls between the title and the footer. A message
// that fits is laid out as before (messageBoxGrowsWithItsMessage) and has
// nothing to scroll.
void SettingsChromeTest::messageBoxNeverOutgrowsTheWindow()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const qsizetype warningsBefore = g_warnings.size();
    const QSize was = m_window->size();
    // (Also when a check fails: the slots after this one need their window.)
    const auto restoreWindow = qScopeGuard([&] { m_window->resize(was); });
    m_window->resize(960, 600);
    QTRY_COMPARE(m_window->height(), 600);
    settle();
    QScopedPointer<QQuickItem> scene;
    QObject* dialog = createDialog("InfoDialog", scene);
    QVERIFY(dialog);
    dialog->setProperty("title", QStringLiteral("Export Error"));
    QStringList lines;
    for (int i = 1; i <= 60; ++i)
        lines << QStringLiteral("line %1 of an error text far longer than any the app has").arg(i);
    const QString longText = lines.join(QLatin1Char('\n'));
    const auto flickableOf = [&](QQuickItem* content) -> QQuickItem* {
        for (QQuickItem* d : descendants(content))
            if (d->inherits("QQuickFlickable"))
                return d;
        return nullptr;
    };
    const auto sceneRect = [](QQuickItem* it) { return it->mapRectToScene(QRectF(0, 0, it->width(), it->height())); };

    dialog->setProperty("message", longText);
    QVERIFY(openDialog(dialog));
    QQuickItem* content = dialog->property("contentItem").value<QQuickItem*>();
    QQuickItem* footer = dialog->property("footer").value<QQuickItem*>();
    QVERIFY(content && footer && content->parentItem());
    const QRectF box = sceneRect(content->parentItem());
    qInfo("message box, 60 lines in 960 x 600: %.0f,%.0f %.0f x %.0f", box.x(), box.y(), box.width(), box.height());
    QVERIFY2(box.top() >= 20 && box.bottom() <= 600 - 20,
             qPrintable(QStringLiteral("the message box spans y %1 .. %2 in a 600 px window").arg(box.top()).arg(box.bottom())));
    QCOMPARE(box.width(), 400.0);
    QQuickItem* ok = dialogButton(dialog, QStringLiteral("OK"));
    QVERIFY(ok);
    QVERIFY2(sceneRect(ok).bottom() <= box.bottom() && sceneRect(ok).top() >= box.top(), "OK is not inside the box");
    QVERIFY2(m_window->activeFocusItem() == ok && ok->property("visualFocus").toBool(), "OK does not have the focus at the opening");
    // The text: starts at the top, scrolls between title and footer.
    QQuickItem* text = withText(content, "QQuickLabel", longText);
    QQuickItem* flick = flickableOf(content);
    QVERIFY2(text && flick, "the message is not in a scrolling view");
    QVERIFY(flick->clip());
    const QRectF view = sceneRect(flick);
    QVERIFY2(view.top() >= sceneRect(content).top() - 0.5 && view.bottom() <= sceneRect(footer).top() + 0.5,
             qPrintable(QStringLiteral("the text's view spans y %1 .. %2, the footer starts at %3").arg(view.top()).arg(view.bottom()).arg(sceneRect(footer).top())));
    QVERIFY2(qAbs(sceneRect(text).top() - view.top()) < 1, "the long message does not start at its first line");
    QVERIFY2(sceneRect(text).bottom() > view.bottom(), "the long message fits its view: the check proves nothing");
    // The wheel reaches the end, and no further.
    for (int i = 0; i < 300 && !flick->property("atYEnd").toBool(); ++i) {
        sendWheelAt(view.center(), QPoint(0, -120));
        QTest::qWait(10);
    }
    QTRY_VERIFY(!flick->property("moving").toBool());
    settle();
    QVERIFY2(flick->property("contentY").toReal() > 0, "the wheel does not scroll the message");
    QVERIFY2(qAbs(sceneRect(text).bottom() - view.bottom()) < 1,
             qPrintable(QStringLiteral("scrolled to the end, the text ends at %1, its view at %2").arg(sceneRect(text).bottom()).arg(view.bottom())));
    // A scroll bar says there is more (the style's, in the box).
    QQuickItem* bar = nullptr;
    for (QQuickItem* d : descendants(content->parentItem()))
        if (d->inherits("QQuickScrollBar") && d->isVisible())
            bar = d;
    QVERIFY2(bar, "no scroll bar on a message that scrolls");
    QVERIFY2(sceneRect(bar).left() >= view.right() - 0.5 && sceneRect(bar).right() <= box.right(),
             qPrintable(QStringLiteral("the scroll bar spans x %1 .. %2 (text view ends at %3, box at %4)")
                            .arg(sceneRect(bar).left()).arg(sceneRect(bar).right()).arg(view.right()).arg(box.right())));
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());

    // The next message starts at its first line again, and one that fits
    // has nothing to scroll and no bar.
    dialog->setProperty("message", longText + QStringLiteral("\nand one more"));
    QVERIFY(openDialog(dialog));
    flick = flickableOf(dialog->property("contentItem").value<QQuickItem*>());
    QVERIFY(flick);
    QCOMPARE(flick->property("contentY").toReal(), 0.0);
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    const QString shortText = QStringLiteral("Unsupported file format: junk.ssrf");
    dialog->setProperty("message", shortText);
    QVERIFY(openDialog(dialog));
    content = dialog->property("contentItem").value<QQuickItem*>();
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    flick = flickableOf(content);
    text = withText(content, "QQuickLabel", shortText);
    QVERIFY(flick && text);
    QVERIFY2(text->height() <= flick->height() + 0.5, "a one-line message has something to scroll");
    for (QQuickItem* d : descendants(content->parentItem()))
        QVERIFY2(!(d->inherits("QQuickScrollBar") && d->isVisible()), "a scroll bar on a message that fits");
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());

    m_window->resize(was);
    QTRY_COMPARE(m_window->size(), was);
    settle();
    m_window->contentItem()->forceActiveFocus();
    QCOMPARE(g_warnings.size(), warningsBefore);
}

// The toast sits at the bottom of the window, above everything: over a
// modal dialog tall enough to reach it (the export dialog on the Video tab,
// What's New in a small window) it covered the dialog's footer — OK and
// Cancel — for its 5 to 10 seconds. It now WAITS while it would cover an
// open modal dialog: hidden, its time not running (it must never expire
// unseen), shown for its full time once the dialog has closed. A dialog
// it does not reach, a dialog that is not modal and any other popup leave
// it where it is, as before; queued toasts keep their order.
// (In this suite, with the dialogs: the toast's other slots are in
// app_chrome_test, which has no time to spare on the Windows job, and this
// one waits for real seconds: every "still there" check leaves at least a
// second and a half between the answer it wants and the wrong one, so a
// machine has to stall that long to fail it.)
void SettingsChromeTest::toastNeverCoversAModalDialog()
{
    QQmlComponent component(m_engine);
    component.setData(R"(import QtQuick
import QtQuick.Controls
Item {
    id: scene
    anchors.fill: parent
    z: 1000
    property alias tall: tall
    property alias small: small
    property alias modeless: modeless
    property alias toast: toast
    property int accepted: 0
    // Reaches the toast's place: 20 px clear of the window's top and bottom.
    Dialog {
        id: tall
        modal: true
        title: "Tall"
        height: parent.height - 40
        width: 420
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: scene.accepted++
        function okButton() { return standardButton(Dialog.Ok) }
    }
    // Ends well above the toast.
    Dialog {
        id: small
        modal: true
        title: "Small"
        x: 200; y: 60; width: 320; height: 160
        standardButtons: Dialog.Close
    }
    // Reaches the toast's place but is not modal.
    Dialog {
        id: modeless
        modal: false
        closePolicy: Popup.NoAutoClose
        title: "Modeless"
        height: parent.height - 40
        width: 420
    }
    ToastNotification { id: toast; parent: Overlay.overlay; anchors.fill: parent; z: 1000 }
}
)", QUrl::fromLocalFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(QStringLiteral("settings_chrome_test_toast_dialog_scene.qml"))));
    QObject* object = component.beginCreate(m_engine->rootContext());
    QVERIFY2(object, qPrintable(component.errorString()));
    auto* sceneItem = qobject_cast<QQuickItem*>(object);
    sceneItem->setParentItem(m_window->contentItem());
    component.completeCreate();
    QScopedPointer<QQuickItem> scene(sceneItem);
    settle();
    QObject* tall = scene->property("tall").value<QObject*>();
    QObject* small = scene->property("small").value<QObject*>();
    QObject* modeless = scene->property("modeless").value<QObject*>();
    auto* toast = scene->property("toast").value<QQuickItem*>();
    QVERIFY(tall && small && modeless && toast);
    auto* box = toast->findChild<QQuickItem*>(QStringLiteral("toastBox"));
    auto* label = toast->findChild<QQuickItem*>(QStringLiteral("toastText"));
    QVERIFY(box && label);
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const qsizetype warningsBefore = g_warnings.size();
    const auto show = [&](const QString& text, int duration) {
        QVariantMap opts;
        opts.insert(QStringLiteral("duration"), duration);
        QMetaObject::invokeMethod(toast, "show", Q_ARG(QVariant, text), Q_ARG(QVariant, opts));
        settle();
    };
    const auto open = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "open");
        const bool up = QTest::qWaitFor([d] { return d->property("opened").toBool(); }, 3000);
        settle();
        return up;
    };
    const auto shut = [&](QObject* d) {
        QMetaObject::invokeMethod(d, "close");
        const bool down = QTest::qWaitFor([d] { return !d->property("visible").toBool(); }, 3000);
        settle();
        return down;
    };
    const auto pending = [&] { return !toast->property("current").isNull() && toast->property("current").isValid(); };
    const auto sceneRect = [](QQuickItem* it) { return it->mapRectToScene(QRectF(0, 0, it->width(), it->height())); };
    const auto dialogRect = [&](QObject* d) {
        return sceneRect(d->property("contentItem").value<QQuickItem*>()->parentItem());
    };

    // 1. Shown while the tall dialog is open: it waits — not drawn, and not
    // expiring — and the dialog's OK, under the toast's place, takes a click.
    QVERIFY(open(tall));
    show(QStringLiteral("Waits for the dialog"), 3000);
    QVERIFY2(sceneRect(box).intersects(dialogRect(tall)), "the tall dialog does not reach the toast's place: the check proves nothing");
    QVERIFY2(!box->isVisible(), "the toast is drawn over a modal dialog it covers");
    QTest::qWait(4000);
    QVERIFY2(pending() && !box->isVisible(), "the toast expired unseen while it waited for the dialog");
    auto* ok = qobject_cast<QQuickItem*>([&] { QVariant r; QMetaObject::invokeMethod(tall, "okButton", Q_RETURN_ARG(QVariant, r)); return r.value<QObject*>(); }());
    QVERIFY(ok);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(ok).toPoint());
    QTRY_VERIFY(!tall->property("visible").toBool());
    QCOMPARE(scene->property("accepted").toInt(), 1);
    // The dialog gone: the toast shows, for its full time, then goes.
    QTRY_VERIFY2(box->isVisible(), "the toast does not show once the dialog has closed");
    QCOMPARE(label->property("text").toString(), QStringLiteral("Waits for the dialog"));
    QTest::qWait(1000);
    QVERIFY2(box->isVisible(), "the toast that waited did not get its full time");
    QTRY_VERIFY_WITH_TIMEOUT(!box->isVisible() && !pending(), 8000);

    // 2. Showing when the tall dialog opens: it steps aside at once and
    // comes back, with its full time again, when the dialog closes.
    show(QStringLiteral("Was showing"), 4000);
    QVERIFY(box->isVisible());
    QTest::qWait(3000);
    QVERIFY(open(tall));
    QVERIFY2(!box->isVisible(), "a toast that was showing stays over the dialog that opened");
    // (Its time still running, it would be gone a second from now.)
    QTest::qWait(2500);
    QVERIFY2(pending(), "the toast expired while the dialog covered its place");
    QVERIFY(shut(tall));
    QTRY_VERIFY(box->isVisible());
    // (With only what was left of its time — one second — it would be gone
    // 1.5 s before this check; with its full time it has 1.5 s to go.)
    QTest::qWait(2500);
    QVERIFY2(box->isVisible(), "back after the dialog, the toast did not get its full time");
    QTRY_VERIFY_WITH_TIMEOUT(!box->isVisible() && !pending(), 8000);

    // 3. Queued toasts keep their order through the wait.
    QVERIFY(open(tall));
    show(QStringLiteral("First"), 2000);
    show(QStringLiteral("Second"), 2000);
    QVERIFY(!box->isVisible());
    QVERIFY(shut(tall));
    QTRY_VERIFY(box->isVisible());
    QCOMPARE(label->property("text").toString(), QStringLiteral("First"));
    QTRY_COMPARE_WITH_TIMEOUT(label->property("text").toString(), QStringLiteral("Second"), 8000);
    QVERIFY(box->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!box->isVisible() && !pending(), 8000);

    // 4. As before where it covers no modal dialog: a modal dialog it does
    // not reach, and a dialog that is not modal.
    QVERIFY(open(small));
    show(QStringLiteral("Beside a small dialog"), 60000);
    QVERIFY2(!sceneRect(box).intersects(dialogRect(small)), "the small dialog reaches the toast: the check proves nothing");
    QVERIFY2(box->isVisible(), "the toast waits for a modal dialog it does not cover");
    QVERIFY(shut(small));
    QVERIFY(box->isVisible());
    QVERIFY(open(modeless));
    QVERIFY2(sceneRect(box).intersects(dialogRect(modeless)), "the modeless dialog does not reach the toast: the check proves nothing");
    QVERIFY2(box->isVisible(), "the toast waits for a dialog that is not modal");
    QVERIFY(shut(modeless));
    QMetaObject::invokeMethod(toast, "dismiss");
    settle();
    QVERIFY(!box->isVisible());
    QCOMPARE(g_warnings.size(), warningsBefore);
}

// L3. The video-export progress pulse, What's New's reading-progress track,
// the "Show me" frame and the drop veil take their colours from Theme, in
// all six looks x schemes: the pulse is Theme.text (white at 25 % vanished
// on the light tracks: 1.10:1), visible on the bar's track AND on its fill;
// the track Theme.border with a Theme.accent fill (as the style's
// ProgressBar); the "Show me" frame Theme.brand (#3498db in every palette);
// the veil Theme.scrim with a Theme.video frame (#ff8c00, the old literal) —
// main.qml is pinned at the source, it cannot be loaded here.
void SettingsChromeTest::pulseTrackFlashAndVeilFollowTheTheme()
{
    QScopedPointer<QQuickItem> progressScene;
    QObject* progress = createDialog("VideoExportProgressDialog", progressScene);
    QVERIFY(progress);
    QVERIFY(openDialog(progress));   // at 0 %: the pulse shows
    QQuickItem* bar = firstOfClass(progress->property("contentItem").value<QQuickItem*>(), "QQuickProgressBar");
    QVERIFY(bar);
    QQuickItem* pulse = nullptr;
    for (QQuickItem* it : bar->childItems())
        if (it->inherits("QQuickRectangle"))
            pulse = it;
    QVERIFY(pulse && pulse->isVisible());

    QScopedPointer<QQuickItem> notesScene(createScene(kWhatsNewScene, QStringLiteral("settings_chrome_test_whatsnew_scene.qml")));
    QVERIFY(notesScene);
    QObject* notes = notesScene->property("dialog").value<QObject*>();
    QVERIFY(notes);
    notes->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"), QVariantList(), 40),
                                                  release(QStringLiteral("9.8.0"), QVariantList(), 40) });

    QScopedPointer<QQuickItem> flash(loadAppFile(QStringLiteral("ShowMeFlash.qml"), 10, 10));
    QVERIFY(flash);

    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        settle();
        const QString combo = c.look + QLatin1Char('-') + c.scheme;
        const auto token = [&](const char* name) { return m_theme->property(name).value<QColor>(); };
        // The pulse.
        const QColor ink = pulse->property("color").value<QColor>();
        QVERIFY2(ink == token("text"), qPrintable(combo + QStringLiteral(": the pulse is %1, not Theme.text").arg(ink.name(QColor::HexArgb))));
        const double onTrack = contrastRatio(ink, token("border"));
        const double onFill = contrastRatio(ink, token("accent"));
        qInfo("%s: pulse %s on the track %s %.2f:1, on the fill %s %.2f:1", qPrintable(combo), qPrintable(ink.name()),
              qPrintable(token("border").name()), onTrack, qPrintable(token("accent").name()), onFill);
        QVERIFY2(onTrack >= 1.5 && onFill >= 1.5, qPrintable(combo + QStringLiteral(": the pulse is hard to see")));
        // What's New's reading-progress track (shown: the notes overflow).
        QVERIFY(openDialog(notes));
        QQuickItem* track = nullptr;
        for (QQuickItem* it : descendants(notes->property("footer").value<QQuickItem*>()))
            if (it->inherits("QQuickRectangle") && qFuzzyCompare(it->property("radius").toReal(), 3.0)
                    && it->parentItem()->inherits("QQuickRowLayout"))
                track = it;
        QVERIFY(track && track->isVisible());
        QQuickItem* fill = nullptr;
        for (QQuickItem* it : track->childItems())
            if (it->inherits("QQuickRectangle"))
                fill = it;
        QVERIFY(fill);
        QVERIFY2(track->property("color").value<QColor>() == token("border"),
                 qPrintable(combo + QStringLiteral(": the reading track is %1, not Theme.border").arg(track->property("color").value<QColor>().name())));
        QVERIFY2(fill->property("color").value<QColor>() == token("accent"),
                 qPrintable(combo + QStringLiteral(": the reading fill is %1, not Theme.accent").arg(fill->property("color").value<QColor>().name())));
        QMetaObject::invokeMethod(notes, "close");
        QTRY_VERIFY(!notes->property("visible").toBool());
        // The "Show me" frame, and the two meaning colours the veil uses.
        QVERIFY2(flash->property("border").value<QObject*>()->property("color").value<QColor>() == token("brand"),
                 qPrintable(combo + QStringLiteral(": the \"Show me\" frame is not Theme.brand")));
        QVERIFY2(token("brand") == QColor(QStringLiteral("#3498db")), qPrintable(combo + QStringLiteral(": Theme.brand is ") + token("brand").name()));
        QVERIFY2(token("video") == QColor(QStringLiteral("#ff8c00")), qPrintable(combo + QStringLiteral(": Theme.video is ") + token("video").name()));
        QCOMPARE(token("scrim").name(QColor::HexArgb), QStringLiteral("#80000000"));
    }
    QMetaObject::invokeMethod(progress, "close");
    QTRY_VERIFY(!progress->property("visible").toBool());
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));

    // The veil (source pin): the scrim, a 3 px video-orange frame, its text.
    const QString main = qmlCode(QStringLiteral("main.qml"));
    static const QRegularExpression veil(QStringLiteral(
        "Rectangle \\{\\s*anchors\\.fill: parent\\s*visible: fileDropArea\\.containsDrag\\s*color: Theme\\.scrim\\s*"
        "border\\.color: Theme\\.video\\s*border\\.width: 3\\s*Label \\{\\s*anchors\\.centerIn: parent\\s*"
        "text: qsTr\\(\"Drop dive logs or videos to import\"\\)\\s*color: \"white\""));
    QCOMPARE(main.count(veil), 1);
}

// L3. What's New keeps 20 px to the window's edges in the 960 x 600 minimum
// window (it touched both edges), and keeps its size where it fits.
void SettingsChromeTest::whatsNewKeepsAMarginInASmallWindow()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("dark"));
    QScopedPointer<QQuickItem> scene(createScene(kWhatsNewScene, QStringLiteral("settings_chrome_test_whatsnew_scene.qml")));
    QVERIFY(scene);
    QObject* dialog = scene->property("dialog").value<QObject*>();
    QVERIFY(dialog);
    const QSize was = m_window->size();
    const auto box = [&] {
        auto* popup = dialog->property("contentItem").value<QQuickItem*>()->parentItem();
        return popup->mapRectToScene(QRectF(0, 0, popup->width(), popup->height()));
    };
    // Short notes in the big window: as tall as its content.
    dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"), QVariantList(), 2) });
    QVERIFY(openDialog(dialog));
    QCOMPARE(dialog->property("height").toReal(), dialog->property("implicitHeight").toReal());
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    // Long notes: 680 (its cap) where it fits...
    dialog->setProperty("releases", QVariantList { release(QStringLiteral("9.9.0"), QVariantList(), 40),
                                                   release(QStringLiteral("9.8.0"), QVariantList(), 40) });
    m_window->resize(1280, 1024);
    QTRY_COMPARE(m_window->height(), 1024);
    QVERIFY(openDialog(dialog));
    QCOMPARE(box().height(), 680.0);
    QCOMPARE(box().width(), 560.0);
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    // ...and 20 px clear of every edge of the 960 x 600 minimum window.
    m_window->resize(960, 600);
    QTRY_COMPARE(m_window->height(), 600);
    settle();
    QVERIFY(openDialog(dialog));
    const QRectF r = box();
    qInfo("What's New in 960 x 600: %.0f,%.0f %.0f x %.0f", r.x(), r.y(), r.width(), r.height());
    QVERIFY2(r.top() >= 20 && r.bottom() <= 600 - 20 && r.left() >= 20 && r.right() <= 960 - 20,
             qPrintable(QStringLiteral("What's New at %1,%2 %3 x %4 in a 960 x 600 window").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
    QCOMPARE(r.width(), 560.0);
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(!dialog->property("visible").toBool());
    m_window->resize(was);
    QTRY_COMPARE(m_window->size(), was);
    settle();
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// L0. In the real app the error box and Select Dive open right after Qt's
// own file dialog — another window — has closed, before the main window is
// active again; the window's activation then hands the focus back with its
// own reason, which draws no ring. The focus the dialog gave at its opening
// shows anyway: the message box's OK its ring, Select Dive's first row the
// row's 1 px accent border (not a chosen row: no accent ground).
// Opens with `openIt` while another window is the active one, then makes
// the gallery window active again.
void SettingsChromeTest::openBehindAnotherWindow(const std::function<void()>& openIt)
{
    QWindow other;
    other.setGeometry(0, 0, 40, 40);
    other.show();
    other.requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(&other));
    openIt();
    other.hide();
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    settle();
}

QString SettingsChromeTest::focusName() const
{
    QQuickItem* f = m_window->activeFocusItem();
    return f ? QStringLiteral("%1 \"%2\" (ring %3)")
                   .arg(QLatin1String(f->metaObject()->className()), f->property("text").toString())
                   .arg(f->property("visualFocus").toBool())
             : QStringLiteral("nothing");
}

void SettingsChromeTest::messageBoxShowsItsFocusWhenOpenedBehindAnotherWindow()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    // The message box: OK with its ring.
    {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog("InfoDialog", scene);
        QVERIFY(dialog);
        dialog->setProperty("title", QStringLiteral("Import Error"));
        dialog->setProperty("message", QStringLiteral("Unsupported file format: junk.ssrf"));
        openBehindAnotherWindow([&] { QVERIFY(openDialog(dialog)); });
        QQuickItem* ok = dialogButton(dialog, QStringLiteral("OK"));
        QVERIFY(ok);
        QVERIFY2(m_window->activeFocusItem() == ok && ok->property("visualFocus").toBool(),
                 qPrintable(QStringLiteral("message box opened behind another window: the focus is on ") + focusName()));
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
    m_window->contentItem()->forceActiveFocus();
    settle();
}

void SettingsChromeTest::selectDiveShowsItsFocusedRowWhenOpenedBehindAnotherWindow()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    {
        QScopedPointer<QQuickItem> scene;
        QObject* dialog = createDialog("DiveSelectionDialog", scene);
        QVERIFY(dialog);
        const QVariantList dives = { dive(441, QStringLiteral("Lobos"), 10), dive(442, QStringLiteral("Monastery"), 11) };
        openBehindAnotherWindow([&] {
            QMetaObject::invokeMethod(dialog, "show", Q_ARG(QVariant, QVariant(dives)));
            QTRY_VERIFY(dialog->property("opened").toBool());
        });
        QQuickItem* row = m_window->activeFocusItem();
        QVERIFY2(row && row->inherits("QQuickItemDelegate") && row->property("visualFocus").toBool()
                     && !row->property("highlighted").toBool(),
                 qPrintable(QStringLiteral("Select Dive opened behind another window: the focus is on ") + focusName()));
        QVERIFY2(qFuzzyIsNull(row->y() - firstOfClass(dialog->property("contentItem").value<QQuickItem*>(), "QQuickListView")
                                              ->property("originY").toReal()),
                 "the focused row is not the first one");
        QQuickItem* ground = row->property("background").value<QQuickItem*>();
        QVERIFY(ground);
        const QColor accent = m_theme->property("accent").value<QColor>();
        QCOMPARE(ground->property("border").value<QObject*>()->property("width").toReal(), 1.0);
        QCOMPARE(ground->property("border").value<QObject*>()->property("color").value<QColor>(), accent);
        // ...and on screen: the row's top edge, mid-width, is the accent.
        const QImage shot = m_window->grabWindow();
        const QPointF top = row->mapToScene(QPointF(row->width() / 2, 0.5));
        const QColor seen(shot.pixel(int(top.x() * shot.devicePixelRatio()), int(top.y() * shot.devicePixelRatio())));
        QVERIFY2(seen == accent, qPrintable(QStringLiteral("the focused row's top edge is %1, not the accent %2").arg(seen.name(), accent.name())));
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
    m_window->contentItem()->forceActiveFocus();
    settle();
}

// F3. The toolbar's Export button names what the current tab exports
// ("Export Overlay", "Export Profile", "Export..."), and it used to take the
// width of that label: on a tab switch the button, the separator and
// Undo / Redo right of it jumped sideways. The button now keeps the width of
// its widest label in the current look on every tab, icon and label where
// they were. main.qml cannot be loaded here: the button's block is cut out
// of the real file (the ToolButton holding the "document-save" icon) and
// run in a toolbar row between an Import button and the separator. The
// reference widths are plain ToolButtons with each label, measured in the
// same run (no pixel count: the three looks have different faces, and
// Windows text metrics differ).
void SettingsChromeTest::exportButtonKeepsOneWidthOnEveryTab()
{
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/main.qml"), &ok);
    QVERIFY(ok);
    const qsizetype bar = code.indexOf(QLatin1String("header: ToolBar {"));
    QVERIFY(bar > 0);
    const qsizetype icon = code.indexOf(QLatin1String("icon.name: \"document-save\""), bar);
    QVERIFY2(icon > bar, "no Export button (document-save icon) in main.qml's toolbar");
    qsizetype open = -1;
    for (qsizetype i = icon, depth = 0; i >= 0; --i) {
        if (code.at(i) == QLatin1Char('}'))
            ++depth;
        else if (code.at(i) == QLatin1Char('{') && depth-- == 0) {
            open = i;
            break;
        }
    }
    QVERIFY(open > bar);
    QVERIFY2(code.left(open).trimmed().endsWith(QLatin1String("ToolButton")), "the Export button is not a ToolButton");
    QString block;
    for (qsizetype i = open, depth = 0; i < code.size(); ++i) {
        if (code.at(i) == QLatin1Char('{'))
            ++depth;
        else if (code.at(i) == QLatin1Char('}') && --depth == 0) {
            block = code.mid(open, i - open + 1);
            break;
        }
    }
    QVERIFY(!block.isEmpty());

    const QByteArray qml = "import QtQuick\nimport QtQuick.Controls\nimport QtQuick.Layouts\n"
                           "Item {\n    width: 1280; height: 46\n"
                           "    property alias tabs: contentTabs\n    property alias row: r\n"
                           "    property alias probes: p\n    property alias separator: sep\n"
                           "    TabBar { id: contentTabs; visible: false\n"
                           "        TabButton { text: \"a\" } TabButton { text: \"b\" } TabButton { text: \"c\" } TabButton { text: \"d\" } }\n"
                           "    Item { id: p; visible: false\n"
                           "        ToolButton { text: \"Export Overlay\"; icon.name: \"document-save\" }\n"
                           "        ToolButton { text: \"Export Profile\"; icon.name: \"document-save\" }\n"
                           "        ToolButton { text: \"Export...\"; icon.name: \"document-save\" } }\n"
                           "    RowLayout {\n        id: r; anchors.fill: parent; spacing: 4\n"
                           "        ToolButton { text: \"Import\"; icon.name: \"document-open\" }\n"
                           "        ToolButton " + block.toUtf8() + "\n"
                           "        ToolSeparator { id: sep }\n"
                           "        Item { Layout.fillWidth: true }\n    }\n}\n";
    QScopedPointer<QQuickItem> scene(createScene(qml, QStringLiteral("settings_chrome_test_toolbar_scene.qml")));
    QVERIFY(scene);
    QObject* tabs = scene->property("tabs").value<QObject*>();
    auto* row = scene->property("row").value<QQuickItem*>();
    auto* probes = scene->property("probes").value<QQuickItem*>();
    auto* separator = scene->property("separator").value<QQuickItem*>();
    QVERIFY(tabs && row && probes && separator);
    QQuickItem* button = row->childItems().value(1);
    QVERIFY(button && button->inherits("QQuickAbstractButton"));
    const auto restoreLook = qScopeGuard([this] { setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark")); });

    QSet<qreal> widthPerLook;
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        qreal widest = 0;
        for (QQuickItem* probe : probes->childItems())
            widest = qMax(widest, probe->implicitWidth());
        QVERIFY(widest > 0);
        widthPerLook.insert(widest);
        qreal separatorX = -1;
        qreal iconX = -1;
        for (int tab = 0; tab < 4; ++tab) {
            tabs->setProperty("currentIndex", tab);
            settle();
            const QString where = QStringLiteral("%1 %2, tab %3 (\"%4\")").arg(QLatin1String(step.look), QLatin1String(step.scheme))
                                      .arg(tab).arg(button->property("text").toString());
            // The widest label's width, on every tab (the layout rounds a
            // width to a whole pixel).
            QVERIFY2(qAbs(button->width() - widest) < 1,
                     qPrintable(where + QStringLiteral(": the button is %1 px wide, its widest label needs %2").arg(button->width()).arg(widest)));
            // Nothing right of it moves.
            const qreal sx = separator->mapToScene(QPointF(0, 0)).x();
            if (separatorX < 0)
                separatorX = sx;
            QVERIFY2(qAbs(sx - separatorX) < 0.01,
                     qPrintable(where + QStringLiteral(": the separator moved from %1 to %2").arg(separatorX).arg(sx)));
            // The icon stays where it is; the label is shown whole.
            QQuickItem* glyph = nullptr;
            QQuickItem* label = nullptr;
            for (QQuickItem* it : descendants(button)) {
                if (!glyph && it->isVisible() && it->inherits("QQuickShape")
                        && it->property("name").toString() == QLatin1String("document-save"))
                    glyph = it;
                if (!label && it->isVisible() && it->inherits("QQuickText") && it->property("text").toString() == button->property("text").toString())
                    label = it;
            }
            QVERIFY2(glyph && label, qPrintable(where + QStringLiteral(": no icon or no label")));
            const qreal gx = glyph->mapToScene(QPointF(0, 0)).x();
            if (iconX < 0)
                iconX = gx;
            QVERIFY2(qAbs(gx - iconX) < 0.01, qPrintable(where + QStringLiteral(": the icon moved from %1 to %2").arg(iconX).arg(gx)));
            QVERIFY2(!label->property("truncated").toBool(), qPrintable(where + QStringLiteral(": the label is elided")));
            QVERIFY2(label->mapToScene(QPointF(label->width(), 0)).x() <= button->mapToScene(QPointF(button->width(), 0)).x(),
                     qPrintable(where + QStringLiteral(": the label ends outside the button")));
        }
        tabs->setProperty("currentIndex", 0);
    }
    qInfo("Export button widths over the looks: %s", qPrintable([&] {
        QStringList w;
        for (qreal v : widthPerLook)
            w << QString::number(v);
        w.sort();
        return w.join(QLatin1String(", "));
    }()));
}

// F4. The window's minimum height (main.qml) is 600 — and 520 on a screen
// less than 700 px high, where 600 plus a title bar and a panel cannot be
// shown: a 1366 x 768 laptop at 125 % is about 1093 x 614 logical px, and
// with a fixed 600 the window manager could neither show the window whole
// nor make it smaller. 520 is the lowest height at which the four tabs and
// the export dialogs were seen whole in the real app (960 x 520, two looks,
// both Qt). The rule reads the SCREEN's height only: what a panel leaves
// free is not known everywhere (on Wayland Qt reports the whole screen as
// free, and beside a second monitor the free area is the whole desktop's),
// and the title bar's height is known nowhere. The width stays 960: at 880
// the tab-0 strip's "Show grid" is cut by the sidebar.
// main.qml cannot be loaded here (and the offscreen screen is fixed): its
// root-level expressions are read from the file and evaluated against a
// table of screens.
void SettingsChromeTest::windowMinimumGivesWayOnASmallScreen()
{
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/main.qml"), &ok);
    QVERIFY(ok);
    const QString root = code.left(code.indexOf(QLatin1String("header: ToolBar {")));
    QVERIFY(!root.isEmpty());
    const auto expression = [&](const char* name) {
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("\\n    (?:readonly property int )?%1:\\s*([^\\n]+)")
                                                                 .arg(QLatin1String(name))).match(root);
        return m.hasMatch() ? m.captured(1).trimmed() : QString();
    };
    const QString minW = expression("minimumWidth");
    const QString minH = expression("minimumHeight");
    QVERIFY2(!minW.isEmpty() && !minH.isEmpty(), "the window declares no minimumWidth / minimumHeight");
    const QString roomH = expression("screenRoomHeight");   // what minimumHeight may read

    struct Room { const char* what; int availW, availH, w, h; int wantH; };
    const Room screens[] = {
        { "1920 x 1080 desktop, 40 px panel", 1920, 1040, 1920, 1080, 600 },
        { "1366 x 768 at 100 %", 1366, 724, 1366, 768, 600 },
        { "1280 x 720", 1280, 676, 1280, 720, 600 },
        // Wayland: the free area Qt reports is the whole screen.
        { "1366 x 768 laptop at 125 %, Wayland", 1093, 614, 1093, 614, 520 },
        { "1366 x 768 laptop at 125 %, X11, 44 px panel", 1093, 570, 1093, 614, 520 },
        // Beside a larger monitor the free area is the whole desktop's.
        { "that laptop beside a 2560 x 1440 monitor", 3653, 1440, 1093, 614, 520 },
        { "the large monitor beside that laptop", 3653, 1440, 2560, 1440, 600 },
        { "a screen 699 px high", 1200, 699, 1200, 699, 520 },
        { "a screen 700 px high", 1200, 700, 1200, 700, 600 },
        { "a very small screen", 800, 480, 800, 500, 520 },
        { "screen not known yet", 0, 0, 0, 0, 600 },
    };
    for (const Room& s : screens) {
        QJSEngine js;
        QJSValue screen = js.newObject();
        screen.setProperty(QStringLiteral("desktopAvailableWidth"), s.availW);
        screen.setProperty(QStringLiteral("desktopAvailableHeight"), s.availH);
        screen.setProperty(QStringLiteral("width"), s.w);
        screen.setProperty(QStringLiteral("height"), s.h);
        js.globalObject().setProperty(QStringLiteral("Screen"), screen);
        if (!roomH.isEmpty())
            js.globalObject().setProperty(QStringLiteral("screenRoomHeight"), js.evaluate(roomH));
        const QJSValue w = js.evaluate(minW);
        const QJSValue h = js.evaluate(minH);
        QVERIFY2(!w.isError() && !h.isError(), qPrintable(w.toString() + QLatin1Char(' ') + h.toString()));
        QVERIFY2(w.toInt() == 960 && h.toInt() == s.wantH,
                 qPrintable(QStringLiteral("%1: minimum %2 x %3, want 960 x %4")
                                .arg(QLatin1String(s.what)).arg(w.toInt()).arg(h.toInt()).arg(s.wantH)));
    }
}

void SettingsChromeTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(SettingsChromeTest)
#include "settings_chrome_test.moc"
