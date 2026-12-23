#ifndef RECENT_DIVES_H
#define RECENT_DIVES_H

#include <QDateTime>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class DiveData;

// The list of recently opened dives ("Quick import", and the dive reopened
// at start-up). Pure functions over plain QVariant data: Config only stores
// the list (recent/dives), main.cpp records a dive when it becomes current,
// LogParser::reopenDive() loads an entry again.
//
// An entry names a dive by its log file AND by which dive of that file it
// is: `path` (absolute), `diveKey` (DiveData::sessionKey(), the dive's start
// instant — the key clip sessions use — or "" for an undated dive) and
// `diveNumber`. `name`, `site` and `start` (ISO 8601, with the dive's UTC
// offset) are what the list shows without parsing the log again.
namespace RecentDives {

// How many entries the list keeps.
constexpr int kMaxEntries = 5;

// The entry for `dive`, or an empty map when it has no source file (a dive
// not read from a log cannot be reopened).
QVariantMap entryFor(const DiveData* dive);

// `list` with `entry` first: an older entry for the same dive is dropped,
// the result capped at kMaxEntries. An empty entry leaves the list alone.
QVariantList withEntry(const QVariantList& list, const QVariantMap& entry);

// True when both entries name the same dive of the same file: the same
// dive number, or for unnumbered dives the same key.
bool sameDive(const QVariantMap& a, const QVariantMap& b);

// `list` without the entries whose log file is not there now (and without
// what is not an entry). A dive whose file is gone cannot be reopened, so it
// leaves the list: at start-up, and when an open has just failed. Nothing
// missing: the result equals `list`.
QVariantList withoutMissing(const QVariantList& list);

// `list` without `entry`'s dive (see sameDive()): a dive that could not be
// reopened — its file is there but no longer holds it, or cannot be read —
// leaves the list, or every start would fail on it again. `entry` may carry
// more fields than the stored ones (the display list's). Not in the list:
// the result equals `list`.
QVariantList withoutDive(const QVariantList& list, const QVariantMap& entry);

// A dive's start as every list that names a dive shows it (Quick import,
// the Import menu, the Select Dive dialog): the locale's short date and
// time, in the dive's own zone — as the dive computer showed it. "" for an
// invalid date.
QString dateLabel(const QDateTime& start);

// The list as the UI shows it: each entry plus `detail` (site, date, file
// name — whatever is known, joined), `summary` (site and date only, for a
// one-line menu item; the file name when there is neither) and `available`
// (the file exists now — false only for a file that went away since the
// list was last cleaned, see withoutMissing()).
QVariantList forDisplay(const QVariantList& list);

} // namespace RecentDives

#endif // RECENT_DIVES_H
