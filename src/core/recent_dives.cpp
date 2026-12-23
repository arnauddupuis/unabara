#include "include/core/recent_dives.h"

#include "include/core/dive_data.h"

#include <QDateTime>
#include <QFileInfo>
#include <QLocale>
#include <QStringList>

namespace RecentDives {

QVariantMap entryFor(const DiveData* dive)
{
    if (!dive || dive->sourceFile().isEmpty())
        return {};
    QVariantMap entry;
    entry.insert(QStringLiteral("path"), dive->sourceFile());
    entry.insert(QStringLiteral("diveKey"), dive->sessionKey());
    entry.insert(QStringLiteral("diveNumber"), dive->diveNumber());
    entry.insert(QStringLiteral("name"), dive->diveName());
    entry.insert(QStringLiteral("site"), dive->diveSiteName());
    // With its UTC offset, so the date reads as on the dive computer
    // whatever time zone the list is shown in.
    entry.insert(QStringLiteral("start"),
                 dive->startTime().isValid() ? dive->startTime().toString(Qt::ISODate) : QString());
    return entry;
}

bool sameDive(const QVariantMap& a, const QVariantMap& b)
{
    if (a.value(QStringLiteral("path")).toString() != b.value(QStringLiteral("path")).toString())
        return false;
    // Within one file a dive number names one dive. The key alone would
    // not do: a log without time zones gives the same dive another key
    // under another system time zone, and the list would hold it twice.
    const int numberA = a.value(QStringLiteral("diveNumber")).toInt();
    const int numberB = b.value(QStringLiteral("diveNumber")).toInt();
    if (numberA > 0 || numberB > 0)
        return numberA == numberB;
    return a.value(QStringLiteral("diveKey")).toString() == b.value(QStringLiteral("diveKey")).toString();
}

QVariantList withEntry(const QVariantList& list, const QVariantMap& entry)
{
    if (entry.value(QStringLiteral("path")).toString().isEmpty())
        return list;
    QVariantList result;
    result.append(entry);
    for (const QVariant& item : list) {
        if (result.size() >= kMaxEntries)
            break;
        const QVariantMap other = item.toMap();
        if (other.value(QStringLiteral("path")).toString().isEmpty() || sameDive(other, entry))
            continue;
        result.append(other);
    }
    return result;
}

QVariantList withoutMissing(const QVariantList& list)
{
    QVariantList result;
    for (const QVariant& item : list) {
        const QString path = item.toMap().value(QStringLiteral("path")).toString();
        if (!path.isEmpty() && QFileInfo(path).isFile())
            result.append(item);
    }
    return result;
}

QVariantList withoutDive(const QVariantList& list, const QVariantMap& entry)
{
    QVariantList result;
    for (const QVariant& item : list) {
        if (!sameDive(item.toMap(), entry))
            result.append(item);
    }
    return result;
}

QString dateLabel(const QDateTime& start)
{
    return start.isValid() ? QLocale().toString(start, QLocale::ShortFormat) : QString();
}

QVariantList forDisplay(const QVariantList& list)
{
    QVariantList result;
    for (const QVariant& item : list) {
        QVariantMap entry = item.toMap();
        const QString path = entry.value(QStringLiteral("path")).toString();
        if (path.isEmpty())
            continue;
        QStringList parts;
        const QString site = entry.value(QStringLiteral("site")).toString();
        if (!site.isEmpty())
            parts << site;
        const QDateTime start = QDateTime::fromString(entry.value(QStringLiteral("start")).toString(), Qt::ISODate);
        if (start.isValid())
            parts << dateLabel(start);
        // One line for a menu item: what tells the dive (site, date); the
        // file name only when there is neither.
        entry.insert(QStringLiteral("summary"),
                     parts.isEmpty() ? QFileInfo(path).fileName() : parts.join(QStringLiteral(" · ")));
        parts << QFileInfo(path).fileName();
        entry.insert(QStringLiteral("detail"), parts.join(QStringLiteral(" · ")));
        entry.insert(QStringLiteral("available"), QFileInfo::exists(path));
        result.append(entry);
    }
    return result;
}

} // namespace RecentDives
