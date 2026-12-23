// Tests for parse_utils (shared parsing helpers), Units (display formatting
// and unit conversions), and ColorUtils (template color scheme helpers).

#include <QtTest>

#include <cmath>

#include "include/core/color_utils.h"
#include "include/core/format_parsers/parse_utils.h"
#include "include/core/units.h"
#include "include/core/recent_dives.h"
#include "include/core/dive_data.h"

#include <QTemporaryFile>
#include <QTimeZone>
#include <QDir>
#include <QFileInfo>
#include <QLocale>

class CoreUtilsTest : public QObject
{
    Q_OBJECT

private slots:
    // ---- parse_utils ----

    void parseLocaleDoubleAcceptsBothSeparators()
    {
        QCOMPARE(parse_utils::parseLocaleDouble(u"2.1"), 2.1);
        QCOMPARE(parse_utils::parseLocaleDouble(u"2,1"), 2.1);
        QCOMPARE(parse_utils::parseLocaleDouble(u"-3,5"), -3.5);
        QCOMPARE(parse_utils::parseLocaleDouble(u"120"), 120.0);
        QVERIFY(std::isnan(parse_utils::parseLocaleDouble(u"abc")));
        QVERIFY(std::isnan(parse_utils::parseLocaleDouble(u"")));
    }

    void parseISO8601Variants()
    {
        const QDateTime plain = parse_utils::parseISO8601(u"2026-02-28T11:04:56");
        QVERIFY(plain.isValid());
        QCOMPARE(plain.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")),
                 QStringLiteral("2026-02-28 11:04:56"));

        const QDateTime zulu = parse_utils::parseISO8601(u"2026-02-28T11:04:56Z");
        QVERIFY(zulu.isValid());
        const QDateTime offset = parse_utils::parseISO8601(u"2026-02-28T13:04:56+02:00");
        QVERIFY(offset.isValid());
        // Same instant expressed two ways
        QCOMPARE(offset.toUTC(), zulu.toUTC());

        QVERIFY(!parse_utils::parseISO8601(u"not a date").isValid());
    }

    void unitConversionHelpers()
    {
        QCOMPARE(parse_utils::kelvinToCelsius(273.15), 0.0);
        QCOMPARE(parse_utils::kelvinToCelsius(297.15), 24.0);
        QCOMPARE(parse_utils::pascalToBar(100000.0), 1.0);
        QCOMPARE(parse_utils::pascalToBar(20050000.0), 200.5);
    }

    // ---- Units ----

    void gasMixNames()
    {
        QCOMPARE(Units::formatGasMix(21.0, 0.0), QStringLiteral("Air"));
        QCOMPARE(Units::formatGasMix(20.9, 0.0), QStringLiteral("Air")); // rounds
        QCOMPARE(Units::formatGasMix(32.0, 0.0), QStringLiteral("EAN32"));
        QCOMPARE(Units::formatGasMix(100.0, 0.0), QStringLiteral("O2"));
        QCOMPARE(Units::formatGasMix(18.0, 45.0), QStringLiteral("18/45"));
    }

    void metricImperialConversions()
    {
        QVERIFY(qAbs(Units::metersToFeet(10.0) - 32.8084) < 0.001);
        QVERIFY(qAbs(Units::feetToMeters(Units::metersToFeet(12.3)) - 12.3) < 1e-9);
        QCOMPARE(Units::celsiusToFahrenheit(0.0), 32.0);
        QCOMPARE(Units::fahrenheitToCelsius(212.0), 100.0);
        QVERIFY(qAbs(Units::barToPsi(1.0) - 14.5038) < 0.001);
        QVERIFY(qAbs(Units::psiToBar(Units::barToPsi(200.0)) - 200.0) < 1e-9);
    }

    void formattedValues()
    {
        QCOMPARE(Units::formatDepth(18.04, Units::UnitSystem::Metric),
                 QStringLiteral("18.0"));
        QCOMPARE(Units::formatDepth(10.0, Units::UnitSystem::Imperial),
                 QStringLiteral("32.8"));
    }

    // Pass E7: the timeline's depth axis in the SHOWN unit — whole-number
    // ticks, about five, the step a whole number of that unit (ceil(max /
    // 5), the rule the metric axis always had), none past the maximum.
    void depthAxisTicksInTheShownUnit()
    {
        QCOMPARE(Units::depthAxisTicks(40.24, Units::UnitSystem::Metric), (QList<int> { 9, 18, 27, 36 }));
        QCOMPARE(Units::depthAxisTicks(36.0, Units::UnitSystem::Metric), (QList<int> { 8, 16, 24, 32 }));
        QCOMPARE(Units::depthAxisTicks(5.0, Units::UnitSystem::Metric), (QList<int> { 1, 2, 3, 4, 5 }));
        // 40.24 m = 132.0 ft; 36 m = 118.1 ft; 10 m = 32.8 ft
        QCOMPARE(Units::depthAxisTicks(40.24, Units::UnitSystem::Imperial), (QList<int> { 27, 54, 81, 108 }));
        QCOMPARE(Units::depthAxisTicks(36.0, Units::UnitSystem::Imperial), (QList<int> { 24, 48, 72, 96 }));
        QCOMPARE(Units::depthAxisTicks(10.0, Units::UnitSystem::Imperial), (QList<int> { 7, 14, 21, 28 }));
        // a dive that never leaves the surface: no grid (the step would be 0)
        QVERIFY(Units::depthAxisTicks(0.0, Units::UnitSystem::Metric).isEmpty());
        QVERIFY(Units::depthAxisTicks(0.0, Units::UnitSystem::Imperial).isEmpty());
        // back to meters for the plot
        QCOMPARE(Units::depthToMeters(27.0, Units::UnitSystem::Metric), 27.0);
        QVERIFY(qAbs(Units::depthToMeters(27.0, Units::UnitSystem::Imperial) - 8.2296) < 1e-4);
    }

    // ---- ColorUtils ----

    void colorShiftHelpers()
    {
        using namespace Unabara::ColorUtils;

        // Reference values from the template-color-scheme spec
        QCOMPARE(darkened(QColor("#ffffff")), QColor("#b4b4b4"));
        QCOMPARE(darkened(QColor("#ff13f5")), QColor("#b400aa"));
        // Channels clamp at 0 instead of wrapping
        QCOMPARE(darkened(QColor("#200a00")), QColor("#000000"));
        // Result is always opaque, even from a translucent input
        QCOMPARE(darkened(QColor(255, 255, 255, 128)).alpha(), 255);

        QCOMPARE(opaque(QColor(10, 20, 30, 77)), QColor(10, 20, 30));
        QCOMPARE(opaque(QColor("#80ff13f5")), QColor("#ff13f5"));
    }

    // ---- RecentDives: the "Quick import" list ----------------------------

    void recentDiveEntryNamesTheFileAndTheDive()
    {
        DiveData dive;
        QVERIFY(RecentDives::entryFor(nullptr).isEmpty());
        QVERIFY(RecentDives::entryFor(&dive).isEmpty());        // not read from a file: cannot be reopened
        dive.setSourceFile(QStringLiteral("/logs/été à Dahab/my log.ssrf"));
        dive.setDiveNumber(443);
        dive.setDiveName(QStringLiteral("Dive #443"));
        dive.setDiveSiteName(QStringLiteral("Monastery Beach"));
        dive.setStartTime(QDateTime(QDate(2026, 2, 28), QTime(9, 14, 5), QTimeZone::fromSecondsAheadOfUtc(-8 * 3600)));
        const QVariantMap entry = RecentDives::entryFor(&dive);
        QCOMPARE(entry.value(QStringLiteral("path")).toString(), QStringLiteral("/logs/été à Dahab/my log.ssrf"));
        QCOMPARE(entry.value(QStringLiteral("diveKey")).toString(), dive.sessionKey());
        QCOMPARE(entry.value(QStringLiteral("diveNumber")).toInt(), 443);
        QCOMPARE(entry.value(QStringLiteral("name")).toString(), QStringLiteral("Dive #443"));
        QCOMPARE(entry.value(QStringLiteral("site")).toString(), QStringLiteral("Monastery Beach"));
        // The start keeps the dive's own UTC offset.
        QCOMPARE(entry.value(QStringLiteral("start")).toString(), QStringLiteral("2026-02-28T09:14:05-08:00"));
        // The key is the start INSTANT: the same in any zone.
        QCOMPARE(dive.sessionKey(), QString::number(dive.startTime().toUTC().toSecsSinceEpoch()));

        DiveData undated;
        undated.setSourceFile(QStringLiteral("/logs/x.uddf"));
        const QVariantMap bare = RecentDives::entryFor(&undated);
        QCOMPARE(bare.value(QStringLiteral("diveKey")).toString(), QString());
        QCOMPARE(bare.value(QStringLiteral("start")).toString(), QString());
    }

    void recentDivesListKeepsTheNewestFiveWithoutDoubles()
    {
        const auto entry = [](const QString& path, const QString& key, int number) {
            return QVariantMap { { QStringLiteral("path"), path }, { QStringLiteral("diveKey"), key },
                                 { QStringLiteral("diveNumber"), number } };
        };
        const auto paths = [](const QVariantList& list) {
            QStringList out;
            for (const QVariant& item : list)
                out << item.toMap().value(QStringLiteral("path")).toString() + QLatin1Char('#')
                           + item.toMap().value(QStringLiteral("diveKey")).toString();
            return out.join(QLatin1Char(' '));
        };
        QVariantList list;
        for (int i = 1; i <= 6; ++i)
            list = RecentDives::withEntry(list, entry(QStringLiteral("/f%1").arg(i), QStringLiteral("k"), 1));
        QCOMPARE(RecentDives::kMaxEntries, 5);
        QCOMPARE(paths(list), QStringLiteral("/f6#k /f5#k /f4#k /f3#k /f2#k"));    // newest first, the oldest gone

        // Opened again: moved to the front, not doubled.
        list = RecentDives::withEntry(list, entry(QStringLiteral("/f4"), QStringLiteral("k"), 1));
        QCOMPARE(paths(list), QStringLiteral("/f4#k /f6#k /f5#k /f3#k /f2#k"));
        // Another dive of the same file is another entry.
        list = RecentDives::withEntry(list, entry(QStringLiteral("/f4"), QStringLiteral("other"), 2));
        QCOMPARE(paths(list), QStringLiteral("/f4#other /f4#k /f6#k /f5#k /f3#k"));
        // The same dive read under another time zone (another key, the same
        // number) replaces its entry: it is not listed twice.
        list = RecentDives::withEntry(list, entry(QStringLiteral("/f4"), QStringLiteral("shifted"), 2));
        QCOMPARE(paths(list), QStringLiteral("/f4#shifted /f4#k /f6#k /f5#k /f3#k"));
        // Two dives of one file differ by their number, numberless ones by
        // their key.
        QVERIFY(!RecentDives::sameDive(entry(QStringLiteral("/u"), QString(), 1), entry(QStringLiteral("/u"), QString(), 2)));
        QVERIFY(RecentDives::sameDive(entry(QStringLiteral("/u"), QString(), 2), entry(QStringLiteral("/u"), QString(), 2)));
        QVERIFY(!RecentDives::sameDive(entry(QStringLiteral("/u"), QStringLiteral("a"), 0), entry(QStringLiteral("/u"), QStringLiteral("b"), 0)));
        QVERIFY(RecentDives::sameDive(entry(QStringLiteral("/u"), QStringLiteral("a"), 0), entry(QStringLiteral("/u"), QStringLiteral("a"), 0)));
        QVERIFY(!RecentDives::sameDive(entry(QStringLiteral("/u"), QStringLiteral("a"), 3), entry(QStringLiteral("/v"), QStringLiteral("a"), 3)));
        // An empty entry (a dive without a source file) changes nothing.
        QCOMPARE(RecentDives::withEntry(list, QVariantMap()), list);
        // Junk in a stored list is dropped on the next change.
        QVariantList dirty { QVariant(QStringLiteral("junk")), entry(QStringLiteral("/a"), QStringLiteral("k"), 1), QVariantMap() };
        QCOMPARE(paths(RecentDives::withEntry(dirty, entry(QStringLiteral("/b"), QStringLiteral("k"), 1))), QStringLiteral("/b#k /a#k"));
    }

    // An entry whose file is gone leaves the list (start-up, and after an
    // open that failed); the others keep their order, and a list with
    // nothing missing comes back EQUAL — Config then writes nothing.
    void recentDivesWithoutMissingFiles()
    {
        QTemporaryFile first(QDir::tempPath() + QStringLiteral("/recent kept été_XXXXXX.ssrf"));
        QTemporaryFile second(QDir::tempPath() + QStringLiteral("/recent_kept_XXXXXX.uddf"));
        QVERIFY(first.open());
        QVERIFY(second.open());
        const QString gone = first.fileName() + QStringLiteral(".gone");
        const auto entry = [](const QString& path, int number) {
            return QVariantMap { { QStringLiteral("path"), path }, { QStringLiteral("diveKey"), QStringLiteral("k") },
                                 { QStringLiteral("diveNumber"), number }, { QStringLiteral("name"), QStringLiteral("Dive #%1").arg(number) } };
        };
        const QVariantList all { entry(gone, 1), entry(first.fileName(), 2), entry(gone, 3), entry(second.fileName(), 4) };
        const QVariantList kept { entry(first.fileName(), 2), entry(second.fileName(), 4) };
        QCOMPARE(RecentDives::withoutMissing(all), kept);
        QCOMPARE(RecentDives::withoutMissing(kept), kept);
        QVERIFY(RecentDives::withoutMissing({ entry(gone, 1) }).isEmpty());
        QVERIFY(RecentDives::withoutMissing({}).isEmpty());
        // What is not an entry (no path) goes too.
        QCOMPARE(RecentDives::withoutMissing({ QVariant(QStringLiteral("junk")), QVariantMap(), entry(second.fileName(), 4) }),
                 QVariantList { entry(second.fileName(), 4) });
        // A directory of that name is not the log.
        QCOMPARE(RecentDives::withoutMissing({ entry(QDir::tempPath(), 5) }), QVariantList());
    }

    // One short date form for a dive's start, wherever a list names a dive
    // (Quick import, the Import menu, the Select Dive dialog): the locale's
    // short format, in the dive's OWN zone — as the dive computer showed it.
    // A dive that could not be reopened leaves the list, by the same rule
    // that keeps the list free of doubles (sameDive).
    void recentDivesWithoutOneDive()
    {
        const auto entry = [](const QString& path, const QString& key, int number) {
            return QVariantMap { { QStringLiteral("path"), path }, { QStringLiteral("diveKey"), key },
                                 { QStringLiteral("diveNumber"), number } };
        };
        const QVariantMap a = entry(QStringLiteral("/log"), QStringLiteral("ka"), 7);
        const QVariantMap b = entry(QStringLiteral("/log"), QStringLiteral("kb"), 8);
        const QVariantMap c = entry(QStringLiteral("/other"), QStringLiteral("ka"), 7);
        const QVariantList list { a, b, c };
        QCOMPARE(RecentDives::withoutDive(list, a), (QVariantList { b, c }));
        // The display list's item names the same dive with more fields, and a
        // numbered dive is its number (the key may have shifted with the zone).
        QVariantMap shown = entry(QStringLiteral("/log"), QStringLiteral("shifted"), 8);
        shown.insert(QStringLiteral("detail"), QStringLiteral("Site"));
        QCOMPARE(RecentDives::withoutDive(list, shown), (QVariantList { a, c }));
        // Not in the list, or nothing to name: the list as it was.
        QCOMPARE(RecentDives::withoutDive(list, entry(QStringLiteral("/log"), QStringLiteral("ka"), 9)), list);
        QCOMPARE(RecentDives::withoutDive(list, QVariantMap()), list);
        QVERIFY(RecentDives::withoutDive({}, a).isEmpty());
        // Unnumbered dives are told apart by their key.
        const QVariantMap u1 = entry(QStringLiteral("/u"), QStringLiteral("k1"), 0);
        const QVariantMap u2 = entry(QStringLiteral("/u"), QStringLiteral("k2"), 0);
        QCOMPARE(RecentDives::withoutDive({ u1, u2 }, u2), (QVariantList { u1 }));
    }

    void recentDivesDateLabel()
    {
        const QDateTime start(QDate(2026, 2, 28), QTime(9, 14, 5), QTimeZone::fromSecondsAheadOfUtc(-8 * 3600));
        QCOMPARE(RecentDives::dateLabel(start), QLocale().toString(start, QLocale::ShortFormat));
        QVERIFY(RecentDives::dateLabel(start) != RecentDives::dateLabel(start.toUTC()));      // not converted to another zone
        QVERIFY(!RecentDives::dateLabel(start).contains(QLatin1String("2026-02-28T")));      // not the ISO form
        QCOMPARE(RecentDives::dateLabel(QDateTime()), QString());
    }

    void recentDivesForDisplay()
    {
        QTemporaryFile here(QDir::tempPath() + QStringLiteral("/recent dive été_XXXXXX.ssrf"));
        QVERIFY(here.open());
        const QString gone = here.fileName() + QStringLiteral(".gone");
        const QDateTime start(QDate(2026, 2, 28), QTime(9, 14, 5), QTimeZone::fromSecondsAheadOfUtc(-8 * 3600));
        QVariantList list;
        list << QVariantMap { { QStringLiteral("path"), here.fileName() }, { QStringLiteral("name"), QStringLiteral("Dive #443") },
                              { QStringLiteral("site"), QStringLiteral("Monastery Beach") },
                              { QStringLiteral("start"), start.toString(Qt::ISODate) } }
             << QVariantMap { { QStringLiteral("path"), gone }, { QStringLiteral("name"), QString() } }
             << QVariantMap();                                   // no path: not shown
        const QVariantList shown = RecentDives::forDisplay(list);
        QCOMPARE(shown.size(), 2);
        const QVariantMap first = shown.at(0).toMap();
        QCOMPARE(first.value(QStringLiteral("name")).toString(), QStringLiteral("Dive #443"));
        QCOMPARE(first.value(QStringLiteral("available")).toBool(), true);
        // Site, the date as the dive computer showed it (its own zone), file name.
        QCOMPARE(first.value(QStringLiteral("detail")).toString(),
                 QStringLiteral("Monastery Beach · ") + QLocale().toString(start, QLocale::ShortFormat)
                     + QStringLiteral(" · ") + QFileInfo(here.fileName()).fileName());
        // The one-line form (a menu item): site and date, no file name ...
        QCOMPARE(first.value(QStringLiteral("summary")).toString(),
                 QStringLiteral("Monastery Beach · ") + QLocale().toString(start, QLocale::ShortFormat));
        const QVariantMap second = shown.at(1).toMap();
        QCOMPARE(second.value(QStringLiteral("available")).toBool(), false);
        QCOMPARE(second.value(QStringLiteral("detail")).toString(), QFileInfo(gone).fileName());
        // ... unless the file name is all there is.
        QCOMPARE(second.value(QStringLiteral("summary")).toString(), QFileInfo(gone).fileName());
    }
};

QTEST_GUILESS_MAIN(CoreUtilsTest)
#include "core_utils_test.moc"
