#include "include/export/image_export.h"
#include "include/export/export_math.h"
#include <QDir>
#include <QCoreApplication>
#include <QDebug>

ImageExporter::ImageExporter(QObject *parent)
    : QObject(parent)
    , m_frameRate(10.0)  // Default 10 frames per second
    , m_progress(0)
    , m_busy(false)
    , m_cancelRequested(false)
{
    // m_exportPath is the directory frames are written to: main.qml points it
    // at the per-dive sub-directory returned by createDefaultExportDir()
    // before each export. m_baseDirectory (what that subfolder is created
    // under) is bound from QML — the exporter never touches the settings
    // store itself. No directory is created here.

    // The remaining-time line follows the run, through the one signal every
    // start and every end (finished, failed, cancelled) emits: the clock
    // starts and the line reads "estimating" when a run begins, and the
    // line empties when it is over, however it ended.
    connect(this, &ImageExporter::busyChanged, this, [this] {
        if (m_busy)
            m_runClock.start();
        setRemainingText(m_busy ? ExportMath::remainingTimeText(-1) : QString());
    });
}

void ImageExporter::setRemainingText(const QString &text)
{
    if (m_remainingText != text) {
        m_remainingText = text;
        emit remainingTextChanged();
    }
}

void ImageExporter::setExportPath(const QString &path)
{
    if (m_exportPath != path) {
        m_exportPath = path;
        emit exportPathChanged();
    }
}

void ImageExporter::setBaseDirectory(const QString &path)
{
    if (m_baseDirectory != path) {
        m_baseDirectory = path;
        emit baseDirectoryChanged();
    }
}

void ImageExporter::setFrameRate(double fps)
{
    if (m_frameRate != fps) {
        m_frameRate = fps;
        emit frameRateChanged();
    }
}

bool ImageExporter::exportImages(DiveData* dive, QObject* generator)
{
    if (!dive || !generator) {
        emit exportError(tr("Invalid dive data or generator"));
        return false;
    }

    // Export the full dive
    return exportImageRange(dive, generator, 0, dive->durationSeconds());
}

bool ImageExporter::exportImageRange(DiveData* dive, QObject* generator,
                                     double startTime, double endTime)
{
    if (m_busy) {
        emit exportError(tr("Already exporting images"));
        return false;
    }

    IFrameGenerator* gen = dynamic_cast<IFrameGenerator*>(generator);
    if (!dive || !gen) {
        emit exportError(tr("Invalid dive data or generator"));
        return false;
    }

    // An empty path would make QDir resolve to the working directory: frames
    // would land there and a cancellation's cleanup would delete files from —
    // and try to rmdir — whatever directory the app was launched in.
    if (!ExportMath::isValidExportPath(m_exportPath)) {
        emit exportError(tr("No export directory is set"));
        return false;
    }

    m_busy = true;
    m_cancelRequested = false;
    emit busyChanged();

    // Capture the destination for the whole run: the exportPath property is
    // writable from QML and the loop below pumps the event loop, so a
    // mid-run write must not redirect later frames — or the cancellation
    // cleanup — to a different directory.
    const QString exportDir = m_exportPath;

    // Create the export directory if it doesn't exist
    QDir dir(exportDir);
    if (!dir.exists() && !dir.mkpath(".")) {
        emit exportError(tr("Failed to create export directory: %1").arg(exportDir));
        m_busy = false;
        emit busyChanged();
        return false;
    }

    // A new run starts at 0: the progress dialog opens on exportStarted and
    // would show the last run's 100 % until the first frame is written.
    m_progress = 0;
    emit progressChanged();

    // Notify that export has started
    emit exportStarted();

    // Let the generator stage any export-only state (IFrameGenerator
    // contract; currently a no-op for both generators).
    gen->beginExport();

    // Calculate the number of frames to generate. The loop below always
    // writes at least one frame (i == 0, time == startTime), so never let a
    // sub-frame range divide the progress by zero.
    // Captured once, like the destination directory: the per-frame
    // processEvents() below could otherwise observe a mid-run
    // setFrameRate() and shift every later frame's timestamp.
    const double fps = m_frameRate;
    int totalFrames = ExportMath::totalFrames(startTime, endTime, fps);
    int processedFrames = 0;
    // Exactly the files this run writes — cancellation cleanup removes these
    // and nothing else (never a name pattern, which could hit files from an
    // earlier export into the same directory).
    QStringList framesWritten;
    // Lazily built on the first pre-dive frame, reused for all of them.
    QImage transparentFrame;

    qDebug() << "Exporting images from" << startTime << "to" << endTime
             << "at" << fps << "fps (" << totalFrames << "frames)";

    // Generate and save images. Integer frame loop (ExportMath::frameTime):
    // frame i's timestamp is computed by multiplication, so the frame count
    // is exactly totalFrames — a float-accumulated `t += 1/fps` loop drifted
    // into N or N+1 frames depending on the range's absolute values.
    for (int i = 0; i < totalFrames; ++i) {
        const double time = ExportMath::frameTime(startTime, i, fps);
        QImage overlay;
        if (ExportMath::isPreDiveTime(time)) {
            // Pre-dive frame (ExportMath::isPreDiveTime; mirrored in
            // VideoExporter::exportVideo/streamFrames): never call the
            // generator — dataAtTime would clamp to sample 0 and burn a
            // frozen t=0 overlay — write a fully transparent frame of the
            // run's size instead, so frame count and naming stay exact.
            // One cached image for the run; its size comes from a single
            // sizing render at t = 0 (the generators render at a fixed
            // template resolution per run).
            if (transparentFrame.isNull()) {
                const QImage sizing = gen->generate(dive, 0.0);
                if (!sizing.isNull()) {
                    transparentFrame = QImage(sizing.size(), QImage::Format_ARGB32);
                    transparentFrame.fill(Qt::transparent);
                }
            }
            overlay = transparentFrame;
        } else {
            // Generate the frame for this time point
            overlay = gen->generate(dive, time);
        }

        if (overlay.isNull()) {
            qWarning() << "Failed to generate frame at time:" << time;
            continue;
        }

        // Create a filename with the frame number
        const QString fileName = ExportMath::frameFileName(processedFrames);
        QString filePath = QDir(exportDir).filePath(fileName);

        // Save the image
        if (!overlay.save(filePath, "PNG")) {
            gen->endExport();
            // A failed run leaves no partial sequence behind, same contract
            // as cancellation: remove exactly the files this run recorded
            // (the failed name itself is NOT recorded — whatever sits at
            // that path is not provably ours, so it is never deleted).
            ExportMath::removeWrittenFiles(exportDir, framesWritten);
            emit exportError(tr("Failed to save image: %1").arg(filePath));
            m_busy = false;
            emit busyChanged();
            return false;
        }
        framesWritten.append(fileName);

        // Update progress
        processedFrames++;
        const int percent = (processedFrames * 100) / totalFrames;
        const bool newPercent = percent != m_progress;
        m_progress = percent;
        emit progressChanged();
        // The estimate is refreshed at each new percent (ExportMath gives
        // none while too little is done).
        if (newPercent) {
            setRemainingText(ExportMath::remainingTimeText(
                ExportMath::remainingSeconds(m_runClock.elapsed(), processedFrames, totalFrames)));
        }

        // Process events to keep UI responsive
        QCoreApplication::processEvents();

        // The Cancel button's click is delivered by the processEvents() call
        // above; cancelExport() runs there and sets the flag we poll here.
        if (m_cancelRequested) {
            gen->endExport();
            ExportMath::removeWrittenFiles(exportDir, framesWritten);
            m_busy = false;
            emit busyChanged();
            emit exportCancelled();
            return false;
        }
    }

    gen->endExport();

    // Export completed successfully
    m_progress = 100;
    emit progressChanged();

    m_busy = false;
    emit busyChanged();
    emit exportFinished(true, exportDir);

    return true;
}

void ImageExporter::cancelExport()
{
    if (m_busy) {
        m_cancelRequested = true;
    }
}

QString ImageExporter::createDefaultExportDir(DiveData* dive,
                                              const QString &videoFilePath,
                                              const QString &contentType)
{
    if (!dive) {
        return QString();
    }

    // Create a unique directory for this dive under the QML-bound base
    // directory (not m_exportPath: main.qml points that at the created
    // sub-directory for the frame writer, so using it as the base would nest
    // every subsequent export one level deeper).
    if (!ExportMath::isValidExportPath(m_baseDirectory)) {
        qWarning() << "createDefaultExportDir: no base directory set";
        return QString();
    }
    // Never reuse an existing directory: a re-export into it would overwrite
    // frames in place and, when shorter than the earlier run, leave a mixed
    // sequence behind.
    QString dirName = ExportMath::exportBaseName(dive, videoFilePath, contentType);
    QString path = ExportMath::uniqueDestination(m_baseDirectory, dirName);

    QDir dir;
    if (!dir.mkpath(path)) {
        qWarning() << "Failed to create directory:" << path;
        return QString();
    }

    return path;
}