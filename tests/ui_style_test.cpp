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
//      SILENT fallback to Basic).
//
// It never touches Config/QSettings: the Theme works standalone.
//
// Keyboard-driven checks (the SpinBox typing checks arrive with the SpinBox
// control file in chunk 2) go through requireActiveWindow(): a window that
// cannot become active FAILS them — never "passes as unproven".

#include <QApplication>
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
#include <QStyleHints>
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
    QStringLiteral("Label"),         QStringLiteral("Button"),
    QStringLiteral("ToolButton"),    QStringLiteral("CheckBox"),
    QStringLiteral("RadioButton"),   QStringLiteral("TextField"),
    QStringLiteral("SpinBox"),       QStringLiteral("ComboBox"),
    QStringLiteral("ItemDelegate"),  QStringLiteral("Popup"),
    QStringLiteral("Slider"),        QStringLiteral("TabBar"),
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

// All twelve palette tokens as literals (from the approved mockups), so a
// wrong hex in Theme.qml's own table fails instead of agreeing with itself.
QHash<QString, QString> expectedPalette(const QString& look, const QString& scheme)
{
    static const char* const names[12] = { "bg", "panel", "sunken", "canvas", "ctl", "ctlBorder",
                                           "border", "text", "dim", "off", "accent", "textOnAccent" };
    static const char* const neutralDark[12] = { "#1f2124", "#26282c", "#17181b", "#131416", "#33363b", "#4a4e55",
                                                 "#3a3d42", "#e3e5e8", "#a0a5ac", "#62666d", "#7fb2dc", "#10161b" };
    static const char* const neutralLight[12] = { "#eef0f1", "#f9fafa", "#ffffff", "#c9cdd1", "#ffffff", "#bcc1c7",
                                                  "#d4d8dc", "#1d2024", "#596069", "#a6abb1", "#2b6a99", "#ffffff" };
    static const char* const blueDark[12] = { "#071c2c", "#0b2942", "#04141f", "#031019", "#103654", "#1e5f8b",
                                              "#14405f", "#e6f1f9", "#8fb8d6", "#47708c", "#3498db", "#04141f" };
    static const char* const blueLight[12] = { "#e6f1f9", "#f6fafd", "#ffffff", "#b9cedd", "#ffffff", "#9cc0da",
                                               "#c3dbea", "#0a2f4b", "#3c6c8d", "#9db6c7", "#1b6aa3", "#ffffff" };
    const bool dark = scheme == QLatin1String("dark");
    const char* const* values = look == QLatin1String("neutral") ? (dark ? neutralDark : neutralLight)
                                                                 : (dark ? blueDark : blueLight);
    QHash<QString, QString> out;
    for (int i = 0; i < 12; ++i)
        out.insert(QLatin1String(names[i]), QLatin1String(values[i]));
    return out;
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
    const QStringList paletteTokens = { "bg", "panel", "sunken", "canvas", "ctl", "ctlBorder", "border",
                                        "text", "dim", "off", "accent", "textOnAccent" };
    const QHash<QString, QString> literal = expectedPalette(look, scheme);
    for (const QString& token : paletteTokens) {
        QVERIFY2(table.contains(token), qPrintable(QStringLiteral("no table entry: ") + token));
        QCOMPARE(hex(theme(token.toLatin1().constData())), hex(table.value(token)));
        QVERIFY2(hex(theme(token.toLatin1().constData())) == literal.value(token),
                 qPrintable(QStringLiteral("%1: Theme has %2, the mockups say %3")
                                .arg(token, hex(theme(token.toLatin1().constData())), literal.value(token))));
    }
    // Disabled text stays dimmed after every switch too.
    QCOMPARE(colorOf(QStringLiteral("probe_disabledLabel")), literal.value(QStringLiteral("off")));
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

    // Fallback (Basic) controls draw from the palette the window feeds.
    QCOMPARE(colorOf(QStringLiteral("ratchet_Label")), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("ratchet_Button"), "contentItem"), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("ratchet_TextField")), QLatin1String(e.text));
    QCOMPARE(colorOf(QStringLiteral("ratchet_TextField"), "background"), hex(theme("sunken")));
    QCOMPARE(colorOf(QStringLiteral("ratchet_RadioButton"), "contentItem"), QLatin1String(e.text));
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
        QVERIFY2(bgOf(popup) == QLatin1String(e.bg), qPrintable(id + QStringLiteral("popup ") + bgOf(popup)));
        QVERIFY2(bgOf(comboPopup) == QLatin1String(e.bg),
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
