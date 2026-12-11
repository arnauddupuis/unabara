// video_chrome_test — the Video tab's chrome (unified UI, chunk 6): the
// runtime checks of ClipStrip, VideoInspector, SyncSection, ColorPanel,
// VideoOverlayItem, PercentField and VideoSyncPlayer, loaded BY SOURCE PATH
// on the set-up app_chrome_test uses (app_chrome_harness.h).
//
// A separate executable because app_chrome_test already takes most of its
// ctest TIMEOUT on the Windows CI job. The SOURCE scans of these files
// (appChromeUsesThemeTokens: kChromeMigrated + the counted allow-list, and
// appThemeTokensExist) stay in app_chrome_test: one list, one scan.

#include <QtTest>

#include "app_chrome_harness.h"

#include <QCryptographicHash>

#include "include/core/color_grade.h"
#include "include/core/video_overlay_layout.h"
#include "include/export/frame_compositor.h"
#include "include/ui/color_grade_controller.h"

using namespace AppChrome;

namespace {

// ── what the Video tab's files read besides the harness's context ───────
// `config`: the unit system (VideoSyncPlayer's Connections) and the
// section store (CollapsibleSection) — on a child context, so the root
// context's C++ ConfigStub (app_chrome_test's) stays as it is.
const char kVideoConfigStub[] = R"QML(import QtQuick
QtObject {
    property int unitSystem: 0
    property string activeTemplatePath: ""
    property var sections: ({})
    function sectionExpanded(k, d) { return sections[k] !== undefined ? sections[k] : d }
    function setSectionExpanded(k, e) { sections[k] = e }
    // The camera pairings SyncSection reads and writes (Config's API).
    property var pairings: ({})
    signal cameraPairingsChanged()
    function cameraPairingNames() { return Object.keys(pairings) }
    function cameraCalibrationConstant(n) { return pairings[n] !== undefined ? pairings[n] : 0 }
    function addOrUpdateCameraPairing(n, c) { var p = pairings; p[n] = c; pairings = p; cameraPairingsChanged() }
    function clearPairingsForTest() { pairings = ({}); cameraPairingsChanged() }
}
)QML";

// What VideoSyncPlayer's Connections on the overlay generator listen to.
const char kVideoOverlayGeneratorStub[] = R"QML(import QtQuick
QtObject {
    property font font: Qt.font({ pointSize: 12 })
    property color labelColor; property color valueColor
    property bool showDepth: true; property bool showTemperature: true; property bool showNDL: true
    property bool showPressure: true; property bool showTime: true
    property bool showPO2Cell1: false; property bool showPO2Cell2: false; property bool showPO2Cell3: false
    property bool showCompositePO2: false
    property real backgroundOpacity: 1.0
    signal templateChanged(); signal cellsChanged(); signal cellLayoutChanged()
    function templateDisplayName(p) { return p }
}
)QML";

// The 19 ProfileGenerator change signals VideoSyncPlayer listens to.
const char kVideoProfileGeneratorStub[] = R"QML(import QtQuick
QtObject {
    property color backgroundColor; property real backgroundOpacity: 0
    property color curveColor; property int curveWidth: 3
    property color indicatorColor; property int indicatorMode: 0; property int indicatorRadius: 6
    property int outputWidth: 1280; property int outputHeight: 300
    property color decoZoneColor; property real decoZoneOpacity: 0.35
    property bool gridEnabled: false; property color gridColor; property real gridOpacity: 0.5
    property real gridDepthInterval: 10; property int gridTimeInterval: 300; property int gridLineWidth: 1
    property bool gridShowLabels: true
    property int pulsePeriodMs: 1000
}
)QML";

// A stand-in for the two QtMultimedia types VideoSyncPlayer uses, written
// into the test's temp dir and put FIRST on the import path: no media
// backend, no audio service (the real module prints a PulseAudio warning on
// Qt 6.8 without a sound server, and this suite fails on any warning), the
// same on every platform. Its VideoOutput's contentRect is writable, so a
// slot can letterbox the picture.
const char kStandInQmldir[] = "module QtMultimedia\nMediaPlayer 6.0 MediaPlayer.qml\nVideoOutput 6.0 VideoOutput.qml\n";
const char kStandInMediaPlayer[] = R"QML(import QtQuick
QtObject {
    enum PlaybackState { StoppedState, PlayingState, PausedState }
    enum MediaStatus { NoMedia, LoadingMedia, LoadedMedia, StalledMedia, BufferingMedia, BufferedMedia, EndOfMedia, InvalidMedia }
    property url source
    property int position: 0
    property int duration: 0
    property int playbackState: 0
    property int mediaStatus: 2 // LoadedMedia
    property var videoOutput: null
    function play() { playbackState = 1 }
    function pause() { playbackState = 2 }
    function stop() { playbackState = 0 }
    function setPosition(p) { position = p }
}
)QML";
const char kStandInVideoOutput[] = R"QML(import QtQuick
Item {
    property rect contentRect: Qt.rect(0, 0, width, height)
    property var videoSink: null
}
)QML";

// Answers every request with a picture of one colour.
class StubImageProvider : public QQuickImageProvider
{
public:
    StubImageProvider(const QColor& colour, const QSize& size)
        : QQuickImageProvider(QQuickImageProvider::Image), m_colour(colour), m_size(size) {}
    QImage requestImage(const QString&, QSize* size, const QSize&) override
    {
        QImage image(m_size, QImage::Format_ARGB32_Premultiplied);
        image.fill(m_colour);
        if (size)
            *size = image.size();
        return image;
    }
private:
    QColor m_colour;
    QSize m_size;
};

// The thumbnail every clip card gets (opaque, one colour: the label ground
// over it can be computed).
const QColor kThumbColour(0x20, 0x90, 0x40);

// The first descendant of `root` of class `cls` whose `text` is `text`.
QQuickItem* withText(QQuickItem* root, const char* cls, const QString& text)
{
    for (QQuickItem* it : descendants(root))
        if (it->inherits(cls) && it->property("text").toString() == text)
            return it;
    return nullptr;
}

// QTest::keyClicks() takes a QWidget only.
void typeText(QQuickWindow* window, const QString& text)
{
    for (const QChar c : text)
        QTest::keyClick(window, c.toLatin1());
}

// `over` drawn with its own alpha on the opaque `under`.
QColor composite(const QColor& over, const QColor& under)
{
    const double a = over.alphaF();
    return QColor(qRound(a * over.red() + (1 - a) * under.red()),
                  qRound(a * over.green() + (1 - a) * under.green()),
                  qRound(a * over.blue() + (1 - a) * under.blue()));
}

bool closeTo(const QColor& a, const QColor& b, int tolerance = 2)
{
    return qAbs(a.red() - b.red()) <= tolerance && qAbs(a.green() - b.green()) <= tolerance
        && qAbs(a.blue() - b.blue()) <= tolerance;
}

QColor pixelAt(const QImage& shot, QQuickItem* it, const QPointF& local)
{
    const QPointF p = it->mapToScene(local);
    return shot.pixelColor(int(std::floor(p.x())), int(std::floor(p.y())));
}

// An attached-property expression (ToolTip.text, ToolTip.visible) read on `item`.
QVariant attached(QQuickItem* item, const QString& expression)
{
    QQmlExpression e(qmlContext(item), item, expression);
    return e.evaluate();
}

} // namespace

class VideoChromeTest : public AppChromeHarness
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void harnessLoadsAnAppFile();

    // Chunk 6, pass B: the clip strip, the viewer, the transport, the
    // overlay items.
    void clipStripFollowsTheTheme();
    void clipStripKeepsItsContract();
    void clipStripShowsEveryClipState();
    void clipStripHintStaysInTheStrip();
    void cardClickCommitsAHalfTypedFieldToItsClip();
    void videoPlayerChromeFollowsTheTheme();
    void videoPlayerKeepsItsContract();
    // Follow-up pass E: old faults of the Video tab.
    void overlaysReloadWhenTheDiveChanges();
    void transportShowsOnlyItsOwnClip();
    void overlayChromeStaysOnTheStage();
    void videoOverlayItemMatchesTheExport();

    // Chunk 6, pass C: the Video Inspector's content (VideoInspector,
    // SyncSection, ColorPanel, PercentField), in a SidePanel as main.qml
    // nests it.
    void videoInspectorKeepsItsSections();
    void videoInspectorControlsStillApply();
    void videoInspectorFollowsTheActiveClip();
    void videoInspectorFollowsTheMock();
    void videoInspectorFitsItsPanel();
    void percentFieldKeepsItsContract();
    // Follow-up pass E (E8a): the Created row in the locale's short form.
    void clipCreatedShowsTheLocaleShortForm();
    // E8c: the Colour section's "none" / "not set" fade with their row.
    void colourValuesFadeWithTheirRow();
    // Chunk 7, pass B (B2): the Save-preset dialog takes typing at once.
    void savePresetNameFieldTakesTypingAtOnce();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();

private:
    QQmlContext* videoContext();
    // The harness's prober, and one that fails on "broken" in the path.
    void useProber(bool failBroken);
    void removeAllClips();
    QList<QQuickItem*> cardsOf(QQuickItem* strip);
    QQuickItem* createStripScene(qreal width);
    QQuickItem* createPlayerScene(qreal width);
    void resetGrade();
    // Pass C: a prober that reads the clip's file name (ct = creation time,
    // hdr = 10-bit HLG, hlg = 8-bit HLG, tenbit = 10-bit untagged, vfr,
    // assumed, small = 1280x720, broken = fails), a
    // dive start, the grade following the active clip as main.cpp wires it.
    void prepareInspector();
    QQuickItem* createInspectorScene(int panelWidth);
    QList<QQuickItem*> sectionsOf(QQuickItem* inspector);
    void setPairings(bool one);

    QQmlContext* m_videoContext = nullptr;
    QObject* m_videoConfig = nullptr;
    ColorGradeController* m_grade = nullptr;
    QList<QMetaObject::Connection> m_gradeFollow;
};

void VideoChromeTest::initTestCase()
{
    initHarness(
        [] {
            // The strip's card reads VideoClip's enums (probe state, sync source).
            qmlRegisterUncreatableType<VideoClip>("Unabara.Core", 1, 0, "VideoClip", QStringLiteral("enums only"));
        },
        [this](QQmlApplicationEngine& engine) {
            const QString dir = m_dir.filePath(QStringLiteral("standin/QtMultimedia"));
            QDir().mkpath(dir);
            const auto write = [&dir](const char* name, const char* text) {
                QFile f(dir + QLatin1Char('/') + QLatin1String(name));
                if (f.open(QIODevice::WriteOnly))
                    f.write(text);
            };
            write("qmldir", kStandInQmldir);
            write("MediaPlayer.qml", kStandInMediaPlayer);
            write("VideoOutput.qml", kStandInVideoOutput);
            engine.addImportPath(m_dir.filePath(QStringLiteral("standin")));
            engine.addImageProvider(QStringLiteral("clipthumb"), new StubImageProvider(kThumbColour, QSize(160, 90)));
            engine.addImageProvider(QStringLiteral("overlay"), new StubImageProvider(Qt::transparent, QSize(32, 18)));
            engine.addImageProvider(QStringLiteral("profile"), new StubImageProvider(Qt::transparent, QSize(32, 18)));
            engine.addImageProvider(QStringLiteral("lutstrip"), new StubImageProvider(QColor(128, 128, 128), QSize(64, 8)));
        });
}

void VideoChromeTest::cleanupTestCase()
{
    cleanupHarness();
}

// The harness is up in this executable too: the gallery window, the Theme
// singleton, and an app file loaded by source path that shares that Theme.
void VideoChromeTest::harnessLoadsAnAppFile()
{
    QVERIFY(m_window && m_theme && m_clips);
    QScopedPointer<QQuickItem> label(loadAppFile(QStringLiteral("RowLabel.qml"), 112, 28));
    QVERIFY2(label, "RowLabel.qml did not load by source path");
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        QCOMPARE(hex(label->property("color")), hex(m_theme->property("dim")));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
}

// ── set-up shared by the chunk-6 slots ──────────────────────────────────

QQmlContext* VideoChromeTest::videoContext()
{
    if (!m_videoContext) {
        QObject* config = create(kVideoConfigStub);
        QObject* overlayGen = create(kVideoOverlayGeneratorStub);
        QObject* profileGen = create(kVideoProfileGeneratorStub);
        for (QObject* o : { config, overlayGen, profileGen })
            if (o)
                o->setParent(this);
        m_videoConfig = config;
        // The REAL controller (in the test library). Two doors lead from it
        // to Config::instance(): an anchor's "Set" and the depth feed (a
        // tab-active player with a dive, a clip and an enabled, depth-linked
        // grade). No slot opens either: the grade stays off, and
        // resetGrade() runs at the end of every slot that touches it.
        m_grade = new ColorGradeController(this);
        m_grade->setPresetDirectory(m_dir.filePath(QStringLiteral("presets")));
        m_videoContext = new QQmlContext(m_engine->rootContext(), this);
        m_videoContext->setContextProperty(QStringLiteral("config"), config);
        m_videoContext->setContextProperty(QStringLiteral("overlayGenerator"), overlayGen);
        m_videoContext->setContextProperty(QStringLiteral("profileGenerator"), profileGen);
        m_videoContext->setContextProperty(QStringLiteral("colorGrade"), m_grade);
    }
    return m_videoContext;
}

void VideoChromeTest::resetGrade()
{
    for (const QMetaObject::Connection& c : std::as_const(m_gradeFollow))
        QObject::disconnect(c);
    m_gradeFollow.clear();
    if (!m_grade)
        return;
    m_grade->setEnabled(false);
    m_grade->setDepthLinked(false);
    m_grade->setClip(nullptr);
    m_grade->setDive(nullptr);
}

void VideoChromeTest::useProber(bool failBroken)
{
    m_clips->setProberForTesting([failBroken](const QString& path) {
        VideoProbe::Result r;
        r.ok = !(failBroken && path.contains(QLatin1String("broken")));
        r.error = r.ok ? QString() : QStringLiteral("not a video");
        r.durationSeconds = 600;
        r.fpsNum = 30;
        r.fpsDen = 1;
        r.width = 1920;
        r.height = 1080;
        return r;
    });
}

void VideoChromeTest::removeAllClips()
{
    while (m_clips->count() > 0)
        m_clips->removeClip(0);
    settle();
}

// The cards of a strip, in strip order (the delegates carry `videoClip`).
QList<QQuickItem*> VideoChromeTest::cardsOf(QQuickItem* strip)
{
    QList<QQuickItem*> cards;
    for (QQuickItem* it : descendants(strip))
        if (it->property("videoClip").isValid() && it->property("hasThumbnail").isValid())
            cards << it;
    std::sort(cards.begin(), cards.end(), [](QQuickItem* l, QQuickItem* r) { return l->x() < r->x(); });
    return cards;
}

// The real ClipStrip.qml between two fields (the Tab chain around it).
QQuickItem* VideoChromeTest::createStripScene(qreal width)
{
    return createScene(QByteArray("import QtQuick\nimport QtQuick.Controls\n"
                                  "Item {\n"
                                  "    width: ") + QByteArray::number(width) + "; height: 200\n"
                                  "    property alias strip: strip\n"
                                  "    property alias before: before\n"
                                  "    property alias after: after\n"
                                  "    property int adds: 0\n"
                                  "    TextField { id: before; x: 0; y: 0; width: 100 }\n"
                                  "    ClipStrip { id: strip; x: 0; y: 40; width: parent.width; onAddRequested: parent.adds++ }\n"
                                  "    TextField { id: after; x: 0; y: 150; width: 100 }\n"
                                  "}\n",
                       QStringLiteral("video_chrome_test_strip_scene.qml"), videoContext());
}

// The real VideoSyncPlayer.qml on the stand-in QtMultimedia module, wired as
// main.qml wires it.
QQuickItem* VideoChromeTest::createPlayerScene(qreal width)
{
    return createScene(QByteArray("import QtQuick\n"
                                  "VideoSyncPlayer { width: ") + QByteArray::number(width)
                           + "; height: 560; videoClip: clipList.activeClip; dive: mainWindow.currentDive; tabActive: true }\n",
                       QStringLiteral("video_chrome_test_player_scene.qml"), videoContext());
}

// ── the clip strip (ClipStrip.qml) ──────────────────────────────────────

// The strip in the mock's look (call C3), in every look and scheme and
// through the look-only switches: panel ground with its bottom rule, the
// active card framed 2 px in videoText (the painted pixel too), the others
// 1 px border, the name / duration band on the veil (painted: the veil over
// the thumbnail), the name not bold; a disabled clip dims its picture, not
// its card; the "+" card's glyph dim (off without a dive).
void VideoChromeTest::clipStripFollowsTheTheme()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(true);
    removeAllClips();
    VideoClip* a = addClip(QStringLiteral("GX010042.MP4"));
    VideoClip* b = addClip(QStringLiteral("GX010043.MP4"));
    VideoClip* c = addClip(QStringLiteral("broken.MP4"));
    QVERIFY(a && b && c);
    b->setEnabled(false);
    m_clips->setActiveIndex(0);
    QScopedPointer<QQuickItem> scene(createStripScene(1000));
    QVERIFY(scene);
    auto* strip = scene->property("strip").value<QQuickItem*>();
    QVERIFY(strip);
    QList<QQuickItem*> cards = cardsOf(strip);
    QCOMPARE(cards.size(), 3);
    QTRY_VERIFY(cards.at(0)->property("hasThumbnail").toBool());
    {
        // the thumbnail's 200 ms fade-in, to its end (painted pixels below)
        QQuickItem* picture = namedItem(cards.at(0), QStringLiteral("clipCardPicture"));
        QQuickItem* image = picture ? firstOfClass(picture, "QQuickImage") : nullptr;
        QVERIFY(image);
        QTRY_COMPARE(image->opacity(), 1.0);
    }
    // the empty-strip hint is for the empty strip only
    QQuickItem* emptyHint = namedItem(strip, QStringLiteral("clipStripHint"));
    QVERIFY(emptyHint);
    QVERIFY2(!emptyHint->isVisible(), "the empty-strip hint shows with three clips");

    QVERIFY2(hex(strip->property("color")) == hex(m_theme->property("panel")),
             qPrintable(QStringLiteral("strip ground ") + hex(strip->property("color"))));
    QQuickItem* frameOn = namedItem(cards.at(0), QStringLiteral("clipCardFrame"));
    QQuickItem* frameOff = namedItem(cards.at(2), QStringLiteral("clipCardFrame"));
    QQuickItem* meta = namedItem(cards.at(0), QStringLiteral("clipCardMeta"));
    QQuickItem* name = namedItem(cards.at(0), QStringLiteral("clipCardName"));
    QQuickItem* duration = namedItem(cards.at(0), QStringLiteral("clipCardDuration"));
    QQuickItem* glyph = namedItem(strip, QStringLiteral("clipAddGlyph"));
    QVERIFY2(frameOn && frameOff && meta && name && duration && glyph,
             "the card's frame / meta band / name / duration or the \"+\" glyph is not there (objectNames "
             "clipCardFrame, clipCardMeta, clipCardName, clipCardDuration, clipAddGlyph)");
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const auto token = [this](const char* n) { return hex(m_theme->property(n)); };
        QVERIFY2(hex(strip->property("color")) == token("panel"), qPrintable(tag + QStringLiteral("strip ground ") + hex(strip->property("color"))));
        QVERIFY2(hex(QQmlProperty::read(frameOn, QStringLiteral("border.color"))) == token("videoText"),
                 qPrintable(tag + QStringLiteral("active frame ") + hex(QQmlProperty::read(frameOn, QStringLiteral("border.color")))));
        QCOMPARE(QQmlProperty::read(frameOn, QStringLiteral("border.width")).toInt(), 2);
        QVERIFY2(hex(QQmlProperty::read(frameOff, QStringLiteral("border.color"))) == token("border"),
                 qPrintable(tag + QStringLiteral("frame ") + hex(QQmlProperty::read(frameOff, QStringLiteral("border.color")))));
        QCOMPARE(QQmlProperty::read(frameOff, QStringLiteral("border.width")).toInt(), 1);
        QVERIFY2(hex(meta->property("color")) == token("veil") && meta->opacity() == 1.0,
                 qPrintable(tag + QStringLiteral("meta band ") + hex(meta->property("color"))));
        QVERIFY2(hex(name->property("color")) == token("text") && !name->property("font").value<QFont>().bold(),
                 qPrintable(tag + QStringLiteral("name ") + hex(name->property("color"))));
        QCOMPARE(name->property("font").value<QFont>().pixelSize(), 11);
        QVERIFY2(hex(duration->property("color")) == token("dim"), qPrintable(tag + QStringLiteral("duration ") + hex(duration->property("color"))));
        QVERIFY2(hex(glyph->property("color")) == token("dim"), qPrintable(tag + QStringLiteral("+ glyph ") + hex(glyph->property("color"))));
        // painted: the rule under the strip, the active frame, the veil over the thumbnail
        const QImage shot = m_window->grabWindow();
        QVERIFY2(hexAt(shot, strip, QPointF(5.5, strip->height() - 0.5)) == token("border"),
                 qPrintable(tag + QStringLiteral("strip's bottom row ") + hexAt(shot, strip, QPointF(5.5, strip->height() - 0.5))));
        QVERIFY2(hexAt(shot, cards.at(0), QPointF(0.5, cards.at(0)->height() / 2)) == token("videoText"),
                 qPrintable(tag + QStringLiteral("painted frame ") + hexAt(shot, cards.at(0), QPointF(0.5, cards.at(0)->height() / 2))));
        const QColor want = composite(m_theme->property("veil").value<QColor>(), kThumbColour);
        const QColor got = pixelAt(shot, meta, QPointF(2.5, meta->height() / 2));
        QVERIFY2(closeTo(got, want), qPrintable(tag + QStringLiteral("under the name: ") + got.name() + QStringLiteral(", want ") + want.name()));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    // a disabled clip dims its picture, not its card (frame and labels stay)
    QQuickItem* pictureOff = namedItem(cards.at(1), QStringLiteral("clipCardPicture"));
    QQuickItem* pictureOn = namedItem(cards.at(0), QStringLiteral("clipCardPicture"));
    QVERIFY(pictureOff && pictureOn);
    QCOMPARE(pictureOff->opacity(), 0.3);
    QCOMPARE(pictureOn->opacity(), 1.0);
    for (QQuickItem* it = namedItem(cards.at(1), QStringLiteral("clipCardFrame")); it && it != strip; it = it->parentItem())
        QVERIFY2(it->opacity() == 1.0, "the disabled card itself is dimmed");
    // a long name elides in the middle (a camera file keeps its clip number)
    {
        const QString shortName = a->displayName();
        a->setDisplayName(QStringLiteral("Wreck of the Thistlegorm, second dive, the holds and the stern GX010042.MP4"));
        settle();
        QVERIFY2(name->property("elide").toInt() == Qt::ElideMiddle && name->property("truncated").toBool()
                     && name->mapToItem(meta, QPointF(name->width(), 0)).x() <= meta->width(),
                 qPrintable(QStringLiteral("long name: elide %1, truncated %2, ends at %3 of %4")
                                .arg(name->property("elide").toInt()).arg(name->property("truncated").toBool())
                                .arg(name->mapToItem(meta, QPointF(name->width(), 0)).x()).arg(meta->width())));
        a->setDisplayName(shortName);
        settle();
    }
    // hover: an inactive card's frame lights up dim, and goes back
    {
        const QPoint over = sceneCenter(cards.at(2)).toPoint();
        QTest::mouseMove(m_window, over - QPoint(3, 0));
        QTest::mouseMove(m_window, over);
        QTRY_COMPARE(hex(QQmlProperty::read(frameOff, QStringLiteral("border.color"))), hex(m_theme->property("dim")));
        QTest::mouseMove(m_window, QPoint(500, 5));
        QTRY_COMPARE(hex(QQmlProperty::read(frameOff, QStringLiteral("border.color"))), hex(m_theme->property("border")));
    }
    // the "+" card's tooltip says what it does, with and without a dive
    QQuickItem* addCard = glyph->parentItem();
    QCOMPARE(attached(addCard, QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Import videos"));
    // no dive: the "+" glyph is off, and the tooltip says why
    strip->setProperty("diveLoaded", false);
    settle();
    QCOMPARE(hex(glyph->property("color")), hex(m_theme->property("off")));
    QCOMPARE(attached(addCard, QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Import a dive log before adding videos."));
    strip->setProperty("diveLoaded", true);
    scene.reset();
    removeAllClips();
}

// What HEAD's strip does, unchanged by the restyle (checked on HEAD's file
// first): the "+" card emits addRequested with and without a dive; a left
// click activates a card, a right click opens its menu (and activates
// nothing); neither a card nor the "+" is a Tab stop and no key changes the
// active clip; the inline rename commits on Enter and on focus loss and
// drops the text on Escape.
void VideoChromeTest::clipStripKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    useProber(false);
    removeAllClips();
    VideoClip* a = addClip(QStringLiteral("GX010042.MP4"));
    VideoClip* b = addClip(QStringLiteral("GX010043.MP4"));
    VideoClip* c = addClip(QStringLiteral("GX010044.MP4"));
    QVERIFY(a && b && c);
    b->setEnabled(false);
    m_clips->setActiveIndex(0);
    QScopedPointer<QQuickItem> scene(createStripScene(1000));
    QVERIFY(scene);
    auto* strip = scene->property("strip").value<QQuickItem*>();
    QQuickItem* list = firstOfClass(strip, "QQuickListView");
    QVERIFY(strip && list);
    QList<QQuickItem*> cards = cardsOf(strip);
    QCOMPARE(cards.size(), 3);

    // the "+" card (the list's footer: after the last card) emits in both states
    auto* footer = list->property("footerItem").value<QQuickItem*>();
    QVERIFY(footer);
    QVERIFY(footer->mapToScene(QPointF(0, 0)).x() > cards.at(2)->mapToScene(QPointF(0, 0)).x());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(footer).toPoint());
    QCOMPARE(scene->property("adds").toInt(), 1);
    strip->setProperty("diveLoaded", false);
    settle();
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(footer).toPoint());
    QCOMPARE(scene->property("adds").toInt(), 2);
    strip->setProperty("diveLoaded", true);
    settle();

    // left click activates; right click opens the menu and activates nothing
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(cards.at(2)).toPoint());
    QCOMPARE(m_clips->activeIndex(), 2);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(cards.at(0)).toPoint());
    QCOMPARE(m_clips->activeIndex(), 0);
    QQuickItem* windowRoot = m_window->contentItem()->parentItem() ? m_window->contentItem()->parentItem() : m_window->contentItem();
    const auto menuEntries = [&] {
        QStringList entries;
        for (QQuickItem* it : descendants(windowRoot))
            if (it->inherits("QQuickMenuItem") && it->isVisible())
                entries << it->property("text").toString();
        return entries;
    };
    QTest::mouseClick(m_window, Qt::RightButton, Qt::NoModifier, sceneCenter(cards.at(1)).toPoint());
    QTRY_COMPARE(menuEntries().join(QStringLiteral(" | ")), QStringLiteral("Rename | Enable | Reveal in File Manager | Remove"));
    QCOMPARE(m_clips->activeIndex(), 0);
    QTest::keyClick(m_window, Qt::Key_Escape);
    QTRY_VERIFY(menuEntries().isEmpty());

    // keyboard: no Tab stop in the strip, no key changes the active clip
    auto* before = scene->property("before").value<QQuickItem*>();
    auto* after = scene->property("after").value<QQuickItem*>();
    before->forceActiveFocus();
    QTest::keyClick(m_window, Qt::Key_Tab);
    QVERIFY2(m_window->activeFocusItem() == after, "Tab from the field before the strip stopped inside it");
    list->forceActiveFocus();
    for (int key : { Qt::Key_Right, Qt::Key_Right, Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space, Qt::Key_Delete, Qt::Key_Left })
        QTest::keyClick(m_window, Qt::Key(key));
    QCOMPARE(m_clips->activeIndex(), 0);
    QCOMPARE(m_clips->count(), 3);

    // the inline rename (card 2, from its menu)
    QQuickItem* field = firstOfClass(cards.at(2), "QQuickTextField");
    QVERIFY(field);
    const auto startRename = [&] {
        QTest::mouseClick(m_window, Qt::RightButton, Qt::NoModifier, sceneCenter(cards.at(2)).toPoint());
        QQuickItem* rename = nullptr;
        QTRY_VERIFY((rename = [&]() -> QQuickItem* {
            for (QQuickItem* it : descendants(windowRoot))
                if (it->inherits("QQuickMenuItem") && it->isVisible() && it->property("text").toString() == QLatin1String("Rename"))
                    return it;
            return nullptr;
        }()) != nullptr);
        QTRY_VERIFY(rename->property("opacity").toDouble() == 1.0); // the menu's enter transition
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(rename).toPoint());
        QTRY_VERIFY(field->isVisible() && field->hasActiveFocus());
        QTRY_VERIFY(menuEntries().isEmpty());
    };
    const QString original = c->displayName();
    startRename();
    QCOMPARE(field->property("text").toString(), original);
    typeText(m_window, QStringLiteral("Wreck one"));
    QCOMPARE(c->displayName(), original); // typing commits nothing
    QTest::keyClick(m_window, Qt::Key_Return);
    QCOMPARE(c->displayName(), QStringLiteral("Wreck one"));
    QVERIFY(!field->isVisible());
    startRename();
    typeText(m_window, QStringLiteral("Wreck two"));
    after->forceActiveFocus();
    settle();
    QCOMPARE(c->displayName(), QStringLiteral("Wreck two"));
    QVERIFY(!field->isVisible());
    startRename();
    typeText(m_window, QStringLiteral("dropped"));
    QTest::keyClick(m_window, Qt::Key_Escape);
    settle();
    QCOMPARE(c->displayName(), QStringLiteral("Wreck two"));
    QVERIFY(!field->isVisible());
    after->forceActiveFocus();
    settle();
    QCOMPARE(c->displayName(), QStringLiteral("Wreck two"));

    // the menu acts on ITS card's clip, not on the active one (card 0)
    const auto trigger = [&](int card, const QString& entry) {
        QTest::mouseClick(m_window, Qt::RightButton, Qt::NoModifier, sceneCenter(cards.at(card)).toPoint());
        QQuickItem* item = nullptr;
        QTRY_VERIFY((item = [&]() -> QQuickItem* {
            for (QQuickItem* it : descendants(windowRoot))
                if (it->inherits("QQuickMenuItem") && it->isVisible() && it->property("text").toString() == entry)
                    return it;
            return nullptr;
        }()) != nullptr);
        QTRY_VERIFY(item->property("opacity").toDouble() == 1.0); // the menu's enter transition
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(item).toPoint());
        QTRY_VERIFY(menuEntries().isEmpty());
        settle();
    };
    QCOMPARE(m_clips->activeIndex(), 0);
    trigger(1, QStringLiteral("Enable")); // b was disabled: the entry toggles it
    QVERIFY2(b->enabled() && a->enabled(), "Enable from card 1's menu did not enable clip b");
    trigger(1, QStringLiteral("Disable"));
    QVERIFY2(!b->enabled() && a->enabled(), "Disable from card 1's menu did not disable clip b");
    const QString pathA = a->path(), pathB = b->path(), pathC = c->path();
    trigger(2, QStringLiteral("Remove"));
    QVERIFY2(m_clips->count() == 2 && m_clips->indexOfPath(pathC) < 0 && m_clips->indexOfPath(pathA) >= 0 && m_clips->indexOfPath(pathB) >= 0,
             qPrintable(QStringLiteral("Remove from card 2's menu: %1 clips; a %2, b %3, c %4").arg(m_clips->count())
                            .arg(m_clips->indexOfPath(pathA)).arg(m_clips->indexOfPath(pathB)).arg(m_clips->indexOfPath(pathC))));
    scene.reset();
    removeAllClips();
}

// The states a card shows (visual.md 6(b)): probing, failed, synced, and
// failed AND synced, each a badge with its tooltip; the "disabled" tag on
// the veil; and at the reduced card height of an overflowing strip (the
// scroll-bar lane) band and badges still fit the card.
void VideoChromeTest::clipStripShowsEveryClipState()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(true);
    removeAllClips();
    VideoClip* a = addClip(QStringLiteral("GX010042.MP4"));
    VideoClip* b = addClip(QStringLiteral("GX010043.MP4"));
    VideoClip* c = addClip(QStringLiteral("broken.MP4"));
    QVERIFY(a && b && c);
    a->setSyncSource(VideoClip::Manual);
    b->setEnabled(false);
    b->setSyncSource(VideoClip::Timecode);
    m_clips->setActiveIndex(0);
    QScopedPointer<QQuickItem> scene(createStripScene(1000));
    QVERIFY(scene);
    auto* strip = scene->property("strip").value<QQuickItem*>();
    QList<QQuickItem*> cards = cardsOf(strip);
    QCOMPARE(cards.size(), 3);
    const auto badge = [](QQuickItem* card, const char* name) { return namedItem(card, QLatin1String(name)); };
    QVERIFY2(badge(cards.at(0), "clipBadgeSynced") && badge(cards.at(0), "clipBadgeFailed") && badge(cards.at(0), "clipBadgeProbing")
                 && badge(cards.at(0), "clipDisabledTag"),
             "a card has no clipBadgeSynced / clipBadgeFailed / clipBadgeProbing / clipDisabledTag");
    const auto shown = [&](int i) {
        QStringList out;
        for (const char* n : { "clipBadgeProbing", "clipBadgeFailed", "clipBadgeSynced", "clipDisabledTag" })
            if (badge(cards.at(i), n)->isVisible())
                out << QLatin1String(n);
        return out.join(QLatin1Char(' '));
    };
    QCOMPARE(shown(0), QStringLiteral("clipBadgeSynced"));
    QCOMPARE(shown(1), QStringLiteral("clipBadgeSynced clipDisabledTag"));
    QCOMPARE(shown(2), QStringLiteral("clipBadgeFailed"));
    c->setSyncSource(VideoClip::Restored); // failed AND synced: both badges
    settle();
    QCOMPARE(shown(2), QStringLiteral("clipBadgeFailed clipBadgeSynced"));
    a->setProbeState(VideoClip::Probing);
    settle();
    QCOMPARE(shown(0), QStringLiteral("clipBadgeProbing clipBadgeSynced"));
    a->setProbeState(VideoClip::Probed);
    settle();
    // the tooltips: their texts, and a hover shows them (the card's own
    // MouseArea lies under the badges)
    QCOMPARE(attached(badge(cards.at(0), "clipBadgeSynced"), QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Synced manually"));
    QCOMPARE(attached(badge(cards.at(1), "clipBadgeSynced"), QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Synced from embedded timecode"));
    QCOMPARE(attached(badge(cards.at(2), "clipBadgeSynced"), QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Sync restored from last session"));
    QCOMPARE(attached(badge(cards.at(2), "clipBadgeFailed"), QStringLiteral("ToolTip.text")).toString(), QStringLiteral("not a video"));
    a->setSyncSource(VideoClip::CameraProfile); // the fourth source
    settle();
    QCOMPARE(attached(badge(cards.at(0), "clipBadgeSynced"), QStringLiteral("ToolTip.text")).toString(), QStringLiteral("Synced from camera profile"));
    a->setSyncSource(VideoClip::Manual);
    settle();
    for (QQuickItem* it : { badge(cards.at(2), "clipBadgeFailed"), badge(cards.at(0), "clipBadgeSynced") }) {
        const QPoint p = sceneCenter(it).toPoint();
        QTest::mouseMove(m_window, p - QPoint(2, 0));
        QTest::mouseMove(m_window, p);
        QTRY_VERIFY2(attached(it, QStringLiteral("ToolTip.visible")).toBool(), qPrintable(it->objectName() + QStringLiteral(": no tooltip on hover")));
        QTest::mouseMove(m_window, QPoint(500, 5));
        QTRY_VERIFY(!attached(it, QStringLiteral("ToolTip.visible")).toBool());
    }
    // the badges take no click: a click on one still activates its card
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(badge(cards.at(2), "clipBadgeFailed")).toPoint());
    QCOMPARE(m_clips->activeIndex(), 2);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(badge(cards.at(0), "clipBadgeSynced")).toPoint());
    QCOMPARE(m_clips->activeIndex(), 0);
    // the "disabled" tag: dim text on the veil, not italic
    QQuickItem* tag = badge(cards.at(1), "clipDisabledTag");
    QCOMPARE(hex(tag->property("color")), hex(m_theme->property("veil")));
    QQuickItem* tagText = firstOfClass(tag, "QQuickText");
    QVERIFY(tagText);
    QCOMPARE(tagText->property("text").toString(), QStringLiteral("disabled"));
    QCOMPARE(hex(tagText->property("color")), hex(m_theme->property("dim")));
    QVERIFY(!tagText->property("font").value<QFont>().italic());
    // an overflowing strip: the scroll-bar lane takes its height from the
    // cards; band and badges still fit
    for (int i = 0; i < 5; ++i)
        QVERIFY(addClip(QStringLiteral("GX01005%1.MP4").arg(i)));
    // The list lays the new clips out BEFORE the strip is resized. A width
    // change in the same turn as inserts not yet laid out makes the
    // ListView re-lay out inside scrollLane's own change, which Qt reports
    // as "Binding loop detected for property scrollLane" (seen under CPU
    // load; HEAD has the same three bindings). The app cannot produce that
    // coincidence, and it is not what this part is about.
    QQuickItem* list = firstOfClass(strip, "QQuickListView");
    QVERIFY(list);
    QTRY_COMPARE(list->property("count").toInt(), 8);
    QTRY_VERIFY(list->property("scrollLane").toReal() > 0); // eight cards overflow 1000 px already
    settle();
    strip->setWidth(600);
    settle();
    cards = cardsOf(strip);
    QVERIFY(list->property("scrollLane").toReal() > 0);
    QQuickItem* card = cards.at(0);
    QVERIFY2(card->height() < 79, qPrintable(QString::number(card->height())));
    QQuickItem* band = namedItem(card, QStringLiteral("clipCardMeta"));
    QQuickItem* synced = badge(card, "clipBadgeSynced");
    const QRectF bandRect = band->mapRectToItem(card, QRectF(0, 0, band->width(), band->height()));
    const QRectF badgeRect = synced->mapRectToItem(card, QRectF(0, 0, synced->width(), synced->height()));
    QVERIFY2(band->isVisible() && synced->isVisible() && bandRect.bottom() <= card->height() && badgeRect.top() >= 0
                 && badgeRect.bottom() <= bandRect.top(),
             qPrintable(QStringLiteral("card %1 high: band %2..%3, badge %4..%5").arg(card->height()).arg(bandRect.top())
                            .arg(bandRect.bottom()).arg(badgeRect.top()).arg(badgeRect.bottom())));
    scene.reset();
    removeAllClips();
}

// The empty strip's hint (both wordings) wraps beside the "+" card and stays
// inside a 400 px strip (the stage's minimum width).
void VideoChromeTest::clipStripHintStaysInTheStrip()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    removeAllClips();
    QScopedPointer<QQuickItem> scene(createStripScene(400));
    QVERIFY(scene);
    auto* strip = scene->property("strip").value<QQuickItem*>();
    QQuickItem* list = firstOfClass(strip, "QQuickListView");
    auto* footer = list->property("footerItem").value<QQuickItem*>();
    // found by its text: HEAD's hint is a Label centred in the list
    QQuickItem* hint = nullptr;
    for (QQuickItem* it : descendants(strip))
        if (it->property("text").toString().startsWith(QLatin1String("No videos imported")))
            hint = it;
    QVERIFY2(hint, "no hint in the empty strip");
    for (bool dive : { true, false }) {
        strip->setProperty("diveLoaded", dive);
        settle();
        const QString text = hint->property("text").toString();
        QCOMPARE(text, dive ? QStringLiteral("No videos imported — click + or drop video files anywhere in the window.")
                            : QStringLiteral("Import a dive log first — videos are attached to a dive."));
        const QRectF r = hint->mapRectToItem(strip, QRectF(0, 0, hint->width(), hint->height()));
        const QRectF plus = footer->mapRectToItem(strip, QRectF(0, 0, footer->width(), footer->height()));
        const qreal paintedRight = r.left() + hint->property("contentWidth").toReal();
        QVERIFY2(hint->isVisible() && r.left() >= plus.right() && paintedRight <= strip->width() && r.top() >= 0
                     && r.top() + hint->property("contentHeight").toReal() <= strip->height(),
                 qPrintable(QStringLiteral("%1: hint at %2,%3 painted %4 x %5 in a %6 x %7 strip, \"+\" ends at %8")
                                .arg(dive).arg(r.left()).arg(r.top()).arg(hint->property("contentWidth").toReal())
                                .arg(hint->property("contentHeight").toReal()).arg(strip->width()).arg(strip->height()).arg(plus.right())));
        QCOMPARE(hex(hint->property("color")), hex(m_theme->property("dim")));
    }
    strip->setProperty("diveLoaded", true);
}

// A click on a card switches the clip every Video Inspector field edits.
// The card is a bare MouseArea, so the click must take the keyboard focus
// FIRST: a half-typed field then commits, as on Tab, to the clip it was
// typed for — and not, at its next focus loss, to the clip that became
// active. Two fields stand for the inspector's: the real PercentField.qml
// showing the SAME value whatever clip is active (the case in which nothing
// re-displays on the switch; placements are equal after a template load)
// and a TextField that commits on editingFinished, as "Dive time at this
// frame" does. Each commit is logged with the clip that was active then.
void VideoChromeTest::cardClickCommitsAHalfTypedFieldToItsClip()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    useProber(false);
    removeAllClips();
    QVERIFY(addClip(QStringLiteral("GX010051.MP4")) && addClip(QStringLiteral("GX010052.MP4")));
    m_clips->setActiveIndex(0);
    QScopedPointer<QQuickItem> scene(createScene(
        "import QtQuick\nimport QtQuick.Controls\n"
        "Item {\n"
        "    id: scene\n"
        "    width: 900; height: 220\n"
        "    property alias strip: strip\n"
        "    property alias percent: percent\n"
        "    property alias plain: plain\n"
        "    property string log: \"\"\n"
        "    ClipStrip { id: strip; x: 0; y: 0; width: parent.width }\n"
        "    PercentField {\n"
        "        id: percent; x: 0; y: 130; width: 100\n"
        "        modelValue: 10\n"
        "        onCommitted: function(value) { scene.log += clipList.activeIndex + \":\" + value + \";\" }\n"
        "    }\n"
        "    TextField {\n"
        "        id: plain; x: 200; y: 130; width: 100\n"
        "        onEditingFinished: scene.log += clipList.activeIndex + \":\" + text + \";\"\n"
        "    }\n"
        "}\n",
        QStringLiteral("video_chrome_test_switch_scene.qml"), videoContext()));
    QVERIFY(scene);
    auto* strip = scene->property("strip").value<QQuickItem*>();
    auto* percent = scene->property("percent").value<QQuickItem*>();
    auto* plain = scene->property("plain").value<QQuickItem*>();
    QVERIFY(strip && percent && plain);
    const QList<QQuickItem*> cards = cardsOf(strip);
    QCOMPARE(cards.size(), 2);

    // "70" typed for clip 0, no Enter; then a click on the other card
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(percent).toPoint());
    QTRY_VERIFY(percent->hasActiveFocus());
    QVERIFY(QMetaObject::invokeMethod(percent, "selectAll"));
    typeText(m_window, QStringLiteral("70"));
    QCOMPARE(scene->property("log").toString(), QString()); // typing commits nothing
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(cards.at(1)).toPoint());
    QCOMPARE(m_clips->activeIndex(), 1);
    QVERIFY2(!percent->hasActiveFocus(), "the field kept the keyboard focus through the clip switch");
    QCOMPARE(scene->property("log").toString(), QStringLiteral("0:70;"));

    // the same with a field that commits on editingFinished, back to card 0
    scene->setProperty("log", QString());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(plain).toPoint());
    QTRY_VERIFY(plain->hasActiveFocus());
    typeText(m_window, QStringLiteral("12:15"));
    QCOMPARE(scene->property("log").toString(), QString());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(cards.at(0)).toPoint());
    QCOMPARE(m_clips->activeIndex(), 0);
    QVERIFY2(!plain->hasActiveFocus(), "the field kept the keyboard focus through the clip switch");
    QCOMPARE(scene->property("log").toString(), QStringLiteral("1:12:15;"));

    // a click on the card that is active already commits too, and switches nothing
    scene->setProperty("log", QString());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(percent).toPoint());
    QTRY_VERIFY(percent->hasActiveFocus());
    QVERIFY(QMetaObject::invokeMethod(percent, "selectAll"));
    typeText(m_window, QStringLiteral("35"));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(cards.at(0)).toPoint());
    QCOMPARE(m_clips->activeIndex(), 0);
    QCOMPARE(scene->property("log").toString(), QStringLiteral("0:35;"));

    scene.reset();
    removeAllClips();
}

// ── the player (VideoSyncPlayer.qml, on the stand-in QtMultimedia) ──────

// Calls C4, C5, C7: the viewer's ground is the canvas and the black frame
// is the picture's own rect (none without a source); without a source the
// EmptyState says so (title + hint, no button); the transport bar is 50 px
// of panel under a border rule, its time code in the number face with the
// total dim, Play / Pause carry their icons; at the stage's 400 px minimum
// the row fits its bar in every look, playing or not.
void VideoChromeTest::videoPlayerChromeFollowsTheTheme()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(false);
    removeAllClips();
    QScopedPointer<QQuickItem> player(createPlayerScene(900));
    QVERIFY(player);
    QQuickItem* output = nullptr;
    for (QQuickItem* it : descendants(player.data()))
        if (it->property("contentRect").isValid() && it->property("videoSink").isValid())
            output = it;
    QVERIFY(output);
    QQuickItem* surface = output->parentItem();
    QQuickItem* slider = firstOfClass(player.data(), "QQuickSlider");
    QVERIFY(slider);
    QQuickItem* bar = slider->parentItem()->parentItem(); // RowLayout -> the bar
    QQuickItem* play = withText(player.data(), "QQuickButton", QStringLiteral("Play"));
    QVERIFY(play);
    QQuickItem* frame = namedItem(player.data(), QStringLiteral("videoFrame"));
    QQuickItem* position = namedItem(player.data(), QStringLiteral("transportPosition"));
    QQuickItem* total = namedItem(player.data(), QStringLiteral("transportTotal"));
    QQuickItem* emptyCard = namedItem(player.data(), QStringLiteral("emptyCard"));
    QVERIFY2(hex(surface->property("color")) == hex(m_theme->property("canvas")),
             qPrintable(QStringLiteral("viewer ground ") + hex(surface->property("color"))));
    QVERIFY2(frame && position && total && emptyCard,
             "no videoFrame / transportPosition / transportTotal / EmptyState card in the player");
    QQuickItem* emptyState = emptyCard->parentItem();
    QObject* media = nullptr;
    for (QObject* o : player->children())
        if (o->property("playbackState").isValid() && !qobject_cast<QQuickItem*>(o))
            media = o;
    QVERIFY(media);
    // the frame lies UNDER the picture (C4: declared before videoOut, no z
    // above it): the picture and the overlays paint over it
    {
        const QList<QQuickItem*> layers = surface->childItems();
        QVERIFY2(frame->parentItem() == surface && layers.indexOf(frame) < layers.indexOf(output) && frame->z() <= output->z(),
                 qPrintable(QStringLiteral("black frame at layer %1 (z %2), the picture at %3 (z %4)")
                                .arg(layers.indexOf(frame)).arg(frame->z()).arg(layers.indexOf(output)).arg(output->z())));
    }

    // no source: no frame, the EmptyState with C5's two strings and no button
    QVERIFY(!frame->isVisible());
    QVERIFY(emptyState->isVisible());
    QCOMPARE(namedItem(emptyState, QStringLiteral("emptyTitle"))->property("text").toString(), QStringLiteral("No Video Loaded"));
    QCOMPARE(namedItem(emptyState, QStringLiteral("emptyHint"))->property("text").toString(), QStringLiteral("Import a video using the Import menu."));
    QVERIFY(!namedItem(emptyState, QStringLiteral("emptyAction"))->isVisible());
    QVERIFY(!namedItem(emptyState, QStringLiteral("emptyRecentCaption"))->isVisible());

    // a clip, letterboxed: the frame follows the picture's rect; outside it the canvas
    VideoClip* clip = addClip(QStringLiteral("GX010042.MP4"));
    QVERIFY(clip);
    settle();
    QVERIFY(!emptyState->isVisible());
    QVERIFY(frame->isVisible());
    const QRectF picture(0, 60, surface->width(), surface->height() - 120);
    output->setProperty("contentRect", picture);
    settle();
    QCOMPARE(QRectF(frame->x(), frame->y(), frame->width(), frame->height()), picture);

    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
        const auto token = [this](const char* n) { return hex(m_theme->property(n)); };
        QVERIFY2(hex(surface->property("color")) == token("canvas"), qPrintable(tag + QStringLiteral("viewer ") + hex(surface->property("color"))));
        QVERIFY2(hex(bar->property("color")) == token("panel"), qPrintable(tag + QStringLiteral("transport ") + hex(bar->property("color"))));
        QCOMPARE(bar->height(), 50.0);
        const QFont face = position->property("font").value<QFont>();
        QVERIFY2(face.family() == m_theme->property("numFamily").toString() && face.pixelSize() == m_theme->property("numPx").toInt()
                     && total->property("font").value<QFont>() == face,
                 qPrintable(tag + QStringLiteral("time code ") + face.family() + QLatin1Char(' ') + QString::number(face.pixelSize())));
        QVERIFY2(hex(position->property("color")) == token("text") && hex(total->property("color")) == token("dim"),
                 qPrintable(tag + QStringLiteral("time code colours ") + hex(position->property("color")) + QLatin1Char(' ')
                            + hex(total->property("color"))));
        const QImage shot = m_window->grabWindow();
        QVERIFY2(hexAt(shot, bar, QPointF(bar->width() / 2, 0.5)) == token("border"),
                 qPrintable(tag + QStringLiteral("transport's top row ") + hexAt(shot, bar, QPointF(bar->width() / 2, 0.5))));
        QVERIFY2(hexAt(shot, surface, QPointF(surface->width() * 0.9, 30)) == token("canvas"),
                 qPrintable(tag + QStringLiteral("letterbox bar ") + hexAt(shot, surface, QPointF(surface->width() * 0.9, 30))));
        QVERIFY2(hexAt(shot, surface, QPointF(surface->width() * 0.9, 90)) == QLatin1String("#000000"),
                 qPrintable(tag + QStringLiteral("frame ") + hexAt(shot, surface, QPointF(surface->width() * 0.9, 90))));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    media->setProperty("duration", 600000); // the player's duration (the stand-in's)
    QCOMPARE(position->property("text").toString(), QStringLiteral("0:00"));
    QCOMPARE(total->property("text").toString(), QStringLiteral(" / 10:00"));
    QCOMPARE(QQmlProperty::read(play, QStringLiteral("icon.name")).toString(), QStringLiteral("play"));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(play).toPoint());
    settle();
    QCOMPARE(play->property("text").toString(), QStringLiteral("Pause"));
    QCOMPARE(QQmlProperty::read(play, QStringLiteral("icon.name")).toString(), QStringLiteral("pause"));
    QMetaObject::invokeMethod(player.data(), "pause");
    settle();

    // the stage's minimum width: the row fits its bar, playing or not, in
    // every look — where HEAD's row fits: "0:00 / 10:00" (HEAD: 392 of 400 px,
    // the slider 6 px wide). With three-digit minutes ("102:14 / 105:32")
    // HEAD's row did not fit either (409 px): not asserted.
    // What is left for the slider there is a few pixels and depends on the
    // platform's text metrics (Linux: some; Windows, "Pause" showing: 0.0),
    // so the check is that nothing is pushed out of the bar, not that the
    // slider keeps a width. Every look is measured before the verdict, so
    // one run reports them all.
    player->setWidth(400);
    QQuickItem* row = slider->parentItem();
    const auto rowWidths = [&] {
        QStringList w;
        for (QQuickItem* child : row->childItems())
            w << QString::number(child->implicitWidth(), 'f', 1);
        return w.join(QLatin1Char(' '));
    };
    const auto rowRight = [&] {
        qreal right = 0;
        for (QQuickItem* child : row->childItems())
            if (child->isVisible())
                right = qMax(right, child->mapToItem(bar, QPointF(child->width(), 0)).x());
        return right;
    };
    QStringList overflows;
    for (bool playing : { false, true }) {
        if (playing)
            QMetaObject::invokeMethod(media, "play");
        for (const LookStep& step : kLookSteps) {
            setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
            if (rowRight() > bar->width() || slider->width() < 0)
                overflows << QStringLiteral("%1-%2%3: the transport row ends at %4 in a %5 px bar (slider %6; implicit widths %7)")
                                 .arg(QLatin1String(step.look), QLatin1String(step.scheme), playing ? QStringLiteral(", playing") : QString())
                                 .arg(rowRight()).arg(bar->width()).arg(slider->width()).arg(rowWidths());
        }
    }
    QVERIFY2(overflows.isEmpty(), qPrintable(overflows.join(QStringLiteral("\n"))));

    // Pass E3: three-digit minutes ("999:59 / 999:59", the longest the time
    // code shows), "Pause" showing, every look, at widths from the stage's
    // minimum up: every shown part of the row lies inside the bar, none
    // over its neighbour, and the seek slider keeps a usable length
    // (kSliderMin, in px: a length, not a text metric). Relations only, so
    // the same check holds on another platform's text metrics. At a normal
    // width nothing gives way, and what gave way comes back when the bar
    // widens again.
    const qreal kSliderMin = 60;
    media->setProperty("duration", 59999000);
    media->setProperty("position", 59999000);
    QMetaObject::invokeMethod(media, "play");
    settle();
    QCOMPARE(position->property("text").toString(), QStringLiteral("999:59"));
    QCOMPARE(total->property("text").toString(), QStringLiteral(" / 999:59"));
    player->setWidth(900);
    settle();
    const int fullDisplay = play->property("display").toInt(); // the label beside the icon
    const auto rowProblem = [&](const QString& tag) {
        QList<QQuickItem*> parts;
        for (QQuickItem* child : row->childItems())
            if (child->isVisible() && child->width() > 0)
                parts << child;
        if (total->isVisible())
            parts << total; // inside the time code's Row: its own box too
        QStringList problems;
        for (QQuickItem* p : parts) {
            const QRectF r = p->mapRectToItem(bar, QRectF(0, 0, p->width(), p->height()));
            if (r.left() < -0.5 || r.right() > bar->width() + 0.5)
                problems << QStringLiteral("%1 spans %2..%3").arg(QString::fromLatin1(p->metaObject()->className()))
                                .arg(r.left()).arg(r.right());
        }
        for (int i = 0; i + 1 < row->childItems().size(); ++i) {
            QQuickItem* a = row->childItems().at(i);
            QQuickItem* b = row->childItems().at(i + 1);
            if (a->isVisible() && b->isVisible() && a->x() + a->width() > b->x() + 0.5)
                problems << QStringLiteral("part %1 ends at %2, over part %3 at %4").arg(i).arg(a->x() + a->width()).arg(i + 1).arg(b->x());
        }
        if (slider->width() < kSliderMin)
            problems << QStringLiteral("seek slider %1 px").arg(slider->width());
        // a label that gave way leaves the button's name in its tooltip
        if (play->property("display").toInt() != fullDisplay
                && attached(play, QStringLiteral("ToolTip.text")).toString() != QLatin1String("Pause"))
            problems << QStringLiteral("the icon-only Pause button has no tooltip name");
        return problems.isEmpty() ? QString()
                                  : tag + QStringLiteral(": ") + problems.join(QStringLiteral("; "))
                                        + QStringLiteral(" (bar %1, implicit widths %2)").arg(bar->width()).arg(rowWidths());
    };
    QStringList problems;
    // STEADY: a part that shows at one width shows at every wider one (the
    // step to tighter margins under 520 px once made " / total" show at
    // 519, hide at 520 and come back a pixel or two later: it blinked
    // while the splitter was dragged across). Every pixel around that
    // step, and the coarse widths.
    QList<int> widths { 400, 430, 460, 490 };
    for (int w = 514; w <= 528; ++w)
        widths << w;
    widths << 560 << 620 << 700 << 900;
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        int totalSince = -1;
        int labelSince = -1;
        for (int w : std::as_const(widths)) {
            player->setWidth(w);
            settle();
            const QString tag = QStringLiteral("%1-%2 at %3").arg(QLatin1String(step.look), QLatin1String(step.scheme)).arg(w);
            const QString p = rowProblem(tag);
            if (!p.isEmpty())
                problems << p;
            const bool labelShown = play->property("display").toInt() == fullDisplay;
            if (total->isVisible() && totalSince < 0)
                totalSince = w;
            if (labelShown && labelSince < 0)
                labelSince = w;
            if (!total->isVisible() && totalSince >= 0)
                problems << tag + QStringLiteral(": the total is hidden, but it showed at %1 px").arg(totalSince);
            if (!labelShown && labelSince >= 0)
                problems << tag + QStringLiteral(": the Pause label is hidden, but it showed at %1 px").arg(labelSince);
        }
        // a normal width: nothing gave way
        if (!total->isVisible() || play->property("display").toInt() != fullDisplay || !position->isVisible())
            problems << QStringLiteral("%1-%2 at 900: a part of the time code is hidden").arg(QLatin1String(step.look), QLatin1String(step.scheme));
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("\n"))));
    // STEADY through a clip switch too: while the player loads a source its
    // total reads 0 ("0:00", narrower), and what had given way must not
    // pop back for that moment — the row is laid out for the CLIP's
    // duration (known from its probe), not for the player's of the moment.
    {
        setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
        QObject* activeClip = player->property("videoClip").value<QObject*>();
        QVERIFY(activeClip);
        const double clipSeconds = activeClip->property("durationSeconds").toDouble();
        QVERIFY(QMetaObject::invokeMethod(activeClip, "setDurationSeconds", Q_ARG(double, 59999.0)));
        player->setWidth(400);
        settle();
        QVERIFY2(!total->isVisible() && play->property("display").toInt() != fullDisplay,
                 "at 400 px a 999:59 clip still shows its total or its Pause label: the check proves nothing");
        media->setProperty("mediaStatus", 1); // LoadingMedia
        settle();
        const bool steady = !total->isVisible() && play->property("display").toInt() != fullDisplay;
        const QString loadingProblem = rowProblem(QStringLiteral("while the source loads, at 400"));
        media->setProperty("mediaStatus", 2); // LoadedMedia
        settle();
        QMetaObject::invokeMethod(activeClip, "setDurationSeconds", Q_ARG(double, clipSeconds));
        QVERIFY2(steady, "what had given way came back while the player was loading its source");
        QVERIFY2(loadingProblem.isEmpty(), qPrintable(loadingProblem));
    }
    QMetaObject::invokeMethod(media, "stop");
    media->setProperty("position", 0);
    media->setProperty("duration", 600000);
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    player.reset();
    removeAllClips();
    resetGrade();
}

// What HEAD's player does, unchanged by the restyle (checked on HEAD's file
// first): everything off without a clip; with one, the two check boxes
// write the clip's overlay visibility AND follow it when it changes from
// elsewhere — also after a click wrote `checked` (the Binding contract,
// sites.md 7c); Play / Pause drive the player; an offset edit moves the
// cursor.
void VideoChromeTest::videoPlayerKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(false);
    removeAllClips();
    QScopedPointer<QQuickItem> player(createPlayerScene(900));
    QVERIFY(player);
    QQuickItem* play = withText(player.data(), "QQuickButton", QStringLiteral("Play"));
    QQuickItem* slider = firstOfClass(player.data(), "QQuickSlider");
    QQuickItem* dcBox = withText(player.data(), "QQuickCheckBox", QStringLiteral("Dive Computer"));
    QQuickItem* dpBox = withText(player.data(), "QQuickCheckBox", QStringLiteral("Profile"));
    QVERIFY(play && slider && dcBox && dpBox);
    QVERIFY(!play->isEnabled() && !slider->isEnabled() && !dcBox->isEnabled() && !dpBox->isEnabled());

    VideoClip* clip = addClip(QStringLiteral("GX010042.MP4"));
    QVERIFY(clip);
    settle();
    QList<QQuickItem*> overlays;
    for (QQuickItem* it : descendants(player.data()))
        if (it->property("normalizedRect").isValid() && it->property("imageSourceBase").isValid())
            overlays << it;
    QCOMPARE(overlays.size(), 2);
    QQuickItem* dc = overlays.at(0)->property("imageSourceBase").toString().contains(QLatin1String("overlay")) ? overlays.at(0) : overlays.at(1);
    QVERIFY(play->isEnabled() && dcBox->isEnabled() && dpBox->isEnabled());
    QVERIFY(dcBox->property("checked").toBool() && dc->isVisible() && dc->property("editable").toBool());
    // a clip whose probe is in flight: a source, but its layout is not
    // editable yet (overlayLayoutEditable) — both boxes and the overlays off
    clip->setProbeState(VideoClip::Probing);
    settle();
    QVERIFY2(!dcBox->isEnabled() && !dpBox->isEnabled() && !dc->property("editable").toBool(),
             "the overlay boxes / items are editable while the clip's probe is in flight (gate: overlayLayoutEditable)");
    clip->setProbeState(VideoClip::Probed);
    settle();
    QVERIFY(dcBox->isEnabled() && dpBox->isEnabled() && dc->property("editable").toBool());
    const auto dcStored = [&] {
        return clip->overlayLayoutMap().value(QStringLiteral("diveComputer")).toMap().value(QStringLiteral("visible")).toBool();
    };
    // a click writes the clip's layout
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(dcBox).toPoint());
    settle();
    QVERIFY(!dcStored());
    QVERIFY(!dc->isVisible());
    QVERIFY(!dcBox->property("checked").toBool());
    // ...and the box still follows a change from elsewhere after that click
    QVariantMap layout = clip->overlayLayoutMap();
    QVariantMap dcMap = layout.value(QStringLiteral("diveComputer")).toMap();
    dcMap.insert(QStringLiteral("visible"), true);
    layout.insert(QStringLiteral("diveComputer"), dcMap);
    clip->setOverlayLayoutMap(layout);
    settle();
    QVERIFY2(dcBox->property("checked").toBool() && dc->isVisible(), "the Dive Computer box no longer follows the clip");
    dcMap.insert(QStringLiteral("visible"), false);
    layout.insert(QStringLiteral("diveComputer"), dcMap);
    clip->setOverlayLayoutMap(layout);
    settle();
    QVERIFY(!dcBox->property("checked").toBool() && !dc->isVisible());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(dcBox).toPoint());
    settle();
    QVERIFY(dcStored() && dc->isVisible());
    // the Profile box the same way, once
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(dpBox).toPoint());
    settle();
    QVERIFY(!clip->overlayLayoutMap().value(QStringLiteral("diveProfile")).toMap().value(QStringLiteral("visible")).toBool());
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(dpBox).toPoint());
    settle();
    QVERIFY(clip->overlayLayoutMap().value(QStringLiteral("diveProfile")).toMap().value(QStringLiteral("visible")).toBool());

    // ...and the channel that makes it so stays a Binding element on each box
    // (sites.md 7c): under our style a plain `checked:` binding would also
    // survive the click above, so the runtime check alone cannot tell them
    // apart — a style whose click assigns `checked` from JS could.
    {
        bool ok = false;
        const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/VideoSyncPlayer.qml"), &ok);
        QVERIFY(ok);
        for (const auto& [box, overlay] : { std::pair<const char*, const char*>("dcVisibleBox", "diveComputerOverlay"),
                                            std::pair<const char*, const char*>("profileVisibleBox", "diveProfileOverlay") }) {
            const QRegularExpression binding(QStringLiteral("Binding\\s*\\{\\s*target:\\s*%1\\s+property:\\s*\"checked\"\\s+"
                                                            "value:\\s*%2\\.placementVisible\\s*\\}")
                                                 .arg(QLatin1String(box), QLatin1String(overlay)));
            QVERIFY2(code.count(binding) == 1, qPrintable(QStringLiteral("no Binding on %1.checked").arg(QLatin1String(box))));
        }
        QVERIFY2(!code.contains(QRegularExpression(QStringLiteral("(^|[\\s;{])checked\\s*:"))),
                 "a box's `checked` is bound directly (keep the Binding elements)");
    }

    // Play / Pause
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(play).toPoint());
    settle();
    QVERIFY(player->property("playing").toBool());
    QCOMPARE(play->property("text").toString(), QStringLiteral("Pause"));
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(play).toPoint());
    settle();
    QVERIFY(!player->property("playing").toBool());
    QCOMPARE(play->property("text").toString(), QStringLiteral("Play"));
    // the cursor follows an offset edit (tab active, a clip, a dive)
    QSignalSpy cursor(player.data(), SIGNAL(cursorTimeRequested(double)));
    player->setProperty("videoOffset", 100.0);
    QCOMPARE(cursor.count(), 1);
    QCOMPARE(cursor.constFirst().constFirst().toDouble(), 100.0);
    player.reset();
    removeAllClips();
    resetGrade();
}

// Pass E1: the two overlay pictures are asked for again when the dive
// changes. Their URL is built from the dive time and the refresh tick only;
// at start-up, with no dive, the providers answer a black placeholder for
// it, and a dive import followed by a clip import (dive time 0 again) left
// that URL — and so the placeholder — in place until the first play. The
// new request must come AFTER the change (Qt.callLater: main.cpp hands the
// providers the dive in a C++ slot, which runs after QML's handlers).
// Covered: no dive -> a dive, a clip imported before or after it, and a
// dive switch with a clip active.
void VideoChromeTest::overlaysReloadWhenTheDiveChanges()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(false);
    removeAllClips();
    DiveData second; // declared before the guard: it outlives the restore
    for (int t = 0; t <= 1200; t += 10)
        second.addDataPoint(DiveDataPoint(t, 12.0, 16.0, 40.0, 0.0, 21.0, 0.0));
    m_mainWindow.setDive(nullptr);
    const auto restoreDive = qScopeGuard([this] { m_mainWindow.setDive(m_dive); settle(); });

    for (bool clipFirst : { true, false }) {
        const QString tag = clipFirst ? QStringLiteral("clip, then dive: ") : QStringLiteral("dive, then clip: ");
        m_mainWindow.setDive(nullptr);
        settle();
        QScopedPointer<QQuickItem> player(createPlayerScene(900));
        QVERIFY(player);
        QList<QQuickItem*> pictures;
        for (QQuickItem* it : descendants(player.data()))
            if (it->property("imageSourceBase").isValid())
                pictures << firstOfClass(it, "QQuickImage");
        QCOMPARE(pictures.size(), 2);
        QVERIFY(pictures.at(0) && pictures.at(1));
        const auto sources = [&] {
            return QStringList { pictures.at(0)->property("source").toString(), pictures.at(1)->property("source").toString() };
        };
        const QStringList atStart = sources();
        QVERIFY2(atStart.at(0).startsWith(QLatin1String("image://overlay/at/"))
                     && atStart.at(1).startsWith(QLatin1String("image://profile/at/")),
                 qPrintable(atStart.join(QLatin1Char(' '))));

        if (clipFirst) {
            QVERIFY(addClip(QStringLiteral("GX010042.MP4")));
            settle();
        }
        m_mainWindow.setDive(m_dive);
        QCOMPARE(sources(), atStart); // nothing synchronous: the providers do not have the dive yet
        settle();
        const QStringList withDive = sources();
        QVERIFY2(withDive.at(0) != atStart.at(0) && withDive.at(1) != atStart.at(1),
                 qPrintable(tag + QStringLiteral("the pictures were not asked for again when the dive came: ")
                            + withDive.join(QLatin1Char(' '))));
        if (!clipFirst) {
            QVERIFY(addClip(QStringLiteral("GX010042.MP4")));
            settle();
        }
        // a second dive while the clip is active: asked for again
        const QStringList before = sources();
        m_mainWindow.setDive(&second);
        settle();
        QVERIFY2(sources().at(0) != before.at(0) && sources().at(1) != before.at(1),
                 qPrintable(tag + QStringLiteral("the pictures were not asked for again after a dive switch: ")
                            + sources().join(QLatin1Char(' '))));
        player.reset();
        removeAllClips();
    }
}

// Pass E2: the transport shows the CURRENT source's total, never the
// previous clip's. A source the player cannot open (bad.mp4, a text file)
// drops QMediaPlayer::duration to 0 WITHOUT durationChanged (probed on Qt
// 6.8.3 and 6.10.3: the property reads 0, no signal, mediaStatus goes to
// InvalidMedia), so a binding on `duration` alone kept the previous clip's
// "0:23". The stand-in models exactly that: its `duration` keeps the old
// value, only the media status changes. While a source loads the previous
// value is not this one's either. The seek slider is off for such a source.
void VideoChromeTest::transportShowsOnlyItsOwnClip()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(false);
    removeAllClips();
    QScopedPointer<QQuickItem> player(createPlayerScene(900));
    QVERIFY(player);
    QVERIFY(addClip(QStringLiteral("GX010042.MP4")));
    settle();
    QObject* media = nullptr;
    for (QObject* o : player->children())
        if (o->property("playbackState").isValid() && !qobject_cast<QQuickItem*>(o))
            media = o;
    QVERIFY(media);
    QQuickItem* total = namedItem(player.data(), QStringLiteral("transportTotal"));
    QQuickItem* slider = firstOfClass(player.data(), "QQuickSlider");
    QVERIFY(total && slider);
    media->setProperty("duration", 23233);
    settle();
    QCOMPARE(total->property("text").toString(), QStringLiteral(" / 0:23"));
    QVERIFY(slider->isEnabled());
    QCOMPARE(slider->property("to").toDouble(), 23233.0);

    struct Step {
        int status;
        const char* name;
        const char* want;
        bool sliderOn;
    };
    const Step steps[] = { { 1, "LoadingMedia", " / 0:00", false }, { 7, "InvalidMedia", " / 0:00", false },
                           { 2, "LoadedMedia", " / 0:23", true }, { 6, "EndOfMedia", " / 0:23", true } };
    for (const Step& s : steps) {
        media->setProperty("mediaStatus", s.status);
        settle();
        QVERIFY2(total->property("text").toString() == QLatin1String(s.want) && slider->isEnabled() == s.sliderOn,
                 qPrintable(QStringLiteral("%1 (duration still reads 23233): total \"%2\", slider %3; want \"%4\", slider %5")
                                .arg(QLatin1String(s.name), total->property("text").toString(),
                                     slider->isEnabled() ? QStringLiteral("on") : QStringLiteral("off"),
                                     QLatin1String(s.want), s.sliderOn ? QStringLiteral("on") : QStringLiteral("off"))));
    }
    media->setProperty("mediaStatus", 2);
    media->setProperty("duration", 0);
    player.reset();
    removeAllClips();
}

// Pass E5: nothing of a selected overlay's chrome is drawn outside the
// viewer's stage. A resize handle is centred on the item's edge, so with
// the item against an edge of the picture half of it stood outside: at the
// top over the clip strip's rule (the strip is above the viewer, and an
// earlier sibling in main.qml). The stage clips; the letterbox bars are
// stage, so a handle at the edge of a letterboxed picture stays whole; and
// the half of a handle left inside the stage still takes a drag.
void VideoChromeTest::overlayChromeStaysOnTheStage()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    useProber(false);
    removeAllClips();
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
Item {
    width: 1000; height: 700
    property alias player: p
    Rectangle { x: 0; y: 0; width: 1000; height: 60; color: "#123456" }
    Rectangle { x: 0; y: 60; width: 40; height: 640; color: "#123456" }
    Rectangle { x: 940; y: 60; width: 60; height: 640; color: "#123456" }
    VideoSyncPlayer { id: p; x: 40; y: 60; width: 900; height: 560
                      videoClip: clipList.activeClip; dive: mainWindow.currentDive; tabActive: true }
}
)", QStringLiteral("video_chrome_test_stage_scene.qml"), videoContext()));
    QVERIFY(scene);
    auto* player = scene->property("player").value<QQuickItem*>();
    QVERIFY(player);
    QVERIFY(addClip(QStringLiteral("GX010042.MP4")));
    settle();
    QQuickItem* output = nullptr;
    QQuickItem* dc = nullptr;
    for (QQuickItem* it : descendants(player)) {
        if (it->property("contentRect").isValid() && it->property("videoSink").isValid())
            output = it;
        if (it->property("imageSourceBase").toString().contains(QLatin1String("overlay")))
            dc = it;
    }
    QVERIFY(output && dc);
    QVERIFY(dc->property("editable").toBool());
    QQuickItem* stage = output->parentItem();
    const QRectF st = stage->mapRectToScene(QRectF(0, 0, stage->width(), stage->height()));
    const QColor accent = dc->property("accentColor").value<QColor>();
    const auto isAccent = [&](const QImage& shot, const QPointF& p) {
        return closeTo(shot.pixelColor(int(std::floor(p.x())), int(std::floor(p.y()))), accent, 30);
    };
    const auto handleOf = [&](const QString& corner) -> QQuickItem* {
        for (QQuickItem* h : dc->childItems())
            if (h->property("corner").toString() == corner)
                return h;
        return nullptr;
    };
    const auto place = [&](const QRectF& r) {
        dc->setProperty("normalizedRect", r);
        settle();
    };
    struct Edge {
        const char* name;
        QRectF rect;
        const char* corner;
        QPointF outside; // from the handle's centre, outside the stage
        QPointF inside;  // from the handle's centre, inside it
    };
    const Edge edges[] = {
        { "top", QRectF(0.30, 0.0, 0.30, 0.40), "t", QPointF(0, -3), QPointF(0, 3) },
        { "left", QRectF(0.0, 0.30, 0.30, 0.40), "l", QPointF(-3, 0), QPointF(3, 0) },
        { "right", QRectF(0.70, 0.30, 0.30, 0.40), "r", QPointF(3, 0), QPointF(-3, 0) },
        { "bottom", QRectF(0.30, 0.60, 0.30, 0.40), "b", QPointF(0, 3), QPointF(0, -3) },
    };
    QStringList problems;
    for (const Edge& e : edges) {
        place(e.rect);
        QQuickItem* h = handleOf(QLatin1String(e.corner));
        QVERIFY(h);
        const QPointF c = sceneCenter(h);
        const QImage shot = m_window->grabWindow();
        if (st.contains(c + e.outside))
            problems << QStringLiteral("%1: the probe point is inside the stage").arg(QLatin1String(e.name));
        if (isAccent(shot, c + e.outside))
            problems << QStringLiteral("%1 edge: the handle is drawn outside the stage, at %2,%3 (%4)")
                            .arg(QLatin1String(e.name)).arg((c + e.outside).x()).arg((c + e.outside).y())
                            .arg(shot.pixelColor((c + e.outside).toPoint()).name());
        if (!isAccent(shot, c + e.inside))
            problems << QStringLiteral("%1 edge: the handle's inner half is not drawn").arg(QLatin1String(e.name));
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("\n"))));

    // the inner half of a handle at the very edge still takes a drag
    place(QRectF(0.30, 0.0, 0.30, 0.40));
    {
        QQuickItem* top = handleOf(QStringLiteral("t"));
        QPoint p = (sceneCenter(top) + QPointF(0, 3)).toPoint();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, p);
        for (int i = 0; i < 10; ++i) {
            p += QPoint(0, 5);
            QTest::mouseMove(m_window, p);
        }
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, p);
        settle();
        const QRectF r = dc->property("normalizedRect").toRectF();
        QVERIFY2(r.y() > 0.05 && qAbs(r.y() + r.height() - 0.40) < 1e-6,
                 qPrintable(QStringLiteral("a drag on the top handle's inner half did not resize: %1,%2 %3x%4")
                                .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
    }

    // a letterboxed picture: its edges are inside the stage, the handle there stays whole
    output->setProperty("contentRect", QRectF(0, 60, stage->width(), stage->height() - 120));
    settle();
    place(QRectF(0.30, 0.0, 0.30, 0.40));
    {
        const QPointF c = sceneCenter(handleOf(QStringLiteral("t")));
        const QImage shot = m_window->grabWindow();
        QVERIFY2(isAccent(shot, c + QPointF(0, -3)) && isAccent(shot, c + QPointF(0, 3)),
                 "a handle at the top of a letterboxed picture is cut (clip the stage, not the picture)");
    }
    scene.reset();
    removeAllClips();
}

// Pass E8a: the Clip section's "Created" row shows the creation time in
// the user's locale, short date and time ("7/4/26 10:05 AM" in en_US), not
// ISO: Qt.formatDateTime(d, Locale.ShortFormat) read ShortFormat (1) as
// Qt.ISODate. The locale is set here (the machine's is not assumed), and
// the want is the same Qt call: QLocale::toString(local time, ShortFormat).
void VideoChromeTest::clipCreatedShowsTheLocaleShortForm()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    const QLocale before;
    QLocale::setDefault(QLocale(QStringLiteral("en_US")));
    const auto restoreLocale = qScopeGuard([before] { QLocale::setDefault(before); });
    prepareInspector();
    removeAllClips();
    VideoClip* clip = addClip(QStringLiteral("ct_created_GX010042.MP4"));
    QVERIFY(clip && clip->creationTimeUtc().isValid());
    m_clips->setActiveIndex(m_clips->indexOfPath(clip->path()));
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(inspector);
    for (QQuickItem* s : sectionsOf(inspector))
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    // the values in key order; the Path key's value is kvPath, not a kvValue
    QQuickItem* created = nullptr;
    const QList<QQuickItem*> keys = namedItems(inspector, QStringLiteral("kvKey"));
    const QList<QQuickItem*> values = namedItems(inspector, QStringLiteral("kvValue"));
    QVERIFY(!keys.isEmpty() && keys.constFirst()->property("text").toString() == QLatin1String("Path")
            && values.size() == keys.size() - 1);
    for (int i = 1; i < keys.size(); ++i)
        if (keys.at(i)->property("text").toString() == QLatin1String("Created"))
            created = values.at(i - 1);
    QVERIFY(created);
    const QString want = QLocale(QStringLiteral("en_US")).toString(clip->creationTimeUtc().toLocalTime(), QLocale::ShortFormat);
    QVERIFY2(created->property("text").toString() == want,
             qPrintable(QStringLiteral("Created shows \"%1\", want \"%2\"").arg(created->property("text").toString(), want)));
    split.reset();
    removeAllClips();
    resetGrade();
}

// Pass E8c: with its row off (the grade disabled; the anchors also while
// the depth link is off), the Colour section's "none" (LUT) and "not set"
// (each anchor) fade like the rest of the row — the theme's disabled text
// token, as the style's Label does — in all six looks x schemes. An
// enabled row keeps them dim, as before.
void VideoChromeTest::colourValuesFadeWithTheirRow()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    removeAllClips();
    VideoClip* clip = addClip(QStringLiteral("GX010042.MP4"));
    QVERIFY(clip);
    m_clips->setActiveIndex(m_clips->indexOfPath(clip->path()));
    m_grade->setClip(clip);
    m_grade->setEnabled(false);
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(inspector);
    for (QQuickItem* s : sectionsOf(inspector))
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    QQuickItem* lut = namedItem(inspector, QStringLiteral("lutName"));
    QList<QQuickItem*> anchors;
    for (QQuickItem* it : descendants(inspector))
        if (it->inherits("QQuickLabel") && it->property("text").toString() == QLatin1String("not set"))
            anchors << it;
    QVERIFY(lut && lut->property("text").toString() == QLatin1String("none"));
    QCOMPARE(anchors.size(), 2);
    QStringList problems;
    const auto check = [&](const QString& tag, QQuickItem* label, const char* token) {
        if (hex(label->property("color")) != hex(m_theme->property(token)))
            problems << QStringLiteral("%1: \"%2\" (%3) is %4, want Theme.%5 %6")
                            .arg(tag, label->property("text").toString(),
                                 label->isEnabled() ? QStringLiteral("on") : QStringLiteral("off"),
                                 hex(label->property("color")), QLatin1String(token), hex(m_theme->property(token)));
    };
    for (const UiGallery::Combo& c : UiGallery::allCombos()) {
        setLookAndScheme(c.look, c.scheme);
        const QString tag = c.look + QLatin1Char('-') + c.scheme;
        // the grade off: every row off
        m_grade->setEnabled(false);
        settle();
        QVERIFY(!lut->isEnabled() && !anchors.at(0)->isEnabled() && !anchors.at(1)->isEnabled());
        check(tag + QStringLiteral(" grade off"), lut, "off");
        check(tag + QStringLiteral(" grade off"), anchors.at(0), "off");
        check(tag + QStringLiteral(" grade off"), anchors.at(1), "off");
        // the grade on, the link off: the LUT row on (dim, as before), the anchors off
        m_grade->setEnabled(true);
        settle();
        QVERIFY(lut->isEnabled() && !anchors.at(0)->isEnabled());
        check(tag + QStringLiteral(" grade on"), lut, "dim");
        check(tag + QStringLiteral(" grade on, link off"), anchors.at(0), "off");
        check(tag + QStringLiteral(" grade on, link off"), anchors.at(1), "off");
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("\n"))));
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    split.reset();
    resetGrade();
    removeAllClips();
}

// ── the overlay items (VideoOverlayItem.qml: no edit, call C6) ──────────

// The QML placement against its C++ twin, at runtime: FrameCompositor::
// placementRect() for the pixel geometry, OverlayPlacement::fromVariantMap()
// for _clampRect; the edit chrome only while editable. And a source pin:
// the four Math.round lines and _clampRect are byte-equal to HEAD's
// (decision 9) — a runtime test with other numbers could miss an added term.
void VideoChromeTest::videoOverlayItemMatchesTheExport()
{
    QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
Item {
    width: 853; height: 481
    property alias item: o
    VideoOverlayItem { id: o }
}
)", QStringLiteral("video_chrome_test_overlay_scene.qml"), videoContext()));
    QVERIFY(scene);
    auto* item = scene->property("item").value<QQuickItem*>();
    QVERIFY(item);
    const QList<QRectF> rects = { QRectF(0.02, 0.55, 0.30, 0.40), QRectF(0.30, 0.78, 0.68, 0.20), QRectF(0.5, 0.0, 0.25, 1.0),
                                  QRectF(0.3337, 0.4179, 0.2513, 0.3331), QRectF(0.0, 0.0, 1.0, 1.0), QRectF(0.95, 0.95, 0.05, 0.05) };
    const QList<QSize> canvases = { QSize(853, 481), QSize(1920, 1080), QSize(607, 1079), QSize(1, 1) };
    for (const QSize& canvas : canvases) {
        scene->setSize(canvas);
        for (const QRectF& r : rects) {
            item->setProperty("normalizedRect", r);
            settle();
            const QRect want = FrameCompositor::placementRect(r, canvas);
            QVERIFY2(item->x() == want.x() && item->y() == want.y() && item->width() == want.width() && item->height() == want.height(),
                     qPrintable(QStringLiteral("canvas %1x%2: QML %3,%4 %5x%6 vs C++ %7,%8 %9x%10").arg(canvas.width()).arg(canvas.height())
                                    .arg(item->x()).arg(item->y()).arg(item->width()).arg(item->height())
                                    .arg(want.x()).arg(want.y()).arg(want.width()).arg(want.height())));
        }
    }
    const QList<QRectF> wild = { QRectF(-0.2, 0.5, 0.3, 0.4), QRectF(0.9, 0.9, 0.5, 0.5), QRectF(0.2, 0.2, 0.01, 2.0),
                                 QRectF(0.5, 0.5, 0.05, 0.05), QRectF(1.5, -3, 0.0, 0.0), QRectF(0.123, 0.456, 0.789, 0.321) };
    for (const QRectF& r : wild) {
        QVariant out;
        QVERIFY(QMetaObject::invokeMethod(item, "_clampRect", Q_RETURN_ARG(QVariant, out), Q_ARG(QVariant, r.x()), Q_ARG(QVariant, r.y()),
                                          Q_ARG(QVariant, r.width()), Q_ARG(QVariant, r.height())));
        const QVariantMap m { { QStringLiteral("x"), r.x() }, { QStringLiteral("y"), r.y() }, { QStringLiteral("w"), r.width() },
                              { QStringLiteral("h"), r.height() }, { QStringLiteral("visible"), true } };
        const QRectF want = OverlayPlacement::fromVariantMap(m).normalizedRect;
        const QRectF got = out.toRectF();
        QVERIFY2(qAbs(got.x() - want.x()) < 1e-12 && qAbs(got.y() - want.y()) < 1e-12 && qAbs(got.width() - want.width()) < 1e-12
                     && qAbs(got.height() - want.height()) < 1e-12,
                 qPrintable(QStringLiteral("clamp of %1,%2 %3x%4: QML %5,%6 %7x%8 vs C++ %9,%10 %11x%12").arg(r.x()).arg(r.y()).arg(r.width())
                                .arg(r.height()).arg(got.x()).arg(got.y()).arg(got.width()).arg(got.height()).arg(want.x()).arg(want.y())
                                .arg(want.width()).arg(want.height())));
    }
    QCOMPARE(item->property("minNormSize").toDouble(), OverlayPlacement::kMinNormSize);
    // the edit chrome: border, move chip and 8 handles while editable, none (and no
    // live mouse area) when not; a drag moves only an editable item, and commits once
    scene->setSize(QSizeF(853, 481));
    item->setProperty("normalizedRect", QRectF(0.1, 0.1, 0.5, 0.5));
    settle();
    const auto chrome = [&] {
        int visibleRects = 0, enabledAreas = 0;
        for (QQuickItem* it : item->childItems()) {
            if (it->inherits("QQuickRectangle") && it->isVisible())
                ++visibleRects;
            if (it->inherits("QQuickMouseArea") && it->property("enabled").toBool())
                ++enabledAreas;
        }
        return qMakePair(visibleRects, enabledAreas);
    };
    QCOMPARE(chrome().first, 10);
    item->setProperty("editable", false);
    settle();
    QCOMPARE(chrome().first, 0);
    QCOMPARE(chrome().second, 0);
    const QRectF fixed = item->property("normalizedRect").toRectF();
    const QPoint c = sceneCenter(item).toPoint() - QPoint(0, 40);
    const auto drag = [&] {
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, c);
        QTest::mouseMove(m_window, c + QPoint(40, 30));
        QTest::mouseMove(m_window, c + QPoint(60, 40));
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, c + QPoint(60, 40));
        settle();
    };
    drag();
    QCOMPARE(item->property("normalizedRect").toRectF(), fixed);
    item->setProperty("editable", true);
    QSignalSpy committed(item, SIGNAL(layoutCommitted()));
    drag();
    QVERIFY(item->property("normalizedRect").toRectF() != fixed);
    QCOMPARE(committed.count(), 1);

    // Chunk 8: the chrome reads on any footage. The red outline and each
    // handle have a dark second tone (Theme.chromeShade), 1 px just outside
    // them, drawn only: no input, and the outline's and handles' rects and
    // hit areas are what they were. The move chip's ground is opaque
    // enough for its red glyph to read >= 4.5:1 over WHITE footage.
    {
        const QColor shadeTone = m_theme->property("chromeShade").value<QColor>();
        QVERIFY(shadeTone.alpha() > 0);
        const QRectF box(0, 0, item->width(), item->height());
        QList<QQuickItem*> shades;
        for (QQuickItem* d : descendants(item))
            if (d->objectName() == QLatin1String("chromeShade"))
                shades << d;
        QCOMPARE(shades.size(), 9); // the outline + 8 handles
        int outlineShades = 0;
        for (QQuickItem* s : shades) {
            QVERIFY(s->isVisible());
            QCOMPARE(s->acceptedMouseButtons(), Qt::NoButton);
            QVERIFY(s->childItems().isEmpty());
            QCOMPARE(s->property("color").value<QColor>().alpha(), 0);
            QObject* edge = s->property("border").value<QObject*>();
            QVERIFY(edge);
            QCOMPARE(edge->property("color").value<QColor>(), shadeTone);
            QCOMPARE(edge->property("width").toReal(), 1.0);
            QQuickItem* owner = s->parentItem();
            QCOMPARE(s->mapRectToItem(owner, QRectF(0, 0, s->width(), s->height())),
                     QRectF(-1, -1, owner->width() + 2, owner->height() + 2));
            if (owner->property("corner").isValid()) {
                QCOMPARE(owner->width(), item->property("handleSize").toReal());
                for (QQuickItem* c : owner->childItems())
                    if (c->inherits("QQuickMouseArea"))
                        QCOMPARE(c->mapRectToItem(owner, QRectF(0, 0, c->width(), c->height())),
                                 QRectF(0, 0, owner->width(), owner->height()));
            } else {
                ++outlineShades;
                QCOMPARE(owner->mapRectToItem(item, QRectF(0, 0, owner->width(), owner->height())), box);
            }
        }
        QCOMPARE(outlineShades, 1);
        QQuickItem* chip = nullptr;
        QQuickItem* chipText = nullptr;
        for (QQuickItem* it : item->childItems())
            for (QQuickItem* c : it->childItems())
                if (c->inherits("QQuickText")) {
                    chip = it;
                    chipText = c;
                }
        QVERIFY2(chip, "no move chip");
        const QColor ground = chip->property("color").value<QColor>();
        const QColor glyph = chipText->property("color").value<QColor>();
        const double a = ground.alphaF();
        const QColor overWhite = QColor::fromRgbF(ground.redF() * a + (1 - a), ground.greenF() * a + (1 - a),
                                                  ground.blueF() * a + (1 - a));
        const double ratio = contrastRatio(glyph, overWhite);
        qInfo("move chip glyph %s on %s over white footage: %.2f:1", qPrintable(glyph.name()),
              qPrintable(ground.name(QColor::HexArgb)), ratio);
        QVERIFY2(ratio >= 4.5, qPrintable(QString::number(ratio)));
    }
    scene.reset();

    // the keep-in-sync code, byte for byte as HEAD has it (line ends
    // normalised: a Windows checkout may give CRLF, as for PercentField below)
    QFile file(QDir(QStringLiteral(APP_QML_DIR)).filePath(QStringLiteral("VideoOverlayItem.qml")));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QByteArray raw = file.readAll();
    raw.replace("\r\n", "\n");
    const QString src = QString::fromUtf8(raw);
    const char* const placement[] = {
        "    x: parent ? Math.round(normalizedRect.x * parent.width) : 0\n",
        "    y: parent ? Math.round(normalizedRect.y * parent.height) : 0\n",
        "    width:  parent ? Math.round(normalizedRect.width  * parent.width)  : 0\n",
        "    height: parent ? Math.round(normalizedRect.height * parent.height) : 0\n",
    };
    for (const char* line : placement)
        QVERIFY2(src.count(QString::fromUtf8(line)) == 1, line);
    const QString clamp = QStringLiteral(
        "    function _clampRect(x, y, w, h) {\n"
        "        w = Math.max(root.minNormSize, Math.min(1.0, w))\n"
        "        h = Math.max(root.minNormSize, Math.min(1.0, h))\n"
        "        x = Math.max(0.0, Math.min(1.0 - w, x))\n"
        "        y = Math.max(0.0, Math.min(1.0 - h, y))\n"
        "        return Qt.rect(x, y, w, h)\n"
        "    }\n");
    QVERIFY2(src.count(clamp) == 1, "_clampRect is no longer HEAD's (keep it in sync with OverlayPlacement::fromVariantMap)");
    QVERIFY(src.contains(QStringLiteral("    property real minNormSize: 0.05\n")));
}

// ── the Video Inspector (VideoInspector, SyncSection, ColorPanel) ───────

namespace {

QList<QQuickItem*> ofClass(QQuickItem* root, const char* cls)
{
    QList<QQuickItem*> out;
    for (QQuickItem* it : descendants(root))
        if (it->inherits(cls))
            out << it;
    return out;
}

// A button found by its tooltip (the four clear buttons have no text).
QQuickItem* buttonWithTip(QQuickItem* root, const QString& tip, int nth = 0)
{
    for (QQuickItem* it : ofClass(root, "QQuickButton"))
        if (attached(it, QStringLiteral("ToolTip.text")).toString() == tip && nth-- == 0)
            return it;
    return nullptr;
}

QString stepTag(const LookStep& step)
{
    return QLatin1String(step.look) + QLatin1Char('-') + QLatin1String(step.scheme) + QStringLiteral(": ");
}

// The real HEAD file minus nothing: what PercentField.qml is outside the
// three lines pass C added (decision 9: only its font may change).
const char kPercentFieldHeadSha256[] = "64603ddd8de2e86b080c294f04bd11448643d838853aac912f88418fdc2df51e";

// A 2x2x2 identity .cube.
const char kTinyCube[] = "LUT_3D_SIZE 2\n0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n";

// A clip grade: the first anchor's sliders and its neutral sample (never
// placed: an unplaced anchor keeps the controller off Config), a LUT path.
QJsonObject gradeJson(bool enabled, double red, bool sample, const QString& lutPath = QString())
{
    Unabara::ColorGrade g;
    g.enabled = enabled;
    Unabara::GradeAnchor a;
    a.placed = false;
    a.params.redRecovery = red;
    if (sample)
        a.params.setNeutralSample(0.55, 0.60, 0.70);
    g.anchors << a;
    g.lutPath = lutPath;
    return g.toJson();
}

// Both anchors placed (from the clip's grade, never through "Set"): the
// anchor rows show their longest text, "<depth> (shallow|deep)".
QJsonObject twoAnchorGradeJson()
{
    Unabara::ColorGrade g;
    g.enabled = true;
    g.depthLinked = true;
    Unabara::GradeAnchor shallow;
    shallow.depth = 14.2;
    shallow.videoTime = 10;
    Unabara::GradeAnchor deep;
    deep.depth = 31.7;
    deep.videoTime = 60;
    g.anchors << shallow << deep;
    return g.toJson();
}

} // namespace

void VideoChromeTest::prepareInspector()
{
    videoContext();
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const QDateTime start(QDate(2026, 7, 4), QTime(10, 0, 0), QTimeZone::UTC);
    m_dive->setStartTime(start);
    m_clips->setProberForTesting([start](const QString& path) {
        const QString name = QFileInfo(path).fileName();
        VideoProbe::Result r;
        r.ok = !name.contains(QLatin1String("broken"));
        r.error = r.ok ? QString() : QStringLiteral("moov atom not found — could not read video metadata");
        r.durationSeconds = 754;
        r.fpsNum = 30000;
        r.fpsDen = 1001;
        const bool small = name.contains(QLatin1String("small"));
        r.width = small ? 1280 : 1920;
        r.height = small ? 720 : 1080;
        r.codec = QStringLiteral("hevc");
        const bool hdr = name.contains(QLatin1String("hdr"));
        const bool tenBit = hdr || name.contains(QLatin1String("tenbit"));
        const bool hlg = hdr || name.contains(QLatin1String("hlg"));
        r.pixFmt = tenBit ? QStringLiteral("yuv420p10le") : QStringLiteral("yuv420p");
        r.bitDepth = tenBit ? 10 : 8;
        r.colorTransfer = hlg ? QStringLiteral("arib-std-b67") : QString();
        if (name.startsWith(QLatin1String("ct")))
            r.creationTimeUtc = start.addSecs(300);
        if (name.contains(QLatin1String("vfr"))) {
            r.vfr = true;
            r.avgFps = 25.0;
        }
        if (name.contains(QLatin1String("cfr30"))) { // a whole rate: "30 fps", the shortest value
            r.fpsNum = 30;
            r.fpsDen = 1;
        }
        if (name.contains(QLatin1String("assumed"))) {
            r.vfr = true;
            r.fpsAssumed = true;
            r.fpsNum = 30;
            r.fpsDen = 1;
        }
        return r;
    });
    removeAllClips();
    resetGrade();
    m_grade->setDive(m_dive);
    m_grade->setPresetDirectory(QStringLiteral(APP_QML_DIR "/../../../resources/color_presets"));
    const auto follow = [this] { m_grade->setClip(m_clips->activeClip()); };
    m_gradeFollow << connect(m_clips, &ClipListModel::activeIndexChanged, m_grade, follow)
                  << connect(m_clips, &ClipListModel::countChanged, m_grade, follow);
    setPairings(true);
    m_videoConfig->setProperty("sections", QVariantMap());
}

void VideoChromeTest::setPairings(bool one)
{
    QMetaObject::invokeMethod(m_videoConfig, "clearPairingsForTest");
    if (one)
        QMetaObject::invokeMethod(m_videoConfig, "addOrUpdateCameraPairing", Q_ARG(QVariant, QStringLiteral("GoPro")),
                                  Q_ARG(QVariant, 12.5));
    settle();
}

// The scout's scene (sites.md section 4): SplitView -> SidePanel ->
// VideoInspector, wired as main.qml wires it, the outputs collected.
QQuickItem* VideoChromeTest::createInspectorScene(int panelWidth)
{
    return createScene(QByteArray("import QtQuick\nimport QtQuick.Controls\nimport UnabaraTheme\n"
                                  "SplitView {\n"
                                  "    id: split\n"
                                  "    width: 1000; height: 1000\n"
                                  "    orientation: Qt.Horizontal\n"
                                  "    property alias panel: panel\n"
                                  "    property alias inspector: inspector\n"
                                  "    property var offsets: []\n"
                                  "    property var applied: []\n"
                                  "    property real position: 0\n"
                                  "    Rectangle { SplitView.fillWidth: true; SplitView.minimumWidth: 300; color: Theme.canvas }\n"
                                  "    SidePanel {\n"
                                  "        id: panel\n"
                                  "        title: \"Video Inspector\"\n"
                                  "        initialWidth: ")
                           + QByteArray::number(panelWidth)
                           + "\n"
                             "        minimumExpandedWidth: 280\n"
                             "        VideoInspector {\n"
                             "            id: inspector\n"
                             "            width: panel.availableWidth\n"
                             "            videoClip: clipList.activeClip\n"
                             "            dive: mainWindow.currentDive\n"
                             "            videoOffset: clipList.activeClip ? clipList.activeClip.syncOffset : 0\n"
                             "            videoPositionSeconds: split.position\n"
                             "            onSyncOffsetComputed: function(o) { var l = split.offsets; l.push(o); split.offsets = l }\n"
                             "            onProfileApplied: function(n, c) { var l = split.applied; l.push(n + \":\" + c); split.applied = l }\n"
                             "        }\n"
                             "    }\n"
                             "}\n",
                       QStringLiteral("video_chrome_test_inspector_scene.qml"), videoContext());
}

QList<QQuickItem*> VideoChromeTest::sectionsOf(QQuickItem* inspector)
{
    QList<QQuickItem*> sections;
    for (QQuickItem* it : descendants(inspector))
        if (it->property("settingsKey").isValid() && it->property("expanded").isValid())
            sections << it;
    return sections;
}

// HEAD's four sections, keys and first-run states (call C10), and the two
// What's New "Show me" targets: they open their section and hand it back.
void VideoChromeTest::videoInspectorKeepsItsSections()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(inspector);
    const QList<QQuickItem*> sections = sectionsOf(inspector);
    QStringList keys, states;
    for (QQuickItem* s : sections) {
        keys << s->property("settingsKey").toString();
        states << (s->property("expanded").toBool() ? QStringLiteral("open") : QStringLiteral("closed"));
    }
    QCOMPARE(keys.join(QLatin1Char(' ')), QStringLiteral("video_clip video_sync video_overlay_positions video_colour"));
    QCOMPARE(states.join(QLatin1Char(' ')), QStringLiteral("closed closed closed open"));
    sections.at(3)->setProperty("expanded", false);
    settle();
    const auto target = [&](const char* name) {
        QVariant out;
        QMetaObject::invokeMethod(inspector, "showMeTarget", Q_RETURN_ARG(QVariant, out), Q_ARG(QVariant, QString::fromLatin1(name)));
        return out.value<QQuickItem*>();
    };
    QCOMPARE(target("video_sync_section"), sections.at(1));
    QVERIFY(sections.at(1)->property("expanded").toBool());
    QCOMPARE(target("video_colour_section"), sections.at(3));
    QVERIFY(sections.at(3)->property("expanded").toBool());
    QCOMPARE(target("clip_strip"), static_cast<QQuickItem*>(nullptr));
    QCOMPARE(target("nonsense"), static_cast<QQuickItem*>(nullptr));
    QVERIFY(!sections.at(0)->property("expanded").toBool() && !sections.at(2)->property("expanded").toBool());
    split.reset();
    m_videoConfig->setProperty("sections", QVariantMap());
    removeAllClips();
    resetGrade();
}

// Every control of sites.md 3.1-3.4 that the bench can operate, operated,
// and its effect read back from the C++ object (a guard: green before the
// restyle too). Not driven: LUT Import (a FileDialog), "Save as…" (a
// Dialog) and the anchors' Set / Go / x (Set makes the controller read
// Config::instance()): their handlers are pinned at the source, unchanged
// from HEAD.
void VideoChromeTest::videoInspectorControlsStillApply()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    VideoClip* a = addClip(QStringLiteral("ct_hdr_GX010042.MP4"));
    VideoClip* b = addClip(QStringLiteral("ct_GX010043.MP4"));
    QVERIFY(a && b);
    a->setColorGrade(gradeJson(false, 0.0, true));
    m_clips->setActiveIndex(0);
    m_grade->setClip(a);
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(panel && inspector);
    for (QQuickItem* s : sectionsOf(inspector))
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    const auto bring = [&](QQuickItem* it) {
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(it)));
        settle();
    };
    const auto click = [&](QQuickItem* it) {
        bring(it);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(it).toPoint());
        settle();
    };
    const auto retype = [&](QQuickItem* field, const QString& text) {
        bring(field);
        field->forceActiveFocus();
        QMetaObject::invokeMethod(field, "selectAll");
        typeText(m_window, text);
    };
    QStringList fails;
    const auto expect = [&fails](bool ok, const QString& what) {
        if (!ok)
            fails << what;
    };

    // ── Clip ──
    QQuickItem* nameField = nullptr;
    for (QQuickItem* f : ofClass(inspector, "QQuickTextField"))
        if (f->property("text").toString() == a->displayName())
            nameField = f;
    QVERIFY(nameField);
    const QString nameBefore = a->displayName();
    retype(nameField, QStringLiteral("Dropped"));
    QTest::keyClick(m_window, Qt::Key_Escape);
    settle();
    expect(a->displayName() == nameBefore && nameField->property("text").toString() == nameBefore && !nameField->hasActiveFocus(),
           QStringLiteral("Name: Escape did not drop the typed text"));
    retype(nameField, QStringLiteral("Wreck"));
    QTest::keyClick(m_window, Qt::Key_Return);
    expect(a->displayName() == QLatin1String("Wreck"), QStringLiteral("Name field -> displayName: ") + a->displayName());
    a->setDisplayName(QStringLiteral("Back"));
    settle();
    expect(nameField->property("text").toString() == QLatin1String("Back"), QStringLiteral("Name field lost its binding after a commit"));
    QQuickItem* enabledBox = withText(inspector, "QQuickCheckBox", QStringLiteral("Enabled"));
    QVERIFY(enabledBox);
    click(enabledBox);
    expect(!a->enabled(), QStringLiteral("Enabled box -> clip.enabled"));
    a->setEnabled(true);
    settle();
    expect(enabledBox->property("checked").toBool(), QStringLiteral("Enabled box does not follow the clip after a click"));

    // ── Overlay Positions: the eight fields, each onto its own key ──
    QList<QQuickItem*> percents;
    for (QQuickItem* f : ofClass(inspector, "QQuickTextField"))
        if (f->property("modelValue").isValid())
            percents << f;
    QCOMPARE(percents.size(), 8);
    struct P { int index; const char* overlay; const char* key; const char* typed; double want; };
    const P typedValues[] = { { 2, "diveComputer", "w", "30", 0.30 }, { 0, "diveComputer", "x", "10", 0.10 },
                              { 3, "diveComputer", "h", "25", 0.25 }, { 1, "diveComputer", "y", "20", 0.20 },
                              { 6, "diveProfile", "w", "50", 0.50 },  { 4, "diveProfile", "x", "5", 0.05 },
                              { 7, "diveProfile", "h", "20", 0.20 },  { 5, "diveProfile", "y", "60", 0.60 } };
    for (const P& p : typedValues) {
        retype(percents.at(p.index), QLatin1String(p.typed));
        QTest::keyClick(m_window, Qt::Key_Return);
        settle();
        const double got = a->overlayLayoutMap().value(QLatin1String(p.overlay)).toMap().value(QLatin1String(p.key)).toDouble();
        const double sibling = b->overlayLayoutMap().value(QLatin1String(p.overlay)).toMap().value(QLatin1String(p.key)).toDouble();
        expect(qAbs(got - p.want) < 1e-9 && qAbs(sibling - p.want) < 1e-9,
               QStringLiteral("%1 %2 field -> %3 (sibling %4)").arg(QLatin1String(p.overlay), QLatin1String(p.key)).arg(got).arg(sibling));
    }
    expect(qAbs(percents.at(0)->property("maxPercent").toDouble() - 70.0) < 1e-6
               && qAbs(percents.at(4)->property("maxPercent").toDouble() - 50.0) < 1e-6,
           QStringLiteral("X's maximum does not follow W"));
    // the floors as HEAD has them: X / Y the PercentField default 0, W / H
    // the overlay's 5 % minimum size
    for (int i = 0; i < 8; ++i) {
        const double want = (i % 4) >= 2 ? 5.0 : 0.0;
        expect(percents.at(i)->property("minPercent").toDouble() == want,
               QStringLiteral("percent field %1: minPercent %2, want %3").arg(i).arg(percents.at(i)->property("minPercent").toDouble()).arg(want));
    }
    QQuickItem* resetPositions = withText(inspector, "QQuickButton", QStringLiteral("Reset positions"));
    QVERIFY(resetPositions);
    click(resetPositions);
    {
        const QVariantMap want = m_clips->defaultOverlayLayout();
        for (const char* overlay : { "diveComputer", "diveProfile" })
            for (const char* key : { "x", "y", "w", "h" })
                expect(qAbs(a->overlayLayoutMap().value(QLatin1String(overlay)).toMap().value(QLatin1String(key)).toDouble()
                            - want.value(QLatin1String(overlay)).toMap().value(QLatin1String(key)).toDouble()) < 1e-9,
                       QStringLiteral("Reset positions -> %1 %2").arg(QLatin1String(overlay), QLatin1String(key)));
    }

    // ── Sync ──
    QQuickItem* minus = withText(inspector, "QQuickButton", QStringLiteral("-1s"));
    QQuickItem* plus = withText(inspector, "QQuickButton", QStringLiteral("+1s"));
    QVERIFY(minus && plus);
    const double offset0 = a->syncOffset();
    click(minus);
    click(plus);
    {
        const QVariantList offsets = split->property("offsets").toList();
        expect(offsets.size() == 2 && qAbs(offsets.at(0).toDouble() - (offset0 - 1)) < 1e-9 && qAbs(offsets.at(1).toDouble() - (offset0 + 1)) < 1e-9,
               QStringLiteral("nudge buttons -> syncOffsetComputed"));
    }
    QQuickItem* diveTime = nullptr;
    for (QQuickItem* f : ofClass(inspector, "QQuickTextField"))
        if (f->property("placeholderText").toString().startsWith(QLatin1String("MM:SS")))
            diveTime = f;
    QVERIFY(diveTime);
    // the player 30 s into the clip: 12:15 typed at that frame is an offset of 735 - 30
    split->setProperty("position", 30.0);
    settle();
    retype(diveTime, QStringLiteral("12:15"));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    expect(split->property("offsets").toList().size() == 3 && qAbs(split->property("offsets").toList().constLast().toDouble() - 705.0) < 1e-9,
           QStringLiteral("dive-time field at 30 s -> syncOffsetComputed(705): ")
               + split->property("offsets").toList().constLast().toString());
    // ...and the field is the live readout again: it follows the next offset change
    {
        const double offsetBefore = a->syncOffset();
        a->setSyncOffset(offsetBefore + 60);
        settle();
        const int s = int(std::floor(30.0 + offsetBefore + 60));
        const QString want = QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
        expect(diveTime->property("text").toString() == want,
               QStringLiteral("dive-time field after a commit: \"%1\", the readout is %2").arg(diveTime->property("text").toString(), want));
        a->setSyncOffset(offsetBefore);
        split->setProperty("position", 0.0);
        settle();
    }
    // Pass E4: Escape cancels the typing — the field shows the readout it
    // showed before, drops the focus and commits nothing, then or at a
    // later focus change (as the Name field and the PercentFields do).
    {
        const int s = int(std::floor(a->syncOffset()));
        const QString readout = QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
        QCOMPARE(diveTime->property("text").toString(), readout);
        const qsizetype commits = split->property("offsets").toList().size();
        retype(diveTime, QStringLiteral("9:00"));
        QTest::keyClick(m_window, Qt::Key_Escape);
        settle();
        expect(diveTime->property("text").toString() == readout && !diveTime->hasActiveFocus()
                   && split->property("offsets").toList().size() == commits,
               QStringLiteral("dive-time field: Escape left \"%1\" (focus %2, %3 commit(s)); want the readout %4, no focus, no commit")
                   .arg(diveTime->property("text").toString())
                   .arg(diveTime->hasActiveFocus())
                   .arg(split->property("offsets").toList().size() - commits)
                   .arg(readout));
        click(nameField); // a later focus change commits nothing either
        expect(split->property("offsets").toList().size() == commits,
               QStringLiteral("dive-time field: the Escaped text was committed at the next focus change"));
        // ...and the field is still the live readout
        a->setSyncOffset(a->syncOffset() + 60);
        settle();
        const int s2 = int(std::floor(a->syncOffset()));
        expect(diveTime->property("text").toString() == QStringLiteral("%1:%2").arg(s2 / 60).arg(s2 % 60, 2, 10, QLatin1Char('0')),
               QStringLiteral("dive-time field after Escape no longer follows the offset: ") + diveTime->property("text").toString());
        a->setSyncOffset(a->syncOffset() - 60);
        settle();
    }
    QQuickItem* combo = nullptr;
    QQuickItem* presetCombo = nullptr;
    for (QQuickItem* cb : ofClass(inspector, "QQuickComboBox"))
        (cb->property("textRole").toString() == QLatin1String("name") ? presetCombo : combo) = cb;
    QVERIFY(combo && presetCombo);
    expect(combo->property("currentText").toString() == QLatin1String("GoPro"), QStringLiteral("profile combo: ") + combo->property("currentText").toString());
    QQuickItem* applyAll = nullptr;
    QQuickItem* applyUnsynced = nullptr;
    for (QQuickItem* btn : ofClass(inspector, "QQuickButton")) {
        const QString t = btn->property("text").toString();
        if (t.startsWith(QLatin1String("Apply Profile to All Clips")))
            applyAll = btn;
        if (t.startsWith(QLatin1String("Apply Profile to All Unsynced Clips")))
            applyUnsynced = btn;
    }
    QVERIFY(applyAll && applyUnsynced);
    QQuickItem* allWrap = applyAll->parentItem();
    QQuickItem* unsyncedWrap = applyUnsynced->parentItem();
    const auto tip = [&](QQuickItem* wrap) { return attached(wrap, QStringLiteral("ToolTip.text")).toString(); };
    const QString allOn = QStringLiteral("Syncs every enabled clip that has a creation time, overwriting existing syncs (including manual and timecode ones).");
    const QString unsyncedOn = QStringLiteral("Syncs only clips that have no sync yet; existing syncs are kept.");
    const QString unsyncedOff = QStringLiteral("Every clip with a usable creation time already carries a sync (timecode, restored session, camera profile or manual) — use \"Apply Profile to All Clips\" to overwrite them.");
    const QString allOff = QStringLiteral("Every clip with a usable creation time is disabled — enable a clip to apply the profile to it.");
    expect(applyAll->property("text").toString() == QLatin1String("Apply Profile to All Clips (2)") && tip(allWrap) == allOn,
           QStringLiteral("Apply to All: ") + applyAll->property("text").toString() + QStringLiteral(" / ") + tip(allWrap));
    expect(applyUnsynced->property("text").toString() == QLatin1String("Apply Profile to All Unsynced Clips (2)") && tip(unsyncedWrap) == unsyncedOn,
           QStringLiteral("Apply to Unsynced: ") + applyUnsynced->property("text").toString() + QStringLiteral(" / ") + tip(unsyncedWrap));
    click(applyUnsynced);
    expect(a->syncSource() == VideoClip::CameraProfile && b->syncSource() == VideoClip::CameraProfile,
           QStringLiteral("Apply to Unsynced -> both clips"));
    a->setSyncSource(VideoClip::Manual);
    b->setSyncSource(VideoClip::Manual);
    settle();
    click(applyAll);
    expect(a->syncSource() == VideoClip::CameraProfile && b->syncSource() == VideoClip::CameraProfile && qAbs(b->syncOffset() - 312.5) < 1e-6,
           QStringLiteral("Apply to All -> both clips"));
    expect(split->property("applied").toList()
               == QVariantList({ QStringLiteral("GoPro:2"), QStringLiteral("GoPro:2") }),
           QStringLiteral("profileApplied relayed: ") + split->property("applied").toStringList().join(QLatin1Char(',')));
    // a disabled bulk button still explains itself on hover (its wrapper's HoverHandler)
    expect(!applyUnsynced->isEnabled() && tip(unsyncedWrap) == unsyncedOff, QStringLiteral("unsynced reason: ") + tip(unsyncedWrap));
    bring(unsyncedWrap);
    QTest::mouseMove(m_window, sceneCenter(unsyncedWrap).toPoint() - QPoint(3, 0));
    QTest::mouseMove(m_window, sceneCenter(unsyncedWrap).toPoint());
    QTRY_VERIFY2(attached(unsyncedWrap, QStringLiteral("ToolTip.visible")).toBool(), "no tooltip over the disabled bulk button");
    QTest::mouseMove(m_window, QPoint(5, 995));
    QTRY_VERIFY(!attached(unsyncedWrap, QStringLiteral("ToolTip.visible")).toBool());
    a->setEnabled(false);
    b->setEnabled(false);
    settle();
    expect(!applyAll->isEnabled() && tip(allWrap) == allOff, QStringLiteral("all reason: ") + tip(allWrap));
    a->setEnabled(true);
    b->setEnabled(true);
    a->setSyncSource(VideoClip::Manual);
    a->setSyncOffset(0);
    settle();
    QQuickItem* applyOne = withText(inspector, "QQuickButton", QStringLiteral("Apply Profile"));
    QVERIFY(applyOne);
    click(applyOne);
    expect(a->syncSource() == VideoClip::CameraProfile && qAbs(a->syncOffset() - 312.5) < 1e-6,
           QStringLiteral("Apply Profile -> offset %1 source %2").arg(a->syncOffset()).arg(int(a->syncSource())));
    QQuickItem* camera = nullptr;
    for (QQuickItem* f : ofClass(inspector, "QQuickTextField"))
        if (f->property("placeholderText").toString().startsWith(QLatin1String("Camera name")))
            camera = f;
    QQuickItem* save = withText(inspector, "QQuickButton", QStringLiteral("Save Profile"));
    QVERIFY(camera && save);
    retype(camera, QStringLiteral("Osmo"));
    click(save);
    {
        QVariant names;
        QMetaObject::invokeMethod(m_videoConfig, "cameraPairingNames", Q_RETURN_ARG(QVariant, names));
        expect(names.toStringList().contains(QStringLiteral("Osmo")) && combo->property("currentText").toString() == QLatin1String("Osmo")
                   && camera->property("text").toString().isEmpty(),
               QStringLiteral("Save Profile -> config: ") + names.toStringList().join(QLatin1Char(',')));
        // the constant (CLAUDE.md, camera pairing): videoOffset - (creation
        // time - dive start); the "ct" clips were created 300 s after it
        QVariant constant;
        QMetaObject::invokeMethod(m_videoConfig, "cameraCalibrationConstant", Q_RETURN_ARG(QVariant, constant),
                                  Q_ARG(QVariant, QStringLiteral("Osmo")));
        expect(qAbs(constant.toDouble() - (a->syncOffset() - 300.0)) < 1e-6,
               QStringLiteral("Save Profile stored %1, want videoOffset %2 - 300").arg(constant.toDouble()).arg(a->syncOffset()));
    }

    // ── Colour ──
    QQuickItem* gradeBox = withText(inspector, "QQuickCheckBox", QStringLiteral("Enable colour grade"));
    QVERIFY(gradeBox);
    click(gradeBox);
    expect(m_grade->enabled(), QStringLiteral("Enable colour grade -> controller"));
    const QList<QQuickItem*> sliders = ofClass(inspector, "QQuickSlider");
    QCOMPARE(sliders.size(), 4);
    {
        struct S { int index; double (ColorGradeController::*get)() const; const char* name; Qt::Key key; };
        const S rows[] = { { 0, &ColorGradeController::redRecovery, "red", Qt::Key_Right },
                           { 1, &ColorGradeController::waterTint, "tint", Qt::Key_Right },
                           { 2, &ColorGradeController::clarity, "clarity", Qt::Key_Right },
                           { 3, &ColorGradeController::splitPos, "split", Qt::Key_Left } };
        for (const S& r : rows) {
            bring(sliders.at(r.index));
            sliders.at(r.index)->forceActiveFocus();
            const double was = (m_grade->*r.get)();
            QTest::keyClick(m_window, r.key);
            settle();
            expect((m_grade->*r.get)() != was, QStringLiteral("slider %1 -> controller").arg(QLatin1String(r.name)));
        }
    }
    QQuickItem* resetGradeButton = withText(inspector, "QQuickButton", QStringLiteral("Reset"));
    QVERIFY(resetGradeButton);
    click(resetGradeButton);
    expect(m_grade->redRecovery() == 0.0 && m_grade->waterTint() == 0.0 && m_grade->clarity() == 0.0, QStringLiteral("Reset -> sliders at zero"));
    QQuickItem* compare = withText(inspector, "QQuickButton", QStringLiteral("Hold to compare"));
    QVERIFY(compare);
    bring(compare);
    {
        QSignalSpy bypass(m_grade, &ColorGradeController::bypassChanged);
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(compare).toPoint());
        settle();
        const bool held = m_grade->bypass();
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(compare).toPoint());
        settle();
        expect(held && !m_grade->bypass() && bypass.count() == 2, QStringLiteral("Hold to compare -> bypass while pressed"));
    }
    QQuickItem* pick = withText(inspector, "QQuickButton", QStringLiteral("Pick neutral"));
    QVERIFY(pick);
    click(pick);
    expect(m_grade->pickingActive(), QStringLiteral("Pick neutral -> pickingActive"));
    m_grade->setPickingActive(false);
    settle();
    expect(!pick->property("checked").toBool(), QStringLiteral("Pick neutral does not release with the controller"));
    QQuickItem* clearSample = buttonWithTip(inspector, QStringLiteral("Clear the picked sample (removes the white balance)"));
    QVERIFY(clearSample);
    expect(m_grade->hasNeutralSample() && clearSample->isVisible(), QStringLiteral("no sample to clear"));
    click(clearSample);
    expect(!m_grade->hasNeutralSample() && !clearSample->isVisible(), QStringLiteral("clear sample -> controller"));
    {
        QFile cube(m_dir.filePath(QStringLiteral("tiny.cube")));
        QVERIFY(cube.open(QIODevice::WriteOnly));
        cube.write(kTinyCube);
    }
    QVERIFY(m_grade->importLut(QUrl::fromLocalFile(m_dir.filePath(QStringLiteral("tiny.cube")))));
    settle();
    QVERIFY(withText(inspector, "QQuickLabel", m_grade->lutLabel()));
    QQuickItem* clearLut = buttonWithTip(inspector, QStringLiteral("Remove the LUT"));
    QVERIFY(clearLut);
    expect(clearLut->isEnabled(), QStringLiteral("LUT clear disabled with a LUT"));
    click(clearLut);
    expect(!m_grade->hasLut() && !clearLut->isEnabled() && withText(inspector, "QQuickLabel", QStringLiteral("none")),
           QStringLiteral("clear LUT -> controller"));
    QCOMPARE(presetCombo->property("count").toInt(), 6);
    presetCombo->setProperty("currentIndex", 1);
    settle();
    QQuickItem* applyPreset = withText(inspector, "QQuickButton", QStringLiteral("Apply"));
    QVERIFY(applyPreset);
    click(applyPreset);
    {
        const QString path = m_grade->presets().at(1).toMap().value(QStringLiteral("path")).toString();
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Unabara::GradePreset preset;
        QVERIFY(Unabara::parsePreset(f.readAll(), &preset));
        expect(qAbs(m_grade->redRecovery() - preset.redRecovery) < 1e-9 && qAbs(m_grade->waterTint() - preset.waterTint) < 1e-9
                   && qAbs(m_grade->clarity() - preset.clarity) < 1e-9,
               QStringLiteral("Apply preset %1 -> sliders").arg(preset.name));
    }
    QQuickItem* link = withText(inspector, "QQuickCheckBox", QStringLiteral("Link to depth"));
    QVERIFY(link);
    click(link);
    expect(m_grade->depthLinked(), QStringLiteral("Link to depth -> controller"));
    QQuickItem* anchor1 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 1"));
    QQuickItem* anchor2 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 2"));
    QVERIFY(anchor1 && anchor2);
    click(anchor2);
    expect(m_grade->selectedAnchor() == 1 && anchor2->property("checked").toBool() && !anchor1->property("checked").toBool(),
           QStringLiteral("Anchor 2 -> selectedAnchor"));
    click(anchor1);
    expect(m_grade->selectedAnchor() == 0 && anchor1->property("checked").toBool() && !anchor2->property("checked").toBool(),
           QStringLiteral("Anchor 1 -> selectedAnchor"));
    // One parent for both would add Qt's auto-exclusivity to the Bindings (sites.md 7c).
    expect(anchor1->parentItem() != anchor2->parentItem(), QStringLiteral("the two anchor radios share a parent"));
    click(link);
    expect(!m_grade->depthLinked(), QStringLiteral("Link to depth off -> controller"));

    // ── Remove (last: it changes the active clip) — the ACTIVE clip, here the second ──
    QQuickItem* remove = withText(inspector, "QQuickButton", QStringLiteral("Remove"));
    QVERIFY(remove);
    m_clips->setActiveIndex(1);
    settle();
    click(remove);
    expect(m_clips->count() == 1 && m_clips->activeClip() == a,
           QStringLiteral("Remove (clip 1 active) -> the model: %1 clips, clip a kept: %2").arg(m_clips->count()).arg(m_clips->activeClip() == a));
    m_window->contentItem()->forceActiveFocus();
    settle();
    QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));

    // The handlers the bench does not drive, as HEAD has them.
    bool ok = false;
    const QString code = codeOfFile(QStringLiteral(APP_QML_DIR "/ColorPanel.qml"), &ok);
    QVERIFY(ok);
    for (const char* line : { "onClicked: lutFileDialog.open()", "onAccepted: colorGrade.importLut(selectedFile)",
                              "onClicked: colorGrade.setAnchorFromCurrentFrame(0)", "onClicked: colorGrade.setAnchorFromCurrentFrame(1)",
                              "onClicked: colorGrade.goToAnchor(0)", "onClicked: colorGrade.goToAnchor(1)",
                              "onClicked: colorGrade.clearAnchor(0)", "onClicked: colorGrade.clearAnchor(1)",
                              "onAccepted: colorGrade.savePreset(presetNameField.text)" })
        QVERIFY2(code.count(QLatin1String(line)) == 1, line);
    static const QRegularExpression saveAs(QStringLiteral(
        "text:\\s*qsTr\\(\"Save as…\"\\)\\s*onClicked:\\s*\\{\\s*presetNameField\\.text = \"\"\\s*savePresetDialog\\.open\\(\\)\\s*\\}"));
    QVERIFY2(code.count(saveAs) == 1, "\"Save as…\" no longer clears the name field and opens the dialog");

    // The Binding elements of the inspector (W6): see bindingChannelProblem().
    {
        bool okInspector = false;
        const QString inspectorCode = codeOfFile(QStringLiteral(APP_QML_DIR "/VideoInspector.qml"), &okInspector);
        QVERIFY(okInspector);
        QStringList problems;
        problems << bindingChannelProblem(inspectorCode, QStringLiteral("enabledCheck"), QStringLiteral("checked"),
                                          QStringLiteral("root.videoClip ? root.videoClip.enabled : false"));
        struct B { const char* id; const char* property; const char* value; };
        for (const B& bc : { B { "enableCheck", "checked", "colorGrade.enabled" }, B { "depthLinkCheck", "checked", "colorGrade.depthLinked" },
                            B { "pickNeutralButton", "checked", "colorGrade.pickingActive" },
                            B { "anchor0Radio", "checked", "colorGrade.selectedAnchor === 0" },
                            B { "anchor1Radio", "checked", "colorGrade.selectedAnchor === 1" },
                            B { "redSlider", "value", "colorGrade.redRecovery" }, B { "tintSlider", "value", "colorGrade.waterTint" },
                            B { "claritySlider", "value", "colorGrade.clarity" }, B { "splitSlider", "value", "colorGrade.splitPos" } })
            problems << bindingChannelProblem(code, QLatin1String(bc.id), QLatin1String(bc.property), QLatin1String(bc.value));
        problems.removeAll(QString());
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }
    // SyncSection: the dive-time field re-binds its live readout after a
    // commit (a style that assigns `text` from JS while typing breaks the
    // binding; this one does not, so the runtime check above cannot see a
    // dropped re-bind), and each bulk button's tooltip is driven by its
    // WRAPPER's HoverHandler (a disabled Button gets no hover events on
    // every Qt: its own `hovered` would never show the reason).
    {
        bool okSync = false;
        const QString syncCode = codeOfFile(QStringLiteral(APP_QML_DIR "/SyncSection.qml"), &okSync);
        QVERIFY(okSync);
        const QString diveTimeBlock = objectBlock(syncCode, QStringLiteral("diveTimeField"));
        static const QRegularExpression rebind(QStringLiteral(
            "onEditingFinished:\\s*\\{.*\\btext\\s*=\\s*Qt\\.binding\\(function\\(\\)\\s*\\{\\s*return root\\.formatTime\\(root\\.exactDiveTime\\)\\s*\\}\\)\\s*\\}"),
            QRegularExpression::DotMatchesEverythingOption);
        QVERIFY2(diveTimeBlock.contains(rebind), "the dive-time field no longer re-binds its live readout after a commit");
        for (const auto& [button, hover] : { std::pair<const char*, const char*>("applyAllButton", "applyAllHover"),
                                             std::pair<const char*, const char*>("applyUnsyncedButton", "applyUnsyncedHover") }) {
            // the wrapper's own lines, right after the Button's block
            const QString buttonBlock = objectBlock(syncCode, QLatin1String(button));
            const QString rest = buttonBlock.isEmpty() ? QString()
                                                       : syncCode.mid(syncCode.indexOf(buttonBlock) + buttonBlock.size(), 400);
            const QRegularExpression handler(QStringLiteral("^\\s*HoverHandler\\s*\\{\\s*id:\\s*%1\\s*\\}\\s*ToolTip\\.visible:\\s*%1\\.hovered\\s")
                                                 .arg(QLatin1String(hover)));
            QVERIFY2(rest.contains(handler),
                     qPrintable(QStringLiteral("%1's wrapper: no `HoverHandler { id: %2 }` with `ToolTip.visible: %2.hovered` after the Button")
                                    .arg(QLatin1String(button), QLatin1String(hover))));
        }
    }
    split.reset();
    removeAllClips();
    resetGrade();
}

// Every Binding element and re-bind of sites.md 7(c) still works: after
// the user changed a control, a switch of the active clip shows the other
// clip's value.
void VideoChromeTest::videoInspectorFollowsTheActiveClip()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    VideoClip* a = addClip(QStringLiteral("ct_GX010042.MP4"));
    VideoClip* b = addClip(QStringLiteral("small_GX010043.MP4")); // another resolution: no broadcast
    QVERIFY(a && b);
    a->setColorGrade(gradeJson(false, 0.0, false));
    {
        // clip b: every slider of the grade at its own non-zero value
        Unabara::ColorGrade g;
        g.enabled = false;
        Unabara::GradeAnchor anchor;
        anchor.placed = false;
        anchor.params.redRecovery = 0.6;
        anchor.params.waterTint = -0.35;
        anchor.params.clarity = 0.45;
        g.anchors << anchor;
        b->setColorGrade(g.toJson());
    }
    m_clips->setActiveIndex(0);
    m_grade->setClip(a);
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    for (QQuickItem* s : sectionsOf(inspector))
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    const auto click = [&](QQuickItem* it) {
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(it)));
        settle();
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(it).toPoint());
        settle();
    };
    QQuickItem* enabledBox = withText(inspector, "QQuickCheckBox", QStringLiteral("Enabled"));
    QQuickItem* gradeBox = withText(inspector, "QQuickCheckBox", QStringLiteral("Enable colour grade"));
    QQuickItem* link = withText(inspector, "QQuickCheckBox", QStringLiteral("Link to depth"));
    QQuickItem* anchor1 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 1"));
    QQuickItem* anchor2 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 2"));
    QQuickItem* nameField = nullptr;
    QList<QQuickItem*> percents;
    for (QQuickItem* f : ofClass(inspector, "QQuickTextField")) {
        if (f->property("text").toString() == a->displayName())
            nameField = f;
        if (f->property("modelValue").isValid())
            percents << f;
    }
    const QList<QQuickItem*> sliders = ofClass(inspector, "QQuickSlider");
    QVERIFY(enabledBox && gradeBox && link && anchor1 && anchor2 && nameField && percents.size() == 8 && sliders.size() == 4);
    QStringList fails;
    const auto expect = [&fails](bool ok, const QString& what) {
        if (!ok)
            fails << what;
    };

    // the user's gestures on clip a
    click(enabledBox);
    click(gradeBox);
    QVERIFY(m_grade->enabled());
    for (int i : { 0, 1, 2 }) { // red recovery, water tint, clarity
        sliders.at(i)->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_Right);
        settle();
    }
    QVERIFY(m_grade->redRecovery() > 0.0 && m_grade->waterTint() > 0.0 && m_grade->clarity() > 0.0);
    click(link);
    click(anchor2);
    QVERIFY(m_grade->depthLinked() && m_grade->selectedAnchor() == 1);
    percents.at(0)->forceActiveFocus();
    QMetaObject::invokeMethod(percents.at(0), "selectAll");
    typeText(m_window, QStringLiteral("10"));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QVERIFY(qAbs(a->overlayLayoutMap().value(QStringLiteral("diveComputer")).toMap().value(QStringLiteral("x")).toDouble() - 0.10) < 1e-9);
    nameField->forceActiveFocus();
    QMetaObject::invokeMethod(nameField, "selectAll");
    typeText(m_window, QStringLiteral("half"));
    // ...then the switch (as the model does it: no focus change)
    m_clips->setActiveIndex(1);
    settle();
    expect(enabledBox->property("checked").toBool(), QStringLiteral("Enabled shows clip a's value after the switch"));
    expect(nameField->property("text").toString() == b->displayName(), QStringLiteral("Name field: ") + nameField->property("text").toString());
    expect(!gradeBox->property("checked").toBool(), QStringLiteral("Enable colour grade shows clip a's value"));
    expect(qAbs(sliders.at(0)->property("value").toDouble() - 0.6) < 1e-9,
           QStringLiteral("Red recovery slider %1, clip b has 0.6").arg(sliders.at(0)->property("value").toDouble()));
    expect(qAbs(sliders.at(1)->property("value").toDouble() + 0.35) < 1e-9,
           QStringLiteral("Water tint slider %1, clip b has -0.35").arg(sliders.at(1)->property("value").toDouble()));
    expect(qAbs(sliders.at(2)->property("value").toDouble() - 0.45) < 1e-9,
           QStringLiteral("Clarity slider %1, clip b has 0.45").arg(sliders.at(2)->property("value").toDouble()));
    expect(!link->property("checked").toBool(), QStringLiteral("Link to depth shows clip a's value"));
    expect(anchor1->property("checked").toBool() && !anchor2->property("checked").toBool(), QStringLiteral("the radios show clip a's anchor"));
    const QString wantX = QLocale().toString(b->overlayLayoutMap().value(QStringLiteral("diveComputer")).toMap().value(QStringLiteral("x")).toDouble() * 100, 'f', 1);
    expect(percents.at(0)->property("text").toString() == wantX, QStringLiteral("DC X field %1, clip b has %2").arg(percents.at(0)->property("text").toString(), wantX));
    m_window->contentItem()->forceActiveFocus();
    settle();
    expect(!a->displayName().contains(QLatin1String("half")),
           QStringLiteral("the half-typed name reached clip a: ") + a->displayName());
    expect(!b->displayName().contains(QLatin1String("half")), QStringLiteral("the half-typed name reached clip b: ") + b->displayName());
    // and back: clip a's own values
    m_clips->setActiveIndex(0);
    settle();
    expect(!enabledBox->property("checked").toBool() && gradeBox->property("checked").toBool() && link->property("checked").toBool()
               && sliders.at(0)->property("value").toDouble() > 0.0 && sliders.at(1)->property("value").toDouble() > 0.0
               && sliders.at(2)->property("value").toDouble() > 0.0 && percents.at(0)->property("text").toString() == QLocale().toString(10.0, 'f', 1),
           QStringLiteral("clip a's values do not come back"));
    QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));
    split.reset();
    removeAllClips();
    resetGrade();
}

// Call C8 in every look step: the sections touch (0 px between a rule and
// the next header); row labels are RowLabels (112 px, dim / off), the kv
// keys plain 12 px dim labels in a 112 px column with their values in the
// number face (the Path in the UI face, eliding in the middle); the pills
// framed and lettered in warnText; the HDR note warnText; the probe error
// a badText icon + Theme.text; captions and hints dim; the percent letters
// dim / off with their grid; the grade readouts 48 px in the number face;
// "Apply" the primary button; the sample 44 x 28 with a ctlBorder outline;
// the four clear buttons real Buttons with the close icon that take the
// focus on a press. No row label string of the three files ends with a
// colon (source scan).
void VideoChromeTest::videoInspectorFollowsTheMock()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    VideoClip* a = addClip(QStringLiteral("ct_hdr_vfr_GX010042.MP4"));
    VideoClip* c = addClip(QStringLiteral("assumed_GX010043.MP4"));
    VideoClip* d = addClip(QStringLiteral("broken_GX010044.MP4"));
    QVERIFY(a && c && d);
    {
        QFile cube(m_dir.filePath(QStringLiteral("tiny.cube")));
        QVERIFY(cube.open(QIODevice::WriteOnly));
        cube.write(kTinyCube);
    }
    a->setColorGrade(gradeJson(true, 0.4, true, m_dir.filePath(QStringLiteral("tiny.cube"))));
    m_clips->setActiveIndex(0);
    m_grade->setClip(a);
    m_grade->setDepthLinked(true);
    m_grade->setSelectedAnchor(1); // a second (unplaced) anchor: both rows' buttons live
    m_grade->setRedRecovery(0.2);
    m_grade->setSelectedAnchor(0);
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(panel && inspector);
    QCOMPARE(inspector->width(), 400.0);
    const QList<QQuickItem*> sections = sectionsOf(inspector);
    QCOMPARE(sections.size(), 4);
    for (QQuickItem* s : sections)
        QMetaObject::invokeMethod(s, "expandNow");
    settle();

    const QStringList wantRowLabels = { QStringLiteral("Name"), QStringLiteral("Dive time at this frame"), QStringLiteral("Nudge"),
                                        QStringLiteral("Red recovery"), QStringLiteral("Water tint"), QStringLiteral("Clarity"),
                                        QStringLiteral("Split preview"), QStringLiteral("LUT"), QStringLiteral("Preset") };
    const QStringList wantKeys = { QStringLiteral("Path"), QStringLiteral("Duration"), QStringLiteral("Resolution"),
                                   QStringLiteral("Frame rate"), QStringLiteral("Codec"), QStringLiteral("Pixel format"),
                                   QStringLiteral("Colour space"), QStringLiteral("Transfer"), QStringLiteral("Primaries"),
                                   QStringLiteral("Range"), QStringLiteral("Created"), QStringLiteral("Timecode") };
    const QList<QQuickItem*> rowLabels = namedItems(inspector, QStringLiteral("rowLabel"));
    const QList<QQuickItem*> keys = namedItems(inspector, QStringLiteral("kvKey"));
    const QList<QQuickItem*> values = namedItems(inspector, QStringLiteral("kvValue"));
    QQuickItem* path = namedItem(inspector, QStringLiteral("kvPath"));
    QQuickItem* vfrPill = namedItem(inspector, QStringLiteral("vfrPill"));
    QQuickItem* assumedPill = namedItem(inspector, QStringLiteral("assumedPill"));
    QQuickItem* hdrNote = namedItem(inspector, QStringLiteral("hdrNote"));
    QQuickItem* errorIcon = namedItem(inspector, QStringLiteral("probeErrorIcon"));
    QQuickItem* errorText = namedItem(inspector, QStringLiteral("probeErrorText"));
    QQuickItem* sample = namedItem(inspector, QStringLiteral("neutralSample"));
    QQuickItem* lutMissing = namedItem(inspector, QStringLiteral("lutMissingHint"));
    const QList<QQuickItem*> readouts = namedItems(inspector, QStringLiteral("gradeReadout"));
    const QList<QQuickItem*> letters = namedItems(inspector, QStringLiteral("positionsLetter"));
    const QList<QQuickItem*> syncCaptions = namedItems(inspector, QStringLiteral("syncCaption"));
    const QList<QQuickItem*> positionCaptions = namedItems(inspector, QStringLiteral("positionsCaption"));
    const QList<QQuickItem*> rules = namedItems(inspector, QStringLiteral("syncRule"));
    QStringList texts;
    for (QQuickItem* l : rowLabels)
        texts << l->property("text").toString();
    QCOMPARE(texts, wantRowLabels);
    texts.clear();
    for (QQuickItem* k : keys)
        texts << k->property("text").toString();
    QCOMPARE(texts, wantKeys);
    QVERIFY2(values.size() == 11 && path && vfrPill && assumedPill && hdrNote && errorIcon && errorText && sample && lutMissing
                 && readouts.size() == 3 && letters.size() == 8 && syncCaptions.size() == 2 && positionCaptions.size() == 2 && rules.size() == 2,
             "an objectName of the restyle is missing (kvValue x11, kvPath, vfrPill, assumedPill, hdrNote, probeErrorIcon, probeErrorText, "
             "neutralSample, lutMissingHint, gradeReadout x3, positionsLetter x8, syncCaption x2, positionsCaption x2, syncRule x2)");
    QQuickItem* diveTime = rowControl(inspector, QStringLiteral("Dive time at this frame"));
    QQuickItem* applyPreset = withText(inspector, "QQuickButton", QStringLiteral("Apply"));
    QQuickItem* clipName = rowControl(inspector, QStringLiteral("Name"));
    QVERIFY(diveTime && applyPreset && clipName);
    const QStringList clearTips = { QStringLiteral("Clear the picked sample (removes the white balance)"), QStringLiteral("Remove the LUT"),
                                    QStringLiteral("Remove this anchor") };
    QList<QQuickItem*> clears = { buttonWithTip(inspector, clearTips.at(0)), buttonWithTip(inspector, clearTips.at(1)),
                                  buttonWithTip(inspector, clearTips.at(2), 0), buttonWithTip(inspector, clearTips.at(2), 1) };
    QVERIFY(!clears.contains(nullptr));

    QStringList fails;
    const auto fontOk = [&](QQuickItem* it, const QString& family, int px) {
        const QFont f = it->property("font").value<QFont>();
        return QFontInfo(f).family() == family && f.pixelSize() == px;
    };
    const auto hintOk = [&](QQuickItem* it) {
        return hex(it->property("color")) == hex(m_theme->property("dim")) && it->property("font").value<QFont>().pixelSize() == 12
               && !it->property("font").value<QFont>().bold();
    };
    for (const LookStep& step : kLookSteps) {
        setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
        const QString tag = stepTag(step);
        const auto token = [this](const char* n) { return hex(m_theme->property(n)); };
        const QString numFamily = m_theme->property("numFamily").toString();
        const int numPx = m_theme->property("numPx").toInt();
        const QString uiFamily = m_theme->property("uiFamily").toString();
        m_clips->setActiveIndex(0);
        settle();
        // the sections touch
        for (int i = 0; i + 1 < sections.size(); ++i) {
            const qreal gap = sections.at(i + 1)->y() - (sections.at(i)->y() + sections.at(i)->height());
            if (gap != 0)
                fails << tag + QStringLiteral("gap %1 after section %2").arg(gap).arg(i);
        }
        // clip a, grade on, a dive: every row is live (the off colour is
        // checked with the grade off, after this loop)
        for (QQuickItem* l : rowLabels)
            if (l->width() != 112 || !l->isEnabled() || hex(l->property("color")) != token("dim"))
                fails << tag + QStringLiteral("row label %1: %2 px, %3, enabled %4").arg(l->property("text").toString()).arg(l->width())
                                   .arg(hex(l->property("color"))).arg(l->isEnabled());
        for (QQuickItem* k : keys)
            if (k->width() != 112 || hex(k->property("color")) != token("dim") || k->property("font").value<QFont>().pixelSize() != 12
                    || k->height() >= 28)
                fails << tag + QStringLiteral("kv key %1: %2 x %3, %4").arg(k->property("text").toString()).arg(k->width()).arg(k->height())
                                   .arg(hex(k->property("color")));
        for (QQuickItem* v : values)
            if (!fontOk(v, numFamily, numPx) || hex(v->property("color")) != token("text"))
                fails << tag + QStringLiteral("kv value %1 not in the number face").arg(v->property("text").toString());
        // at 400 px every value of these clips fits: none elides (the frame
        // rate's too, after the clip switches of the previous step)
        for (QQuickItem* v : values)
            if (v->property("truncated").toBool())
                fails << tag + QStringLiteral("kv value %1 elided in %2 px").arg(v->property("text").toString()).arg(v->width());
        if (!fontOk(path, uiFamily, 12) || path->property("elide").toInt() != Qt::ElideMiddle)
            fails << tag + QStringLiteral("Path not in the UI face at 12 px, eliding in the middle");
        if (!vfrPill->isVisible() || assumedPill->isVisible())
            fails << tag + QStringLiteral("the VFR clip shows the wrong pill");
        if (!hdrNote->isVisible() || hex(hdrNote->property("color")) != token("warnText") || hdrNote->property("font").value<QFont>().pixelSize() != 12)
            fails << tag + QStringLiteral("HDR note ") + hex(hdrNote->property("color"));
        {
            // nine hints in the three files; for clip a four show: the
            // suggested offset, the sync how-to, the Save Profile line and
            // the positions caption
            const QList<QQuickItem*> hints = namedItems(inspector, QStringLiteral("inspectorHint"));
            QStringList shownHints;
            for (QQuickItem* h : hints) {
                if (!h->isVisible())
                    continue;
                shownHints << h->property("text").toString().left(30);
                if (!hintOk(h))
                    fails << tag + QStringLiteral("hint \"%1\" %2").arg(h->property("text").toString().left(30), hex(h->property("color")));
            }
            if (hints.size() != 9 || shownHints.size() != 4)
                fails << tag + QStringLiteral("%1 hints, %2 shown (want 9, 4): %3").arg(hints.size()).arg(shownHints.size())
                                   .arg(shownHints.join(QStringLiteral(" | ")));
        }
        for (QQuickItem* cap : syncCaptions)
            if (hex(cap->property("color")) != token("dim") || cap->property("font").value<QFont>().pixelSize() != 11
                    || !cap->property("font").value<QFont>().bold())
                fails << tag + QStringLiteral("caption ") + cap->property("text").toString();
        for (QQuickItem* cap : positionCaptions)
            if (!hintOk(cap))
                fails << tag + QStringLiteral("caption ") + cap->property("text").toString();
        for (QQuickItem* r : rules)
            if (hex(r->property("color")) != token("border") || r->height() != 1)
                fails << tag + QStringLiteral("rule ") + hex(r->property("color"));
        for (QQuickItem* l : letters) // live: clip a is probed (the off state is checked below)
            if (!l->isEnabled() || hex(l->property("color")) != token("dim"))
                fails << tag + QStringLiteral("letter %1 %2, enabled %3").arg(l->property("text").toString(), hex(l->property("color"))).arg(l->isEnabled());
        for (QQuickItem* r : readouts)
            if (r->width() != 48 || !fontOk(r, numFamily, numPx) || r->property("horizontalAlignment").toInt() != Qt::AlignRight)
                fails << tag + QStringLiteral("readout %1: %2 px").arg(r->property("text").toString()).arg(r->width());
        if (!fontOk(diveTime, numFamily, numPx))
            fails << tag + QStringLiteral("dive-time field not in the number face");
        if (!fontOk(clipName, uiFamily, 13))
            fails << tag + QStringLiteral("Name field not in the UI face");
        if (!applyPreset->property("highlighted").toBool())
            fails << tag + QStringLiteral("Apply is not the primary button");
        if (!sample->isVisible() || sample->width() != 44 || sample->height() != 28
                || hex(QQmlProperty::read(sample, QStringLiteral("border.color"))) != token("ctlBorder")
                || QQmlProperty::read(sample, QStringLiteral("border.width")).toInt() != 1
                || sample->property("radius").toInt() != m_theme->property("radius").toInt()
                || hex(sample->property("color")) != m_grade->neutralSampleColor().name())
            fails << tag + QStringLiteral("sample %1 x %2, frame %3").arg(sample->width()).arg(sample->height())
                               .arg(hex(QQmlProperty::read(sample, QStringLiteral("border.color"))));
        if (lutMissing->isVisible() != m_grade->lutMissing() || hex(lutMissing->property("color")) != token("warnText")
                || lutMissing->property("font").value<QFont>().pixelSize() != 12)
            fails << tag + QStringLiteral("missing-LUT line ") + hex(lutMissing->property("color"));
        // the VFR pill: frame and text in warnText, the UI face (the "⚠" is DejaVu's), the string HEAD's
        {
            QQuickItem* text = firstOfClass(vfrPill, "QQuickText");
            if (hex(QQmlProperty::read(vfrPill, QStringLiteral("border.color"))) != token("warnText") || !text
                    || hex(text->property("color")) != token("warnText") || text->property("text").toString() != QStringLiteral("⚠ VFR")
                    || !fontOk(text, uiFamily, 10))
                fails << tag + QStringLiteral("VFR pill ") + hex(QQmlProperty::read(vfrPill, QStringLiteral("border.color")));
        }
        // the assumed-rate clip, then the failed one
        m_clips->setActiveIndex(1);
        settle();
        {
            QQuickItem* text = firstOfClass(assumedPill, "QQuickText");
            if (!assumedPill->isVisible() || vfrPill->isVisible() || !text
                    || hex(QQmlProperty::read(assumedPill, QStringLiteral("border.color"))) != token("warnText")
                    || hex(text->property("color")) != token("warnText") || text->property("text").toString() != QStringLiteral("⚠ assumed"))
                fails << tag + QStringLiteral("assumed pill");
        }
        m_clips->setActiveIndex(2);
        settle();
        if (!errorIcon->isVisible() || hex(errorIcon->property("color")) != token("badText") || hex(errorText->property("color")) != token("text")
                || errorText->property("font").value<QFont>().pixelSize() != 12
                || errorText->property("text").toString() != QStringLiteral("moov atom not found — could not read video metadata"))
            fails << tag + QStringLiteral("probe error: icon %1, text %2").arg(hex(errorIcon->property("color")), hex(errorText->property("color")));
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_clips->setActiveIndex(0);
    settle();
    QVERIFY2(fails.isEmpty(), qPrintable(fails.join(QLatin1Char('\n'))));

    // the overlay positions locked while a probe is in flight: letters off
    a->setProbeState(VideoClip::Probing);
    settle();
    for (QQuickItem* l : letters)
        QVERIFY2(!l->isEnabled() && hex(l->property("color")) == hex(m_theme->property("off")), qPrintable(l->property("text").toString()));
    // ...the two grids and "Reset positions" with them
    const QList<QQuickItem*> positionGrids = namedItems(inspector, QStringLiteral("positionsGrid"));
    QQuickItem* resetPositions = withText(inspector, "QQuickButton", QStringLiteral("Reset positions"));
    QVERIFY(positionGrids.size() == 2 && resetPositions);
    QVERIFY2(!positionGrids.at(0)->isEnabled() && !positionGrids.at(1)->isEnabled() && !resetPositions->isEnabled(),
             "the overlay positions (grids / Reset positions) are live while the probe is in flight");
    a->setProbeState(VideoClip::Probed);
    settle();
    QVERIFY(positionGrids.at(0)->isEnabled() && positionGrids.at(1)->isEnabled() && resetPositions->isEnabled());

    // The enabled / visible gates, one state more each (row labels named
    // explicitly: a wrongly enabled one would pass a colour check alone).
    {
        const auto hintNamed = [&](const QString& start) -> QQuickItem* {
            for (QQuickItem* h : namedItems(inspector, QStringLiteral("inspectorHint")))
                if (h->property("text").toString().startsWith(start))
                    return h;
            return nullptr;
        };
        const auto rowLabel = [&](const QString& text) -> QQuickItem* {
            for (QQuickItem* l : rowLabels)
                if (l->property("text").toString() == text)
                    return l;
            return nullptr;
        };
        const QList<QQuickItem*> sliders = ofClass(inspector, "QQuickSlider");
        QQuickItem* compare = withText(inspector, "QQuickButton", QStringLiteral("Hold to compare"));
        QQuickItem* link = withText(inspector, "QQuickCheckBox", QStringLiteral("Link to depth"));
        QQuickItem* anchor1 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 1"));
        QQuickItem* set1 = buttonWithTip(inspector, QStringLiteral("Bind this anchor to the current frame's depth and video time — set first, then grade with the sliders"));
        QQuickItem* applyOne = withText(inspector, "QQuickButton", QStringLiteral("Apply Profile"));
        QQuickItem* profileCombo = nullptr;
        for (QQuickItem* cb : ofClass(inspector, "QQuickComboBox"))
            if (cb->property("textRole").toString() != QLatin1String("name"))
                profileCombo = cb;
        QQuickItem* noDiveHint = hintNamed(QStringLiteral("Import a dive log to link"));
        QQuickItem* noTimeNotice = hintNamed(QStringLiteral("Video creation time not available"));
        QQuickItem* redLabel = rowLabel(QStringLiteral("Red recovery"));
        QVERIFY(sliders.size() == 4 && compare && link && anchor1 && set1 && applyOne && profileCombo && noDiveHint && noTimeNotice && redLabel);
        // the state of the loop above: clip a (dated, grade on, linked, a dive, a profile)
        QVERIFY2(sliders.at(0)->isEnabled() && compare->isEnabled() && redLabel->isEnabled() && link->isEnabled() && anchor1->isEnabled()
                     && set1->isEnabled() && applyOne->isEnabled() && profileCombo->isVisible() && !noDiveHint->isVisible()
                     && !noTimeNotice->isVisible(),
                 "clip a's controls are not all live");
        // grade off: the slider grid, its labels and "Hold to compare" off (R45)
        m_grade->setEnabled(false);
        settle();
        QVERIFY2(!sliders.at(0)->isEnabled() && !compare->isEnabled() && !redLabel->isEnabled()
                     && hex(redLabel->property("color")) == hex(m_theme->property("off")),
                 "the grade is off and its sliders / Hold to compare are live");
        m_grade->setEnabled(true);
        settle();
        // link off: the anchor grids off (R44)
        m_grade->setDepthLinked(false);
        settle();
        QVERIFY2(link->isEnabled() && !anchor1->isEnabled() && !set1->isEnabled(), "the anchors are live without the depth link");
        m_grade->setDepthLinked(true);
        settle();
        QVERIFY(anchor1->isEnabled() && set1->isEnabled());
        // no dive: "Link to depth" off, and the hint says why (R43)
        m_mainWindow.setDive(nullptr);
        settle();
        QVERIFY2(!link->isEnabled() && noDiveHint->isVisible() && !anchor1->isEnabled(), "Link to depth is live without a dive");
        m_mainWindow.setDive(m_dive);
        settle();
        QVERIFY(link->isEnabled() && !noDiveHint->isVisible() && anchor1->isEnabled());
        // no saved profile: no "Apply Saved Camera Profile" block (R57)
        setPairings(false);
        QVERIFY2(!profileCombo->isVisible(), "the saved-profile block shows without a saved profile");
        setPairings(true);
        QVERIFY(profileCombo->isVisible());
        // a clip without a creation time: the notice, and no single apply (R58, R34)
        m_clips->setActiveIndex(1);
        settle();
        QVERIFY2(noTimeNotice->isVisible() && !applyOne->isEnabled() && profileCombo->isVisible(),
                 "a clip without a creation time: no notice, or Apply Profile live");
        m_clips->setActiveIndex(0);
        settle();
        QVERIFY(!noTimeNotice->isVisible() && applyOne->isEnabled());
        // the readouts: the tint signed, the others not (R46)
        const double tint = m_grade->waterTint();
        const double red = m_grade->redRecovery();
        m_grade->setWaterTint(0.25);
        m_grade->setRedRecovery(0.7);
        settle();
        QCOMPARE(readouts.at(1)->property("text").toString(), QStringLiteral("+25%"));
        QCOMPARE(readouts.at(0)->property("text").toString(), QStringLiteral("70%"));
        m_grade->setWaterTint(-0.4);
        settle();
        QCOMPARE(readouts.at(1)->property("text").toString(), QStringLiteral("-40%"));
        m_grade->setWaterTint(tint);
        m_grade->setRedRecovery(red);
        settle();
        // the HDR note: 10-bit alone, HLG alone, and not for a plain clip (R29)
        VideoClip* hlg = addClip(QStringLiteral("hlg_GX010046.MP4"));
        VideoClip* tenBit = addClip(QStringLiteral("tenbit_GX010047.MP4"));
        QVERIFY(hlg && tenBit && hlg->bitDepth() == 8 && tenBit->bitDepth() == 10);
        for (int i : { 3, 4, 1 }) {
            m_clips->setActiveIndex(i);
            settle();
            QVERIFY2(hdrNote->isVisible() == (i != 1), qPrintable(QStringLiteral("clip %1: HDR note shown %2").arg(i).arg(hdrNote->isVisible())));
        }
        m_clips->setActiveIndex(0);
        settle();
    }

    // the four clear buttons: Buttons with the close icon and no text, and
    // a press takes the focus (a half-typed field commits first)
    for (QQuickItem* btn : clears) {
        const QString what = attached(btn, QStringLiteral("ToolTip.text")).toString();
        QVERIFY2(btn->inherits("QQuickButton") && QQmlProperty::read(btn, QStringLiteral("icon.name")).toString() == QLatin1String("close")
                     && btn->property("text").toString().isEmpty() && btn->property("focusPolicy").toInt() == Qt::StrongFocus,
                 qPrintable(what));
        // without a text the button's name for a screen reader is its tip
        // (HEAD's name was the "×" glyph)
        QVERIFY2(!what.isEmpty() && attached(btn, QStringLiteral("Accessible.name")).toString() == what,
                 qPrintable(what + QStringLiteral(": no accessible name")));
        QVERIFY2(btn->isVisible() && btn->isEnabled(), qPrintable(what + QStringLiteral(": not live in this state")));
        QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(btn)));
        settle();
        clipName->forceActiveFocus();
        QVERIFY(clipName->hasActiveFocus());
        const QPoint at = sceneCenter(btn).toPoint();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
        QVERIFY2(btn->hasActiveFocus(), qPrintable(what + QStringLiteral(": a press does not take the focus")));
        QTest::mouseMove(m_window, QPoint(5, 995)); // released outside: no click
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, QPoint(5, 995));
        settle();
    }
    QVERIFY(m_grade->hasNeutralSample() && m_grade->hasLut() && m_grade->anchor0Set() && m_grade->anchor1Set());

    // no row label string ends with a colon any more
    for (const char* file : { "VideoInspector.qml", "SyncSection.qml", "ColorPanel.qml" }) {
        bool ok = false;
        const QString code = codeOfFile(QDir(QStringLiteral(APP_QML_DIR)).filePath(QLatin1String(file)), &ok);
        QVERIFY(ok);
        static const QRegularExpression colon(QStringLiteral("qsTr\\(\"[^\"]*:\"\\)"));
        const QRegularExpressionMatch m = colon.match(code);
        QVERIFY2(!m.hasMatch(), qPrintable(QLatin1String(file) + QStringLiteral(": ") + m.captured(0)));
    }
    split.reset();
    removeAllClips();
    resetGrade();
}

// At panel widths 280 and 400 (content 252 / 372) no item of the four open
// sections reaches past the section body's right edge, in the three looks,
// in every layout state of Sync (creation time yes / no x saved profile
// yes / no) and of Colour (grade on / off, depth link on / off, with and
// without a sample, LUT, missing-LUT line, both anchors placed), and the
// frame rate is never elided ("30 fps" with and without its pill, after
// another rate: its width is capped at its text). The percent grid is 1 x 4 from
// a 320 px panel and 2 x 2 under; the anchors and the LUT row take their
// two-line form under 400 px.
void VideoChromeTest::videoInspectorFitsItsPanel()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    prepareInspector();
    VideoClip* dated = addClip(QStringLiteral("ct_hdr_vfr_GX010042.MP4"));
    VideoClip* plain = addClip(QStringLiteral("GX010043.MP4"));
    VideoClip* assumed = addClip(QStringLiteral("assumed_GX010044.MP4"));
    VideoClip* whole = addClip(QStringLiteral("cfr30_GX010045.MP4"));
    QVERIFY(dated && plain && assumed && whole);
    {
        QFile cube(m_dir.filePath(QStringLiteral("tiny.cube")));
        QVERIFY(cube.open(QIODevice::WriteOnly));
        cube.write(kTinyCube);
    }
    m_clips->setActiveIndex(0);
    m_grade->setClip(dated);
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    const QList<QQuickItem*> sections = sectionsOf(inspector);
    for (QQuickItem* s : sections)
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    // the body column of each section: the content column of its wrapper
    QList<QQuickItem*> bodies;
    for (QQuickItem* s : sections)
        for (QQuickItem* child : s->childItems())
            if (!child->childItems().isEmpty() && child->childItems().constFirst()->inherits("QQuickColumnLayout") && child->clip())
                bodies << child->childItems().constFirst();
    QCOMPARE(bodies.size(), 4);
    const auto overflow = [&](const QString& tag) {
        QStringList out;
        for (QQuickItem* body : bodies) {
            const qreal right = body->width() + 0.5;
            for (QQuickItem* it : descendants(body)) {
                if (!it->isVisible() || it->width() <= 0 || it->height() <= 0)
                    continue;
                qreal w = it->width();
                if (it->inherits("QQuickText") && it->property("elide").toInt() == Qt::ElideNone
                        && it->property("wrapMode").toInt() == QTextOption::NoWrap
                        && (it->property("horizontalAlignment").toInt() & Qt::AlignLeft))
                    w = qMax(w, it->property("contentWidth").toReal());
                const qreal r = it->mapToItem(body, QPointF(w, 0)).x();
                if (r > right)
                    out << tag + QStringLiteral("%1 \"%2\" ends at %3 of %4").arg(QLatin1String(it->metaObject()->className()))
                                     .arg((it->property("text").toString() + it->objectName()).left(40)).arg(r).arg(body->width());
            }
        }
        return out;
    };
    const auto setWidth = [&](int w) {
        panel->setProperty("initialWidth", w);
        const bool reached = QTest::qWaitFor([&] { return inspector->width() == w; }, 2000);
        settle();
        return reached && inspector->width() == w;
    };
    const auto grade = [&](bool on, bool link, bool sample, int lut) { // lut: 0 none, 1 present, 2 missing
        dated->setColorGrade(gradeJson(on, 0.4, sample, lut == 0 ? QString()
                                                        : m_dir.filePath(lut == 1 ? QStringLiteral("tiny.cube") : QStringLiteral("gone.cube"))));
        m_grade->setDepthLinked(link);
        settle();
    };
    QStringList fails;
    for (int width : { 400, 280 }) {
        QVERIFY2(setWidth(width), qPrintable(QStringLiteral("inspector %1 px in a %2 px panel").arg(inspector->width()).arg(width)));
        for (const char* look : { "unabara", "deepblue", "neutral" }) {
            setLookAndScheme(QLatin1String(look), QStringLiteral("dark"));
            const QString tag = QStringLiteral("%1 px %2: ").arg(width).arg(QLatin1String(look));
            grade(true, true, true, 1);
            for (bool profile : { true, false }) {
                setPairings(profile);
                for (int active : { 0, 1 }) {
                    m_clips->setActiveIndex(active);
                    settle();
                    fails << overflow(tag + QStringLiteral("profile %1, clip %2: ").arg(profile).arg(active));
                }
            }
            // the frame rate shows whole beside its pill, or alone, whatever
            // rate came before it (its width follows its text)
            for (int active : { 2, 3, 0, 3, 1, 2 }) {
                m_clips->setActiveIndex(active);
                settle();
                int frameRates = 0; // the frame rate is the one value in a row (beside its pills)
                for (QQuickItem* v : namedItems(inspector, QStringLiteral("kvValue"))) {
                    if (!v->parentItem() || !v->parentItem()->inherits("QQuickRowLayout"))
                        continue;
                    ++frameRates;
                    if (v->property("truncated").toBool())
                        fails << tag + QStringLiteral("clip %1: frame rate \"%2\" elided in %3 px (text %4 px)").arg(active)
                                           .arg(v->property("text").toString()).arg(v->width()).arg(v->property("implicitWidth").toReal());
                }
                if (frameRates != 1)
                    fails << tag + QStringLiteral("clip %1: %2 kvValue items in a RowLayout, expected the frame rate alone").arg(active).arg(frameRates);
                fails << overflow(tag + QStringLiteral("frame rate, clip %1: ").arg(active));
            }
            setPairings(true);
            m_clips->setActiveIndex(0);
            settle();
            struct G { bool on, link, sample; int lut; };
            for (const G& g : { G { false, false, false, 0 }, G { true, false, true, 2 }, G { true, true, false, 1 }, G { false, true, true, 2 } }) {
                grade(g.on, g.link, g.sample, g.lut);
                fails << overflow(tag + QStringLiteral("grade %1 link %2 sample %3 lut %4: ").arg(g.on).arg(g.link).arg(g.sample).arg(g.lut));
            }
            dated->setColorGrade(twoAnchorGradeJson());
            m_grade->setDepthLinked(true);
            settle();
            fails << overflow(tag + QStringLiteral("both anchors placed: "));
            // a two-digit depth with its role ("14.2 m (shallow)") shows
            // whole in both forms: on one line at 400 px, alone at 280 px
            int roleLabels = 0;
            for (QQuickItem* l : descendants(inspector)) {
                const QString text = l->property("text").toString();
                if (!l->inherits("QQuickText") || !(text.endsWith(QLatin1String("(shallow)")) || text.endsWith(QLatin1String("(deep)"))))
                    continue;
                ++roleLabels;
                if (l->property("truncated").toBool())
                    fails << tag + QStringLiteral("anchor value \"%1\" elided in %2 px (text %3 px)").arg(text).arg(l->width())
                                       .arg(l->property("implicitWidth").toReal());
            }
            if (roleLabels != 2)
                fails << tag + QStringLiteral("%1 anchor values with a role, expected 2").arg(roleLabels);
        }
    }
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    // the missing LUT warned once per load: expected here, not a failure of the run
    const qsizetype lutWarnings = g_warnings.removeIf([](const QString& w) { return w.contains(QLatin1String("user LUT unavailable")); });
    QVERIFY(lutWarnings > 0);
    QVERIFY2(fails.isEmpty(), qPrintable(fails.mid(0, 30).join(QLatin1Char('\n'))));

    // the forms by width (grade on, link on: every row live)
    grade(true, true, true, 1);
    const QList<QQuickItem*> grids = namedItems(inspector, QStringLiteral("positionsGrid"));
    QQuickItem* lut = nullptr;
    for (QQuickItem* l : namedItems(inspector, QStringLiteral("rowLabel")))
        if (l->property("text").toString() == QLatin1String("LUT"))
            lut = l;
    QQuickItem* importLut = withText(inspector, "QQuickButton", QStringLiteral("Import…"));
    QQuickItem* anchor1 = withText(inspector, "QQuickRadioButton", QStringLiteral("Anchor 1"));
    QQuickItem* set1 = buttonWithTip(inspector, QStringLiteral("Bind this anchor to the current frame's depth and video time — set first, then grade with the sliders"));
    QVERIFY(grids.size() == 2 && lut && importLut && anchor1 && set1);
    const auto midY = [&](QQuickItem* it) { return it->mapToItem(inspector, QPointF(0, it->height() / 2)).y(); };
    for (int width : { 280, 319, 320, 399, 400, 480 }) {
        QVERIFY(setWidth(width));
        QList<QQuickItem*> fields;
        for (QQuickItem* f : descendants(grids.at(0)))
            if (f->property("modelValue").isValid())
                fields << f;
        QCOMPARE(fields.size(), 4);
        const bool oneRow = midY(fields.at(0)) == midY(fields.at(3));
        QVERIFY2(oneRow == (width >= 320) && grids.at(0)->property("columns").toInt() == (width >= 320 ? 4 : 2),
                 qPrintable(QStringLiteral("%1 px: percent grid %2 columns").arg(width).arg(grids.at(0)->property("columns").toInt())));
        const bool lutOneLine = qAbs(midY(importLut) - midY(lut)) < 1;
        const bool anchorOneLine = qAbs(midY(set1) - midY(anchor1)) < 1;
        QVERIFY2(lutOneLine == (width >= 400) && anchorOneLine == (width >= 400),
                 qPrintable(QStringLiteral("%1 px: LUT one line %2, anchor one line %3").arg(width).arg(lutOneLine).arg(anchorOneLine)));
        if (!lutOneLine)
            QVERIFY(importLut->mapToItem(inspector, QPointF(0, 0)).y() > lut->mapToItem(inspector, QPointF(0, lut->height())).y() - 1);
    }
    setWidth(400);
    split.reset();
    removeAllClips();
    resetGrade();
}

// PercentField (decision 9): HEAD's commit contract, in en_US and de_DE;
// its face is the number face at Theme.numPx (it can only differ in the
// Unabara look); and the file is HEAD's but for the import and the two
// font lines.
void VideoChromeTest::percentFieldKeepsItsContract()
{
    setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    m_window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    const QLocale saved;
    for (const QLocale& loc : { QLocale(QLocale::English, QLocale::UnitedStates), QLocale(QLocale::German, QLocale::Germany) }) {
        QLocale::setDefault(loc);
        const QString tag = loc.name() + QStringLiteral(": ");
        QScopedPointer<QQuickItem> scene(createScene(R"(import QtQuick
import QtQuick.Controls
Item {
    id: scene
    width: 300; height: 120
    property real model: 12.34
    property int commits: 0
    property real last: -1
    property bool accept: true
    property alias field: f
    property alias sink: sink
    PercentField {
        id: f
        x: 10; y: 10; width: 90
        modelValue: scene.model
        maxPercent: 60
        onCommitted: function(p) { scene.commits++; scene.last = p; if (scene.accept) scene.model = p }
    }
    TextField { id: sink; x: 10; y: 60; width: 90 }
}
)", QStringLiteral("video_chrome_test_percent_scene.qml")));
        QVERIFY(scene);
        auto* field = scene->property("field").value<QQuickItem*>();
        auto* sink = scene->property("sink").value<QQuickItem*>();
        QVERIFY(field && sink);
        const auto shown = [&] { return field->property("text").toString(); };
        const auto commits = [&] { return scene->property("commits").toInt(); };
        const auto fmt = [&](double v) { return loc.toString(v, 'f', 1); };
        const auto retype = [&](const QString& text) {
            field->forceActiveFocus();
            QMetaObject::invokeMethod(field, "selectAll");
            typeText(m_window, text);
        };
        QCOMPARE(shown(), fmt(12.3));
        retype(QStringLiteral("25"));
        QCOMPARE(commits(), 0);
        QTest::keyClick(m_window, Qt::Key_Return);
        QVERIFY2(commits() == 1 && qFuzzyCompare(scene->property("last").toDouble(), 25.0), qPrintable(tag + shown()));
        QCOMPARE(shown(), fmt(25.0));
        retype(QStringLiteral("33") + loc.decimalPoint() + QStringLiteral("3"));
        QTest::keyClick(m_window, Qt::Key_Return);
        QVERIFY2(commits() == 2 && qFuzzyCompare(scene->property("last").toDouble(), 33.3), qPrintable(tag + shown()));
        retype(QStringLiteral("41"));
        sink->forceActiveFocus();
        settle();
        QVERIFY2(commits() == 3 && qFuzzyCompare(scene->property("last").toDouble(), 41.0), qPrintable(tag + QString::number(commits())));
        field->forceActiveFocus();
        sink->forceActiveFocus();
        settle();
        QCOMPARE(commits(), 3);
        // above the maximum (60): Enter does nothing, focus loss commits the clamped value
        retype(QStringLiteral("70"));
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(commits(), 3);
        sink->forceActiveFocus();
        settle();
        QVERIFY2(commits() == 4 && qFuzzyCompare(scene->property("last").toDouble(), 60.0) && shown() == fmt(60.0), qPrintable(tag + shown()));
        // an owner that declines: the display returns to the model's value
        scene->setProperty("accept", false);
        retype(QStringLiteral("10"));
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(commits(), 5);
        QCOMPARE(shown(), fmt(scene->property("model").toDouble()));
        scene->setProperty("accept", true);
        // unparseable text keeps the value
        retype(QStringLiteral("-"));
        sink->forceActiveFocus();
        settle();
        QCOMPARE(commits(), 5);
        QCOMPARE(shown(), fmt(scene->property("model").toDouble()));
        // Up / Down nudge by 0.1 from the committed value
        scene->setProperty("model", 20.0);
        settle();
        field->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_Up);
        QVERIFY2(qAbs(scene->property("model").toDouble() - 20.1) < 1e-9, qPrintable(tag + shown()));
        QTest::keyClick(m_window, Qt::Key_Down);
        QVERIFY2(qAbs(scene->property("model").toDouble() - 20.0) < 1e-9, qPrintable(tag + shown()));
        // Escape: the typed text is dropped, nothing commits, focus leaves
        const int beforeEsc = commits();
        retype(QStringLiteral("55"));
        QTest::keyClick(m_window, Qt::Key_Escape);
        settle();
        QCOMPARE(commits(), beforeEsc);
        QCOMPARE(shown(), fmt(20.0));
        QVERIFY(!field->hasActiveFocus());
        // an outside change of the model is shown
        scene->setProperty("model", 7.77);
        settle();
        QCOMPARE(shown(), fmt(7.8));
        // the face
        for (const LookStep& step : kLookSteps) {
            setLookAndScheme(QLatin1String(step.look), QLatin1String(step.scheme));
            const QFont font = field->property("font").value<QFont>();
            QVERIFY2(QFontInfo(font).family() == m_theme->property("numFamily").toString() && font.pixelSize() == m_theme->property("numPx").toInt(),
                     qPrintable(stepTag(step) + QFontInfo(font).family() + QLatin1Char(' ') + QString::number(font.pixelSize())));
        }
        setLookAndScheme(QStringLiteral("unabara"), QStringLiteral("dark"));
    }
    QLocale::setDefault(saved);

    // the file: HEAD's text but for the three lines of pass C
    QFile file(QDir(QStringLiteral(APP_QML_DIR)).filePath(QStringLiteral("PercentField.qml")));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QByteArray text = file.readAll();
    text.replace("\r\n", "\n");
    for (const char* line : { "import UnabaraTheme\n", "    font.family: Theme.numFamily\n", "    font.pixelSize: Theme.numPx\n" }) {
        QVERIFY2(text.count(line) == 1, line);
        text.replace(line, "");
    }
    QCOMPARE(QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex(), QByteArray(kPercentFieldHeadSha256));
}

// Chunk 7, pass B (B2, with B1): "Save as…" opens the Save-preset dialog
// with its name field focused — typing goes into it at once, with nothing
// clicked first — and Return saves exactly ONE preset (the field's
// onAccepted accepts; the dialog's Return handling must not save twice).
// The presets go to a scratch folder, never the repository's.
void VideoChromeTest::savePresetNameFieldTakesTypingAtOnce()
{
    setLookAndScheme(QStringLiteral("neutral"), QStringLiteral("light"));
    prepareInspector();
    VideoClip* a = addClip(QStringLiteral("ct_GX010042.MP4"));
    QVERIFY(a);
    m_clips->setActiveIndex(0);
    m_grade->setClip(a);
    m_grade->setEnabled(true);   // the preset row follows it (not depth-linked: no Config door)
    QTemporaryDir presets;
    QVERIFY(presets.isValid());
    m_grade->setPresetDirectory(presets.path());
    QScopedPointer<QQuickItem> split(createInspectorScene(400));
    QVERIFY(split);
    auto* panel = split->property("panel").value<QQuickItem*>();
    auto* inspector = split->property("inspector").value<QQuickItem*>();
    QVERIFY(panel && inspector);
    for (QQuickItem* s : sectionsOf(inspector))
        QMetaObject::invokeMethod(s, "expandNow");
    settle();
    QQuickItem* saveAs = withText(inspector, "QQuickButton", QStringLiteral("Save as…"));
    QVERIFY(saveAs);
    QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(saveAs)));
    settle();
    const auto ucpFiles = [&] { return QDir(presets.path()).entryList({ QStringLiteral("*.ucp") }, QDir::Files, QDir::Name); };
    QVERIFY(ucpFiles().isEmpty());

    QVERIFY2(saveAs->isEnabled() && saveAs->isVisible(), "\"Save as…\" cannot be clicked");
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(saveAs).toPoint());
    settle();
    const auto focusName = [&] {
        QQuickItem* f = m_window->activeFocusItem();
        return f ? QStringLiteral("%1 \"%2\" (%3)").arg(QLatin1String(f->metaObject()->className()), f->property("text").toString(),
                                                         f->parentItem() ? QLatin1String(f->parentItem()->metaObject()->className()) : QString())
                 : QStringLiteral("nothing");
    };
    QTRY_VERIFY2(m_window->activeFocusItem() && m_window->activeFocusItem()->inherits("QQuickTextField"),
                 qPrintable(QStringLiteral("the Save-preset name field does not have the focus at the opening: ") + focusName()));
    QQuickItem* field = m_window->activeFocusItem();
    QVERIFY2(field->property("text").toString().isEmpty(), "the name field is not empty at the opening");
    typeText(m_window, QStringLiteral("Typed"));
    settle();
    QCOMPARE(field->property("text").toString(), QStringLiteral("Typed"));
    QTest::keyClick(m_window, Qt::Key_Return);
    settle();
    QTRY_VERIFY2(!field->isVisible(), "Return in the name field does not close the dialog");
    QCOMPARE(ucpFiles(), QStringList { QStringLiteral("Typed.ucp") });

    // Reopened: the field is cleared and has the focus again.
    QMetaObject::invokeMethod(panel, "ensureItemVisible", Q_ARG(QVariant, QVariant::fromValue<QObject*>(saveAs)));
    settle();
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, sceneCenter(saveAs).toPoint());
    settle();
    QTRY_VERIFY2(m_window->activeFocusItem() == field, "the name field does not have the focus at the second opening");
    QVERIFY(field->property("text").toString().isEmpty());
    QTest::keyClick(m_window, Qt::Key_Escape);
    settle();
    QTRY_VERIFY(!field->isVisible());
    QCOMPARE(ucpFiles().size(), 1);

    m_window->contentItem()->forceActiveFocus();
    settle();
    split.reset();
    m_grade->setPresetDirectory(QStringLiteral(APP_QML_DIR "/../../../resources/color_presets"));
    removeAllClips();
    resetGrade();
}

void VideoChromeTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(VideoChromeTest)
#include "video_chrome_test.moc"
