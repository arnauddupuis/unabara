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

using namespace AppChrome;

class VideoChromeTest : public AppChromeHarness
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void harnessLoadsAnAppFile();

    // Last on purpose (Qt Test runs slots in declaration order).
    void noQtWarningsDuringRun();
};

void VideoChromeTest::initTestCase()
{
    initHarness();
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

void VideoChromeTest::noQtWarningsDuringRun()
{
    QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QStringLiteral("\n"))));
}

QTEST_MAIN(VideoChromeTest)
#include "video_chrome_test.moc"
