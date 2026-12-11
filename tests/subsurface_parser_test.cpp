// Tests for the Subsurface XML/SSRF parser and the LogParser dispatcher,
// using synthetic in-test XML so no sample files are required.

#include <QtTest>
#include <QTimeZone>

#include "include/core/dive_data.h"
#include "include/core/log_parser.h"
#include "include/core/format_parsers/subsurface_parser.h"

namespace {

const char kTwoDives[] = R"(<divelog program='subsurface' version='3'>
<dives>
<dive number='7' date='2026-03-01' time='10:00:00'>
  <location>Test Reef</location>
  <cylinder size='12.0 l' workpressure='232.0 bar' description='D12' o2='32.0%' start='200.0 bar' end='150.0 bar' />
  <cylinder size='11.1 l' description='AL80' o2='50.0%' start='180.0 bar' end='160.0 bar' />
  <divecomputer model='Test DC'>
    <sample time='0:00 min' depth='0.0 m' temp='24.0 C' pressure0='200.0 bar' pressure1='180.0 bar' ndl='99:00 min' />
    <sample time='1:00 min' depth='18.0 m' cns='5%' />
    <event time='2:00 min' name='gaschange' cylinder='1' />
    <sample time='3:00 min' depth='20.0 m' temp='22.0 C' pressure0='170.0 bar' in_deco='1' tts='4:30 min' stopdepth='3.0 m' stoptime='2:00 min' />
    <sample time='4:00 min' depth='19.0 m' />
  </divecomputer>
</dive>
<dive number='8' date='2026-03-02' time='11:30:00'>
  <divecomputer model='Test DC'>
    <sample time='0:00 min' depth='0.0 m' temp='20.0 C' />
    <sample time='0:30 min' depth='5.0 m' />
  </divecomputer>
</dive>
</dives>
</divelog>)";

// A CCR dive with role-marked cylinders, a bailout gas switch, and an
// explicit modechange event pair (no real fixture logs modechange yet)
const char kCcrDive[] = R"(<divelog program='subsurface' version='3'>
<dives>
<dive number='9' date='2026-03-03' time='09:00:00'>
  <cylinder size='2.0 l' description='O2' o2='99.0%' use='oxygen' />
  <cylinder size='11.1 l' description='AL80' o2='32.0%' use='diluent' />
  <cylinder size='11.1 l' description='AL80' o2='32.0%' />
  <cylinder size='11.1 l' description='pony' o2='21.0%' use='not used' />
  <divecomputer model='Test CCR' dctype='CCR'>
    <sample time='0:00 min' depth='0.0 m' temp='18.0 C' />
    <event time='0:10 min' name='gaschange' cylinder='1' />
    <sample time='5:00 min' depth='20.0 m' />
    <event time='10:00 min' name='gaschange' cylinder='2' />
    <event time='12:00 min' name='modechange' divemode='OC' />
    <event time='15:00 min' name='modechange' divemode='CCR' />
    <sample time='20:00 min' depth='5.0 m' />
  </divecomputer>
</dive>
</dives>
</divelog>)";

// A CCR dive whose only role marking is the oxygen cylinder — must still
// be recognized as closed-circuit (oxygen is as strong a CCR cue as diluent)
const char kOxygenOnlyCcrDive[] = R"(<divelog program='subsurface' version='3'>
<dives>
<dive number='10' date='2026-03-04' time='09:00:00'>
  <cylinder size='2.0 l' description='O2' o2='99.0%' use='oxygen' />
  <cylinder size='11.1 l' description='AL80' o2='32.0%' />
  <divecomputer model='Test CCR' dctype='CCR'>
    <sample time='0:00 min' depth='0.0 m' temp='18.0 C' />
    <sample time='5:00 min' depth='20.0 m' />
    <event time='10:00 min' name='gaschange' cylinder='1' />
    <sample time='20:00 min' depth='5.0 m' />
  </divecomputer>
</dive>
</dives>
</divelog>)";

QList<DiveData *> parseXml(const QByteArray &xml, int specificDive, QString &err)
{
    QTemporaryFile tmp;
    tmp.open();
    tmp.write(xml);
    tmp.flush();
    tmp.seek(0);
    SubsurfaceParser parser;
    return parser.parse(tmp, specificDive, err);
}

} // namespace

class SubsurfaceParserTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesDiveMetadataAndCylinders()
    {
        QString err;
        auto dives = parseXml(kTwoDives, 7, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        DiveData *d = dives.first();

        QCOMPARE(d->diveNumber(), 7);
        QCOMPARE(d->location(), QStringLiteral("Test Reef"));
        QCOMPARE(d->startTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")),
                 QStringLiteral("2026-03-01 10:00:00"));

        QCOMPARE(d->cylinderCount(), 2);
        const CylinderInfo &main = d->cylinderInfo(0);
        QCOMPARE(main.size, 12.0);
        QCOMPARE(main.workPressure, 232.0);
        QCOMPARE(main.o2Percent, 32.0);
        QCOMPARE(main.startPressure, 200.0);
        QCOMPARE(main.endPressure, 150.0);
        QCOMPARE(main.description, QStringLiteral("D12"));
        QCOMPARE(d->cylinderInfo(1).o2Percent, 50.0);
        qDeleteAll(dives);
    }

    void samplesWithCarryForward()
    {
        QString err;
        auto dives = parseXml(kTwoDives, 7, err);
        QCOMPARE(dives.size(), 1);
        const auto &pts = dives.first()->allDataPoints();
        QCOMPARE(pts.size(), 4);

        QCOMPARE(pts[0].timestamp, 0.0);
        QCOMPARE(pts[0].temperature, 24.0);
        QCOMPARE(pts[0].ndl, 99.0);
        QCOMPARE(pts[0].getPressure(0), 200.0);
        QCOMPARE(pts[0].getPressure(1), 180.0);
        QCOMPARE(pts[0].cns, -1.0); // no CNS data yet

        // Sample 2 omits temp/pressures: previous values carry forward
        QCOMPARE(pts[1].timestamp, 60.0);
        QCOMPARE(pts[1].depth, 18.0);
        QCOMPARE(pts[1].temperature, 24.0);
        QCOMPARE(pts[1].getPressure(0), 200.0);
        QCOMPARE(pts[1].getPressure(1), 180.0);
        QCOMPARE(pts[1].cns, 5.0);

        // in_deco='1' forces NDL to 0; tts/stoptime parsed as M:SS,
        // stopdepth as metres
        QCOMPARE(pts[2].timestamp, 180.0);
        QCOMPARE(pts[2].ndl, 0.0);
        QCOMPARE(pts[2].tts, 4.5);
        QCOMPARE(pts[2].getPressure(0), 170.0);
        QCOMPARE(pts[2].cns, 5.0); // carried
        QCOMPARE(pts[2].ceiling, 3.0);
        QCOMPARE(pts[2].stopTime, 2.0);

        // Delta encoding: a sample omitting stopdepth/stoptime carries both
        QCOMPARE(pts[3].timestamp, 240.0);
        QCOMPARE(pts[3].ceiling, 3.0);
        QCOMPARE(pts[3].stopTime, 2.0);
        qDeleteAll(dives);
    }

    void gasSwitchEventApplies()
    {
        QString err;
        auto dives = parseXml(kTwoDives, 7, err);
        QCOMPARE(dives.size(), 1);
        DiveData *d = dives.first();
        QCOMPARE(d->activeCylinderAtTime(60.0), 0);
        QCOMPARE(d->activeCylinderAtTime(150.0), 1);
        qDeleteAll(dives);
    }

    void cylinderRolesAndCircuitMode()
    {
        QString err;
        auto dives = parseXml(kCcrDive, 9, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        DiveData *d = dives.first();

        // The diluent cylinder is the CCR cue
        QCOMPARE(d->diveMode(), DiveData::ClosedCircuit);
        QCOMPARE(d->cylinderInfo(0).use, CylinderInfo::Oxygen);
        QCOMPARE(d->cylinderInfo(1).use, CylinderInfo::Diluent);
        QCOMPARE(d->cylinderInfo(2).use, CylinderInfo::OcGas); // no 'use' attribute
        QCOMPARE(d->cylinderInfo(3).use, CylinderInfo::NotUsed);

        // Cylinder derivation: oxygen (default cyl 0) then diluent = on loop
        QCOMPARE(d->circuitModeAtTime(0.0), DiveData::OnLoop);
        QCOMPARE(d->circuitModeAtTime(300.0), DiveData::OnLoop);
        // Bailout switch to the role-less AL80 at 10:00
        QCOMPARE(d->circuitModeAtTime(599.0), DiveData::OnLoop);
        QCOMPARE(d->circuitModeAtTime(600.0), DiveData::BailedOut);
        // modechange OC at 12:00 confirms it; modechange CCR at 15:00 puts
        // the diver back on the loop even though no gaschange was logged
        QCOMPARE(d->circuitModeAtTime(720.0), DiveData::BailedOut);
        QCOMPARE(d->circuitModeAtTime(899.0), DiveData::BailedOut);
        QCOMPARE(d->circuitModeAtTime(900.0), DiveData::OnLoop);
        QCOMPARE(d->circuitModeAtTime(1200.0), DiveData::OnLoop);
        qDeleteAll(dives);
    }

    void oxygenUseAloneIsCcrCue()
    {
        QString err;
        auto dives = parseXml(kOxygenOnlyCcrDive, 10, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        DiveData *d = dives.first();

        QCOMPARE(d->diveMode(), DiveData::ClosedCircuit);
        QCOMPARE(d->cylinderInfo(0).use, CylinderInfo::Oxygen);
        // On the loop (oxygen cyl 0 by default) until the bailout switch
        QCOMPARE(d->circuitModeAtTime(300.0), DiveData::OnLoop);
        QCOMPARE(d->circuitModeAtTime(600.0), DiveData::BailedOut);
        qDeleteAll(dives);
    }

    // ---- Local-only tier (skipped when sample logs are absent) ----

    void breakwaterCoveBailout()
    {
        // Real CCR bailout dive (Shearwater Petrel 3): oxygen (0), diluent
        // (1), AL80 bailout (2). Gas switches: 0:10 -> diluent, 102:40 ->
        // bailout. Ground truth: CC through 102:39, BO from 102:40 on.
        const QDir dir(QStringLiteral(TEST_DATA_DIR));
        const QString path = dir.filePath(QStringLiteral("2026-02-01-Breakwater_cove.ssrf"));
        if (!QFile::exists(path)) {
            QSKIP("no Breakwater_cove sample in tests/data");
        }
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        SubsurfaceParser parser;
        QString err;
        auto dives = parser.parse(f, 148, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        DiveData *d = dives.first();

        QCOMPARE(d->diveMode(), DiveData::ClosedCircuit);
        QCOMPARE(d->cylinderCount(), 3);
        QCOMPARE(d->cylinderInfo(0).use, CylinderInfo::Oxygen);
        QCOMPARE(d->cylinderInfo(1).use, CylinderInfo::Diluent);
        QCOMPARE(d->cylinderInfo(2).use, CylinderInfo::OcGas);

        QCOMPARE(d->circuitModeAtTime(60.0), DiveData::OnLoop);
        QCOMPARE(d->circuitModeAtTime(6150.0), DiveData::OnLoop);
        // Bailout at 102:40 = 6160 s, held to the end of the dive (106:20)
        QCOMPARE(d->circuitModeAtTime(6160.0), DiveData::BailedOut);
        QCOMPARE(d->circuitModeAtTime(6380.0), DiveData::BailedOut);
        qDeleteAll(dives);
    }

    void parsesAllDivesAndSelectsByNumber()
    {
        QString err;
        auto all = parseXml(kTwoDives, -1, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(all.size(), 2);
        qDeleteAll(all);

        auto only8 = parseXml(kTwoDives, 8, err);
        QCOMPARE(only8.size(), 1);
        QCOMPARE(only8.first()->diveNumber(), 8);
        qDeleteAll(only8);

        // Absent number: empty result, but not an error (LogParser reports it)
        auto none = parseXml(kTwoDives, 99, err);
        QVERIFY(none.isEmpty());
        QVERIFY(err.isEmpty());
    }

    void listDivesEntries()
    {
        QTemporaryFile tmp;
        tmp.open();
        tmp.write(QByteArray(kTwoDives));
        tmp.flush();
        SubsurfaceParser parser;
        QString err;
        const auto entries = parser.listDives(tmp, err);
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries[0],
                 QStringLiteral("Dive #7 - 2026-03-01 10:00:00 at Test Reef"));
    }

    // A dive without a number is named "Dive" (parse_utils::diveName, the
    // one rule of the three parsers): an empty name made the toolbar, the
    // Import menu and the start page print "Unnamed dive" for a Subsurface
    // log only. A numbered dive keeps the name built from its number
    // attribute.
    void diveWithoutNumberIsNamedDive()
    {
        QString err;
        auto numbered = parseXml(kTwoDives, 7, err);
        QCOMPARE(numbered.size(), 1);
        QCOMPARE(numbered.first()->diveName(), QStringLiteral("Dive #7"));
        qDeleteAll(numbered);

        const QByteArray noNumber(R"(<divelog program='subsurface' version='3'>
<dives>
<dive date='2026-03-05' time='08:00:00'>
  <divecomputer model='Test DC'>
    <sample time='0:00 min' depth='0.0 m' />
    <sample time='1:00 min' depth='6.0 m' />
  </divecomputer>
</dive>
</dives>
</divelog>)");
        auto dives = parseXml(noNumber, -1, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        QCOMPARE(dives.first()->diveNumber(), 0);
        QCOMPARE(dives.first()->diveName(), QStringLiteral("Dive"));
        qDeleteAll(dives);

        // A number attribute of 0 is no number either (it was "Dive #0").
        QByteArray zero = noNumber;
        zero.replace("<dive date=", "<dive number='0' date=");
        dives = parseXml(zero, -1, err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(dives.size(), 1);
        QCOMPARE(dives.first()->diveNumber(), 0);
        QCOMPARE(dives.first()->diveName(), QStringLiteral("Dive"));
        qDeleteAll(dives);
    }

    void malformedXmlReportsError()
    {
        QString err;
        auto dives = parseXml(QByteArrayLiteral("<divelog><dives><dive number='1'"), -1, err);
        QVERIFY(dives.isEmpty());
        QVERIFY(!err.isEmpty());
    }
};

// ---- LogParser dispatch (content sniffing, signals) ----

class LogParserDispatchTest : public QObject
{
    Q_OBJECT

private slots:
    void dispatchIgnoresFileExtension()
    {
        // SSRF content in a file named .fit: the sniff must win
        QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/dispatch_XXXXXX.fit"));
        tmp.open();
        tmp.write(QByteArray(kTwoDives));
        tmp.flush();

        LogParser lp;
        QList<DiveData *> received;
        int importSignals = 0;
        connect(&lp, &LogParser::multipleImported, this,
                [&](const QList<DiveData *> &dives) {
                    received = dives;
                    ++importSignals;
                });
        QSignalSpy errors(&lp, &LogParser::errorOccurred);
        QVERIFY(lp.importFile(tmp.fileName()));
        QCOMPARE(importSignals, 1);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(received.size(), 2);
        qDeleteAll(received);
    }

    void unsupportedContentReportsError()
    {
        QTemporaryFile tmp;
        tmp.open();
        tmp.write(QByteArrayLiteral("not a dive log at all"));
        tmp.flush();

        LogParser lp;
        QSignalSpy errors(&lp, &LogParser::errorOccurred);
        QVERIFY(!lp.importFile(tmp.fileName()));
        QCOMPARE(errors.count(), 1);
        QVERIFY(!lp.lastError().isEmpty());
    }

    // Every imported dive knows the file it came from (absolute path): the
    // recent-dives list reopens it from there.
    void importedDivesCarryTheirSourceFile()
    {
        QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/source_XXXXXX.ssrf"));
        QVERIFY(tmp.open());
        tmp.write(QByteArray(kTwoDives));
        tmp.flush();

        LogParser lp;
        QList<DiveData *> received;
        connect(&lp, &LogParser::multipleImported, this,
                [&](const QList<DiveData *> &dives) { received = dives; });
        QVERIFY(lp.importFile(tmp.fileName()));
        QCOMPARE(received.size(), 2);
        for (DiveData *dive : std::as_const(received))
            QCOMPARE(dive->sourceFile(), QFileInfo(tmp.fileName()).absoluteFilePath());
        qDeleteAll(received);
    }

    // reopenDive(): ONE dive of a multi-dive log, named by its start
    // instant, arrives through diveImported — never multipleImported (no
    // selection dialog: this is what runs at start-up).
    void reopenDiveLoadsTheNamedDiveOfAMultiDiveLog()
    {
        QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/reopen_XXXXXX.ssrf"));
        QVERIFY(tmp.open());
        tmp.write(QByteArray(kTwoDives));
        tmp.flush();

        // The key of dive 8, as a first import sees it.
        QString keyOfDive8;
        {
            LogParser first;
            QList<DiveData *> all;
            connect(&first, &LogParser::multipleImported, this,
                    [&](const QList<DiveData *> &dives) { all = dives; });
            QVERIFY(first.importFile(tmp.fileName()));
            QCOMPARE(all.size(), 2);
            QCOMPARE(all.at(1)->diveNumber(), 8);
            keyOfDive8 = all.at(1)->sessionKey();
            QVERIFY(!keyOfDive8.isEmpty());
            QVERIFY(keyOfDive8 != all.at(0)->sessionKey());
            qDeleteAll(all);
        }

        LogParser lp;
        QList<DiveData *> single;
        connect(&lp, &LogParser::diveImported, this, [&](DiveData *dive) { single << dive; });
        QSignalSpy multiple(&lp, &LogParser::multipleImported);
        QSignalSpy errors(&lp, &LogParser::errorOccurred);
        // The number is deliberately wrong: a dated dive is named by its key.
        QVERIFY(lp.reopenDive(tmp.fileName(), keyOfDive8, 7));
        QCOMPARE(single.size(), 1);
        QCOMPARE(multiple.count(), 0);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(single.first()->diveNumber(), 8);
        QCOMPARE(single.first()->sessionKey(), keyOfDive8);
        QCOMPARE(single.first()->sourceFile(), QFileInfo(tmp.fileName()).absoluteFilePath());
        QVERIFY(!lp.isBusy());
        qDeleteAll(single);
        single.clear();

        // Read under another time zone the log gives the dive another key
        // (Subsurface times are local): the number still names it.
        QVERIFY(lp.reopenDive(tmp.fileName(), QStringLiteral("12345"), 8));
        QCOMPARE(single.size(), 1);
        QCOMPARE(multiple.count(), 0);
        QCOMPARE(single.first()->diveNumber(), 8);
        qDeleteAll(single);
        single.clear();

        // A dive the file does not hold (any more): an error, no dive, and
        // above all no selection dialog.
        QVERIFY(!lp.reopenDive(tmp.fileName(), QStringLiteral("12345"), 99));
        QCOMPARE(single.size(), 0);
        QCOMPARE(multiple.count(), 0);
        QCOMPARE(errors.count(), 1);
        QVERIFY2(lp.lastError().contains(QFileInfo(tmp.fileName()).fileName()), qPrintable(lp.lastError()));
        QVERIFY(!lp.isBusy());

        // A file that is gone.
        const QString gone = tmp.fileName() + QStringLiteral(".gone");
        QVERIFY(!lp.reopenDive(gone, keyOfDive8, 8));
        QCOMPARE(single.size(), 0);
        QCOMPARE(errors.count(), 2);
        QVERIFY2(lp.lastError().contains(gone), qPrintable(lp.lastError()));
        QVERIFY(!lp.isBusy());
    }

    // Which dive an entry names: its key; failing that its number, when
    // one dive only carries it; and a single-dive file is that dive
    // whatever the entry says.
    void indexOfDiveRules()
    {
        DiveData dated1, dated2, undated5, undated6;
        dated1.setStartTime(QDateTime(QDate(2026, 3, 1), QTime(10, 0), QTimeZone::UTC));
        dated1.setDiveNumber(7);
        dated2.setStartTime(QDateTime(QDate(2026, 3, 2), QTime(11, 30), QTimeZone::UTC));
        dated2.setDiveNumber(8);
        undated5.setDiveNumber(5);
        undated6.setDiveNumber(6);
        const QList<DiveData *> dives { &dated1, &undated5, &dated2, &undated6 };

        QCOMPARE(LogParser::indexOfDive(dives, dated2.sessionKey(), 7), 2);     // the key wins over the number
        QCOMPARE(LogParser::indexOfDive(dives, dated1.sessionKey(), 0), 0);
        QCOMPARE(LogParser::indexOfDive(dives, QStringLiteral("1"), 8), 2);     // unknown key (another time zone): the number
        QCOMPARE(LogParser::indexOfDive(dives, QString(), 6), 3);               // undated: the number
        QCOMPARE(LogParser::indexOfDive(dives, QStringLiteral("1"), 99), -1);   // neither
        QCOMPARE(LogParser::indexOfDive(dives, QStringLiteral("1"), 0), -1);    // no number to fall back on
        QCOMPARE(LogParser::indexOfDive(dives, QString(), 0), -1);
        // A number two dives share names neither.
        DiveData twin;
        twin.setDiveNumber(6);
        QList<DiveData *> withTwin = dives;
        withTwin << &twin;
        QCOMPARE(LogParser::indexOfDive(withTwin, QString(), 6), -1);
        QCOMPARE(LogParser::indexOfDive(withTwin, dated2.sessionKey(), 6), 2);  // ... the key still does
        QCOMPARE(LogParser::indexOfDive({ &dated1 }, QStringLiteral("1"), 99), 0);  // a single-dive file
        QCOMPARE(LogParser::indexOfDive({}, dated1.sessionKey(), 7), -1);
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    int status = 0;
    {
        SubsurfaceParserTest t1;
        status |= QTest::qExec(&t1, argc, argv);
    }
    {
        LogParserDispatchTest t2;
        status |= QTest::qExec(&t2, argc, argv);
    }
    return status;
}

#include "subsurface_parser_test.moc"
