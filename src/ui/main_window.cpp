#include "include/ui/main_window.h"
#include "include/generators/overlay_image_provider.h"
#include "include/generators/profile_image_provider.h"
#include "include/core/recent_dives.h"
#include "include/core/config.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QFileInfo>
#include <QKeySequence>
#include <QDebug>

MainWindow::MainWindow(QObject *parent)
    : QObject(parent)
    , m_currentDive(nullptr)
{
}

MainWindow::~MainWindow()
{
    // Clean up any dive data objects we've created
    qDeleteAll(m_availableDives);
    // ...and the dives of a selection that was never made (they join
    // m_availableDives only once a dive of theirs is chosen).
    qDeleteAll(m_pendingDiveSelection);
}

void MainWindow::setCurrentDive(DiveData* dive)
{
    if (m_currentDive != dive) {
        m_currentDive = dive;
        
        // Update the global image providers with the new dive
        extern OverlayImageProvider* g_imageProvider;
        if (g_imageProvider) {
            g_imageProvider->setCurrentDive(dive);
        }
        extern ProfileImageProvider* g_profileImageProvider;
        if (g_profileImageProvider) {
            g_profileImageProvider->setCurrentDive(dive);
        }

        emit currentDiveChanged();
    }
}

QString MainWindow::openFileDialog(const QString &title, const QString &filter)
{
    return QFileDialog::getOpenFileName(nullptr, title, QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), filter);
}

QString MainWindow::saveFileDialog(const QString &title, const QString &filter)
{
    return QFileDialog::getSaveFileName(nullptr, title, QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), filter);
}

QString MainWindow::selectDirectoryDialog(const QString &title)
{
    return QFileDialog::getExistingDirectory(nullptr, title, QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
}

void MainWindow::showAboutDialog()
{
    QMessageBox::about(nullptr, tr("About Unabara"),
                       tr("Unabara - Dive Telemetry Overlay\n"
                          "Version 0.1\n\n"
                          "A tool for creating telemetry overlays for scuba diving videos."));
}

void MainWindow::showPreferencesDialog()
{
    // This would be implemented to show a preferences dialog
    // For now it's just a placeholder
}

void MainWindow::exitApplication()
{
    QCoreApplication::quit();
}

QString MainWindow::standardShortcutText(int standardKey) const
{
    const QList<QKeySequence> bindings =
        QKeySequence::keyBindings(static_cast<QKeySequence::StandardKey>(standardKey));
    return bindings.isEmpty() ? QString() : bindings.first().toString(QKeySequence::NativeText);
}

QString MainWindow::urlToLocalFile(const QString &urlString)
{
    QUrl url(urlString);
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    return urlString;
}

QUrl MainWindow::localFileToUrl(const QString &path)
{
    if (path.isEmpty()) {
        return QUrl();
    }
    return QUrl::fromLocalFile(path);
}

void MainWindow::revealInFileManager(const QString &path)
{
    // Opens the directory containing `path` (or `path` itself if it is a
    // directory) in the platform file manager. QUrl::fromLocalFile handles
    // the Windows drive-letter form correctly, unlike "file://" + path.
    if (path.isEmpty()) {
        // QFileInfo("").absolutePath() is the working directory — not
        // something the user asked to see
        qWarning() << "revealInFileManager: empty path";
        return;
    }
    QFileInfo info(path);
    QString dir = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void MainWindow::onDiveImported(DiveData* dive)
{
    if (!dive) {
        qDebug() << "MainWindow::onDiveImported - Received nullptr dive";
        return;
    }
    
    qDebug() << "MainWindow::onDiveImported - Received dive:" << dive->diveName();
    
    // Add the dive to our list of available dives
    m_availableDives.append(dive);
    
    // Set it as the current dive
    setCurrentDive(dive);
    
    qDebug() << "Dive set as current, name:" << m_currentDive->diveName()
             << "duration:" << m_currentDive->durationSeconds() << "seconds"
             << "max depth:" << m_currentDive->maxDepth() << "meters";
}

void MainWindow::onMultipleDivesImported(QList<DiveData*> dives)
{
    if (dives.isEmpty()) {
        qDebug() << "MainWindow::onMultipleDivesImported - Received empty dive list";
        return;
    }
    
    qDebug() << "MainWindow::onMultipleDivesImported - Received" << dives.size() << "dives";
    
    // Store the dives for selection. A selection still pending was never
    // made (its dialog was cancelled, or this log arrived first): those
    // dives were handed to nobody else and are never the current dive, so
    // they end here.
    qDeleteAll(m_pendingDiveSelection);
    m_pendingDiveSelection = dives;
    
    // Convert to QVariantList for QML
    QVariantList diveVariants;
    for (int i = 0; i < dives.size(); ++i) {
        DiveData* dive = dives[i];
        QVariantMap diveMap;
        diveMap["index"] = i;  // Store the index instead of pointer
        diveMap["diveNumber"] = dive->diveNumber();
        diveMap["diveName"] = dive->diveName();
        diveMap["startTime"] = dive->startTime();
        // The date as the dialog shows it: formatted here, in the dive's
        // own zone (a JS Date would show the system's).
        diveMap["startText"] = RecentDives::dateLabel(dive->startTime());
        diveMap["location"] = dive->location();
        diveMap["diveSiteName"] = dive->diveSiteName();
        diveMap["diveSiteId"] = dive->diveSiteId();
        diveMap["durationSeconds"] = dive->durationSeconds();
        diveMap["maxDepth"] = dive->maxDepth();
        diveVariants.append(diveMap);
    }
    
    // Signal QML to show the selection dialog
    emit multipleDivesFound(diveVariants);
}

void MainWindow::onDiveSelected(DiveData* dive)
{
    if (!dive) {
        qDebug() << "MainWindow::onDiveSelected - Received nullptr dive";
        return;
    }
    
    qDebug() << "MainWindow::onDiveSelected - User selected dive:" << dive->diveName();
    
    // Set it as the current dive
    setCurrentDive(dive);
    
    qDebug() << "Selected dive set as current, name:" << m_currentDive->diveName()
             << "duration:" << m_currentDive->durationSeconds() << "seconds"
             << "max depth:" << m_currentDive->maxDepth() << "meters";
}

QVariantList MainWindow::describeRecentDives(const QVariantList &dives) const
{
    return RecentDives::forDisplay(dives);
}

void MainWindow::forgetMissingRecentDives()
{
    Config *config = Config::instance();
    config->setRecentDives(RecentDives::withoutMissing(config->recentDives()));
}

void MainWindow::forgetRecentDive(const QVariantMap &entry)
{
    Config *config = Config::instance();
    config->setRecentDives(RecentDives::withoutDive(config->recentDives(), entry));
}

void MainWindow::selectDiveByIndex(int index)
{
    if (index < 0 || index >= m_pendingDiveSelection.size()) {
        qDebug() << "MainWindow::selectDiveByIndex - Invalid index:" << index;
        return;
    }
    
    DiveData* selectedDive = m_pendingDiveSelection[index];
    
    // Add all pending dives to available dives list
    m_availableDives.append(m_pendingDiveSelection);
    
    // Clear the pending selection
    m_pendingDiveSelection.clear();
    
    // Set the selected dive as current
    onDiveSelected(selectedDive);
}