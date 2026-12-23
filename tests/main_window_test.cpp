// MainWindow: who owns the dives of a multi-dive log.
//
// A multi-dive import hands MainWindow every dive of the log; they wait in
// a pending list until the Select Dive dialog picks one, and only then join
// the dives the window frees when it is destroyed. A selection that is never
// made (the dialog is cancelled, or another log arrives first) used to leave
// its dives allocated for good: a 174-dive log, samples included, for each
// cancelled import.

#include <QtTest/QtTest>
#include <QPointer>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QDir>

#include "include/ui/main_window.h"
#include "include/core/dive_data.h"
#include "include/core/config.h"
#include "settings_isolation.h"

// main_window.cpp tells the Quick image providers the current dive through
// these null-guarded globals. Their real definitions live in main.cpp and
// the provider sources, which are not linked here: with the pointers null
// nothing is called, the symbols only have to exist.
#include "include/generators/overlay_image_provider.h"
#include "include/generators/profile_image_provider.h"
OverlayImageProvider* g_imageProvider = nullptr;
ProfileImageProvider* g_profileImageProvider = nullptr;
void OverlayImageProvider::setCurrentDive(DiveData*) {}
void ProfileImageProvider::setCurrentDive(DiveData*) {}

namespace {

QList<DiveData*> makeDives(int count, QList<QPointer<DiveData>> *watch)
{
    QList<DiveData*> dives;
    for (int i = 0; i < count; ++i) {
        DiveData *dive = new DiveData();
        dives.append(dive);
        watch->append(QPointer<DiveData>(dive));
    }
    return dives;
}

int alive(const QList<QPointer<DiveData>> &watch)
{
    int n = 0;
    for (const QPointer<DiveData> &dive : watch)
        n += dive.isNull() ? 0 : 1;
    return n;
}

} // namespace

class MainWindowTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // main_window.cpp reaches Config (the recent dives): never the
        // developer's real settings from a test.
        QVERIFY(m_settingsDir.isValid());
        isolateUserSettings(m_settingsDir.path());
    }

    // The dialog was cancelled (or a second log was dropped while it was
    // open): the next multi-dive import replaces the pending list, and the
    // dives of the first one end there.
    void aSelectionNeverMadeIsFreedByTheNextImport()
    {
        QList<QPointer<DiveData>> first, second;
        MainWindow window;
        window.onMultipleDivesImported(makeDives(3, &first));
        QCOMPARE(alive(first), 3);

        window.onMultipleDivesImported(makeDives(2, &second));
        QCOMPARE(alive(first), 0);
        QCOMPARE(alive(second), 2);
    }

    // ...and a list still pending when the window goes is freed with it.
    void aSelectionNeverMadeIsFreedWithTheWindow()
    {
        QList<QPointer<DiveData>> pending;
        {
            MainWindow window;
            window.onMultipleDivesImported(makeDives(3, &pending));
            QCOMPARE(alive(pending), 3);
        }
        QCOMPARE(alive(pending), 0);
    }

    // A selection that WAS made keeps every dive of its log for the life of
    // the window (the current dive is one of them): a later import must not
    // take them, and none is freed twice at the end.
    void aSelectionMadeKeepsItsDivesUntilTheWindowGoes()
    {
        QList<QPointer<DiveData>> chosen, later;
        {
            MainWindow window;
            window.onMultipleDivesImported(makeDives(3, &chosen));
            window.selectDiveByIndex(1);
            QCOMPARE(window.currentDive(), chosen.at(1).data());

            window.onMultipleDivesImported(makeDives(2, &later));
            QCOMPARE(alive(chosen), 3);
            QCOMPARE(window.currentDive(), chosen.at(1).data());
            QCOMPARE(alive(later), 2);
        }
        QCOMPARE(alive(chosen), 0);
        QCOMPARE(alive(later), 0);
    }

    // A recent dive that cannot be reopened (its file is there but no
    // longer holds the dive, or cannot be read) leaves the list: it stayed
    // at the head of it, and every start showed the same error toast and
    // opened nothing. What main.qml's openRecentDive() does after a failed
    // LogParser::reopenDive().
    void aRecentDiveThatFailedToReopenLeavesTheList()
    {
#ifndef Q_OS_LINUX
        QSKIP("Config's NativeFormat QSettings (registry/plist) cannot be redirected off Linux");
#else
        QTemporaryFile log(QDir::tempPath() + QStringLiteral("/recent_XXXXXX.ssrf"));
        QVERIFY(log.open());
        const auto entry = [&log](const QString &key, int number) {
            return QVariantMap { { QStringLiteral("path"), log.fileName() },
                                 { QStringLiteral("diveKey"), key },
                                 { QStringLiteral("diveNumber"), number } };
        };
        const QVariantMap failed = entry(QStringLiteral("a"), 7);
        const QVariantMap other = entry(QStringLiteral("b"), 8);
        Config *config = Config::instance();
        config->setRecentDives({ failed, other });

        MainWindow window;
        // As the Quick import list hands it over: with the display fields.
        QVariantMap shown = failed;
        shown.insert(QStringLiteral("detail"), QStringLiteral("Site, date"));
        window.forgetRecentDive(shown);
        QCOMPARE(config->recentDives(), QVariantList { other });

        // The file is still there: cleaning the missing ones changes nothing.
        window.forgetMissingRecentDives();
        QCOMPARE(config->recentDives(), QVariantList { other });
        config->setRecentDives({});
#endif
    }

private:
    QTemporaryDir m_settingsDir;
};

QTEST_MAIN(MainWindowTest)
#include "main_window_test.moc"
