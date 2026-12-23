#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QObject>
#include <QString>
#include <QList>
#include <QUrl>
#include <QVariantList>
#include "include/core/dive_data.h"

class MainWindow : public QObject
{
    Q_OBJECT
    
    Q_PROPERTY(DiveData* currentDive READ currentDive WRITE setCurrentDive NOTIFY currentDiveChanged)
    Q_PROPERTY(bool hasActiveDive READ hasActiveDive NOTIFY currentDiveChanged)
    
public:
    explicit MainWindow(QObject *parent = nullptr);
    ~MainWindow();
    
    // Dive management
    DiveData* currentDive() const { return m_currentDive; }
    void setCurrentDive(DiveData* dive);
    bool hasActiveDive() const { return m_currentDive != nullptr; }
    
    // File dialogs
    Q_INVOKABLE QString openFileDialog(const QString &title, const QString &filter);
    Q_INVOKABLE QString saveFileDialog(const QString &title, const QString &filter);
    Q_INVOKABLE QString selectDirectoryDialog(const QString &title);
    
    // UI actions
    Q_INVOKABLE void showAboutDialog();
    Q_INVOKABLE void showPreferencesDialog();
    Q_INVOKABLE void exitApplication();
    
    // Helper functions
    Q_INVOKABLE QString urlToLocalFile(const QString &urlString);
    // Inverse of urlToLocalFile for dialogs' currentFolder/currentFile: never
    // build "file://" + path by hand — on Windows "file://C:/x" parses the
    // drive letter as a host.
    Q_INVOKABLE QUrl localFileToUrl(const QString &path);
    Q_INVOKABLE void revealInFileManager(const QString &path);
    // The platform's text for a standard shortcut (QKeySequence::StandardKey,
    // StandardKey.* in QML), e.g. "Ctrl+Z" — for tooltips. A QML Shortcut's
    // nativeText is empty when it binds `sequences` (all of a key's
    // bindings), and `sequence:` warns for keys with several bindings.
    // The first (preferred) binding; "" when the platform has none.
    Q_INVOKABLE QString standardShortcutText(int standardKey) const;

    
public slots:
    void onDiveImported(DiveData* dive);
    void onMultipleDivesImported(QList<DiveData*> dives);
    void onDiveSelected(DiveData* dive);
    
    Q_INVOKABLE void selectDiveByIndex(int index);

    // The recent-dives list (config.recentDives) as the "Quick import" list
    // shows it: see RecentDives::forDisplay().
    Q_INVOKABLE QVariantList describeRecentDives(const QVariantList &dives) const;

    // Drop from config.recentDives the entries whose log file is gone (see
    // RecentDives::withoutMissing()). Writes nothing when none is.
    Q_INVOKABLE void forgetMissingRecentDives();

    // Drop from config.recentDives the dive `entry` names (see
    // RecentDives::withoutDive()): it has just failed to reopen.
    Q_INVOKABLE void forgetRecentDive(const QVariantMap &entry);
    
signals:
    void currentDiveChanged();
    void exportRequested(const QString &path);
    void multipleDivesFound(QVariantList dives);
    
private:
    DiveData* m_currentDive;
    QList<DiveData*> m_availableDives;
    QList<DiveData*> m_pendingDiveSelection;
};

#endif // MAIN_WINDOW_H