#ifndef LOG_PARSER_H
#define LOG_PARSER_H

#include <QFile>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

#include "include/core/dive_data.h"
#include "include/core/format_parsers/idive_log_format_parser.h"

class LogParser : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)

public:
    explicit LogParser(QObject *parent = nullptr);
    ~LogParser() override;

    Q_INVOKABLE bool importFile(const QString &filePath);
    Q_INVOKABLE bool importDive(const QString &filePath, int diveNumber);
    Q_INVOKABLE QList<QString> getDiveList(const QString &filePath);
    // Load ONE dive of a log again, as a recent-dives entry names it (see
    // recent_dives.h): the dive of `filePath` whose DiveData::sessionKey()
    // is `diveKey`; failing that (an undated dive, or a log read under
    // another time zone) the only one numbered `diveNumber`; a file that
    // holds a single dive gives that dive. Emits
    // diveImported() for it and nothing else — never multipleImported(), so
    // no selection dialog (this runs at start-up). When the file is gone or
    // no longer holds the dive: false, with lastError / errorOccurred().
    Q_INVOKABLE bool reopenDive(const QString &filePath, const QString &diveKey, int diveNumber);
    // Which of `dives` the rule above picks, or -1.
    static int indexOfDive(const QList<DiveData*> &dives, const QString &diveKey, int diveNumber);

    QString lastError() const { return m_lastError; }
    bool isBusy() const { return m_busy; }

signals:
    void diveImported(DiveData* dive);
    void multipleImported(QList<DiveData*> dives);
    void errorOccurred(const QString &error);
    void busyChanged();

private:
    IDiveLogFormatParser *selectParser(QFile &file);
    // Open `filePath`, pick its parser and parse every dive into `dives`,
    // each stamped with the file as its source. On failure: false, with
    // m_lastError set and errorOccurred() emitted, `dives` empty. The
    // caller holds m_busy.
    bool parseAll(const QString &filePath, QList<DiveData*> &dives);

    std::vector<std::unique_ptr<IDiveLogFormatParser>> m_parsers;
    QString m_lastError;
    bool m_busy;
};

#endif // LOG_PARSER_H
