#include "include/ui/timeline.h"
#include "include/core/units.h"
#include "include/core/clip_list_model.h"
#include "include/core/video_clip.h"
#include "include/generators/overlay_image_provider.h"
#include "include/generators/profile_image_provider.h"
#include <QDebug>
#include <QVariantList>
#include <QVariantMap>
#include <cmath>
#include <algorithm>

Timeline::Timeline(QObject *parent)
    : QObject(parent)
    , m_diveData(nullptr)
    , m_currentTime(0.0)
    , m_startTime(0.0)
    , m_endTime(0.0)
    , m_zoomFactor(1.0)
{
}

void Timeline::setClipModel(ClipListModel* model)
{
    if (m_clipModel == model)
        return;

    if (m_clipModel)
        disconnect(m_clipModel, nullptr, this, nullptr);

    m_clipModel = model;

    if (m_clipModel) {
        // Active-clip switches (add/remove/activate) move the whole facade.
        connect(m_clipModel, &ClipListModel::activeIndexChanged,
                this, &Timeline::refreshActiveClip);
    }

    emit clipModelChanged();
    refreshActiveClip();
}

VideoClip* Timeline::activeClip() const
{
    return m_clipModel ? m_clipModel->activeClip() : nullptr;
}

void Timeline::refreshActiveClip()
{
    VideoClip* clip = activeClip();

    if (clip != m_facadeClip) {
        if (m_facadeClip)
            disconnect(m_facadeClip, nullptr, this, nullptr);
        m_facadeClip = clip;
        if (clip) {
            // Re-emit the clip's own change signals as the facade NOTIFYs so
            // existing QML bindings keep reacting, whichever path (facade
            // write, timecode auto-sync, camera profile, PR A3 restore)
            // changed the clip.
            connect(clip, &VideoClip::syncOffsetChanged,
                    this, &Timeline::videoOffsetChanged);
            connect(clip, &VideoClip::probeDataChanged,
                    this, &Timeline::videoDurationChanged);
        }
        emit activeClipChanged();
    }

    // The clip (or the model) changed, so every facade value may have.
    // Re-emitting on a same-value no-op only re-evaluates a few bindings.
    emit videoPathChanged();
    emit videoOffsetChanged();
    emit videoDurationChanged();
}

double Timeline::videoOffset() const
{
    const VideoClip* clip = activeClip();
    return clip ? clip->syncOffset() : 0.0;
}

QString Timeline::videoPath() const
{
    const VideoClip* clip = activeClip();
    return clip ? clip->path() : QString();
}

double Timeline::videoDuration() const
{
    // VideoClip uses -1 for "unknown"; the historical facade value for
    // "no duration yet" was 0 (what the zone paint and export dialog gate on).
    const VideoClip* clip = activeClip();
    return (clip && clip->durationSeconds() > 0.0) ? clip->durationSeconds() : 0.0;
}

namespace {

// The Quick image providers draw every "preview/" request at the time they
// were last told here (the URL carries none). EVERY write of m_currentTime
// must go through this, or the previews lag behind the cursor.
void tellImageProviders(double time)
{
    if (g_imageProvider)
        g_imageProvider->setCurrentTime(time);
    if (g_profileImageProvider)
        g_profileImageProvider->setCurrentTime(time);
}

} // namespace

void Timeline::setDiveData(DiveData* data)
{
    if (m_diveData != data) {
        m_diveData = data;
        
        // Reset timeline view when setting new data
        if (m_diveData) {
            m_currentTime = 0.0;
            m_startTime = 0.0;
            m_endTime = m_diveData->durationSeconds();
            m_zoomFactor = 1.0;
        } else {
            m_currentTime = 0.0;
            m_startTime = 0.0;
            m_endTime = 0.0;
            m_zoomFactor = 1.0;
        }
        // The cursor went back to 0 without passing through setCurrentTime():
        // the providers would otherwise draw the new dive at the previous
        // dive's cursor time until the cursor moves.
        tellImageProviders(m_currentTime);

        emit diveDataChanged();
        emit currentTimeChanged();
        emit viewRangeChanged();
        emit zoomFactorChanged();
        emit metricsChanged();
    }
}

void Timeline::setCurrentTime(double time)
{
    if (m_diveData) {
        // Round to milliseconds (3 decimals) for consistency across all components
        // This prevents precision mismatch between main preview and interactive preview
        time = roundToMilliseconds(time);

        // Ensure time is within valid range
        time = std::max(0.0, std::min(time, static_cast<double>(m_diveData->durationSeconds())));

        if (m_currentTime != time) {
            m_currentTime = time;
            ensureTimeIsVisible(time);

            tellImageProviders(time);

            emit currentTimeChanged();
        }
    }
}

void Timeline::setStartTime(double time)
{
    if (m_diveData) {
        // Ensure the start time is valid
        time = std::max(0.0, std::min(time, m_endTime - 1.0));
        
        if (m_startTime != time) {
            m_startTime = time;
            emit viewRangeChanged();
        }
    }
}

void Timeline::setEndTime(double time)
{
    if (m_diveData) {
        // Ensure the end time is valid
        double maxDuration = static_cast<double>(m_diveData->durationSeconds());
        time = std::max(m_startTime + 1.0, std::min(time, maxDuration));
        
        if (m_endTime != time) {
            m_endTime = time;
            emit viewRangeChanged();
        }
    }
}

void Timeline::setZoomFactor(double factor)
{
    // Limit zoom factor to reasonable range
    factor = std::max(0.1, std::min(factor, 10.0));
    
    if (m_zoomFactor != factor) {
        m_zoomFactor = factor;
        updateViewRange();
        emit zoomFactorChanged();
    }
}

void Timeline::setVideoOffset(double offset)
{
    VideoClip* clip = activeClip();
    if (!clip) {
        qWarning() << "Timeline::setVideoOffset: no active clip — write dropped";
        return;
    }
    if (clip->syncOffset() != offset) {
        // A facade write is a user sync gesture (zone drag, SpinBox, nudge,
        // dive-time field) → the clip is now manually synced. The NOTIFY
        // re-emission arrives via the syncOffsetChanged connection.
        clip->setSyncOffset(offset);
        clip->setSyncSource(VideoClip::Manual);
    }
}

void Timeline::setVideoPath(const QString &path)
{
    // A clip's path is immutable; clips are created/activated through the
    // ClipListModel (clipList.addClips / setActiveIndex). The facade only
    // tolerates a redundant write of the current value.
    VideoClip* clip = activeClip();
    if (clip && clip->path() == path)
        return;
    qWarning() << "Timeline::setVideoPath is a facade over the active clip —"
               << "use the clip model to add/activate clips; write of"
               << path << "dropped";
}

void Timeline::setVideoDuration(double duration)
{
    VideoClip* clip = activeClip();
    if (!clip) {
        qWarning() << "Timeline::setVideoDuration: no active clip — write dropped";
        return;
    }
    // Only positive durations carry information. Dropping the rest keeps a
    // known duration intact AND never overwrites the clip's -1 "never
    // probed" sentinel with a known 0 — the facade reads non-positive as 0
    // anyway, and the full VideoClip::toVariantMap() (reserved for a
    // future project file; video/clipStates strips duration) keeps the
    // "unknown" vs "known 0" distinction meaningful.
    if (duration <= 0.0)
        return;
    clip->setDurationSeconds(duration);
}

QString Timeline::formatDepth(double meters, int unitSystem) const
{
    return Units::formatDepthValue(meters, static_cast<Units::UnitSystem>(unitSystem));
}

QString Timeline::formatTemperature(double celsius, int unitSystem) const
{
    const auto system = static_cast<Units::UnitSystem>(unitSystem);
    return Units::formatTemperature(celsius, system) + QLatin1Char(' ') + Units::temperatureUnit(system);
}

QString Timeline::formatPressure(double bar, int unitSystem) const
{
    return Units::formatPressureValue(bar, static_cast<Units::UnitSystem>(unitSystem));
}

QVariantList Timeline::depthAxisTicks(int unitSystem) const
{
    const auto system = static_cast<Units::UnitSystem>(unitSystem);
    QVariantList ticks;
    for (int value : Units::depthAxisTicks(maxDepth(), system)) {
        QVariantMap tick;
        tick.insert(QStringLiteral("depth"), Units::depthToMeters(value, system));
        tick.insert(QStringLiteral("label"), QString::number(value) + QLatin1Char(' ') + Units::depthUnit(system));
        ticks << tick;
    }
    return ticks;
}

double Timeline::maxDepth() const
{
    if (m_diveData) {
        return m_diveData->maxDepth();
    }
    return 0.0;
}

void Timeline::zoomIn()
{
    setZoomFactor(m_zoomFactor * 1.2);
}

void Timeline::zoomOut()
{
    setZoomFactor(m_zoomFactor / 1.2);
}

void Timeline::resetZoom()
{
    setZoomFactor(1.0);
}

void Timeline::moveLeft()
{
    if (m_diveData) {
        // Move 20% of the visible range, or what is left before the dive's
        // start: the view moves whole and keeps its width (the setters'
        // clamps would otherwise pin one end and move the other).
        const double visibleRange = m_endTime - m_startTime;
        const double shift = std::min(visibleRange * 0.2, m_startTime);
        if (shift <= 0.0)
            return;
        // Start first: lowering it never meets the end's 1 s gap.
        const double newStart = m_startTime - shift;
        const double newEnd = m_endTime - shift;
        setStartTime(newStart);
        setEndTime(newEnd);
    }
}

void Timeline::moveRight()
{
    if (m_diveData) {
        // Mirror of moveLeft(): 20% of the visible range, or what is left
        // before the dive's end; the width never changes.
        const double visibleRange = m_endTime - m_startTime;
        const double duration = static_cast<double>(m_diveData->durationSeconds());
        const double shift = std::min(visibleRange * 0.2, duration - m_endTime);
        if (shift <= 0.0)
            return;
        // End first: raising it never meets the start's 1 s gap.
        const double newStart = m_startTime + shift;
        const double newEnd = m_endTime + shift;
        setEndTime(newEnd);
        setStartTime(newStart);
    }
}

void Timeline::goToStart()
{
    setCurrentTime(0.0);
}

void Timeline::goToEnd()
{
    if (m_diveData) {
        setCurrentTime(m_diveData->durationSeconds());
    }
}

QVariantList Timeline::getTimelineData(int numPoints)
{
    QVariantList result;
    
    if (!m_diveData || numPoints <= 0) {
        qDebug() << "Timeline::getTimelineData - No dive data or invalid numPoints:" << numPoints;
        return result;
    }
    
    qDebug() << "Timeline::getTimelineData - Getting data for dive:" << m_diveData->diveName()
             << "from" << m_startTime << "to" << m_endTime
             << "with" << numPoints << "points";
    
    // Get data points within the visible time range
    QVector<DiveDataPoint> rangeData = m_diveData->dataInRange(m_startTime, m_endTime);
    
    qDebug() << "Timeline::getTimelineData - Got" << rangeData.size() << "data points in range";
    
    // If we have fewer points than requested, just return all the points we have
    if (rangeData.size() <= numPoints) {
        for (const auto &point : rangeData) {
            QVariantMap pointMap;
            pointMap["timestamp"] = point.timestamp;
            pointMap["depth"] = point.depth;
            pointMap["temperature"] = point.temperature;
            // Use first tank's pressure (index 0) if available
            pointMap["pressure"] = point.getPressure(0);
            pointMap["ndl"] = point.ndl;
            pointMap["ceiling"] = point.ceiling;
            pointMap["o2percent"] = point.o2percent;
            result.append(pointMap);
        }
    } else {
        // We need to resample the data to get exactly numPoints
        double stepSize = static_cast<double>(rangeData.size()) / numPoints;
        
        for (int i = 0; i < numPoints; i++) {
            int index = static_cast<int>(i * stepSize);
            if (index >= rangeData.size()) {
                index = rangeData.size() - 1;
            }
            
            const DiveDataPoint &point = rangeData[index];
            QVariantMap pointMap;
            pointMap["timestamp"] = point.timestamp;
            pointMap["depth"] = point.depth;
            pointMap["temperature"] = point.temperature;
            // Use first tank's pressure (index 0) if available
            pointMap["pressure"] = point.getPressure(0);
            pointMap["ndl"] = point.ndl;
            pointMap["ceiling"] = point.ceiling;
            pointMap["o2percent"] = point.o2percent;
            result.append(pointMap);
        }
    }
    
    // Print the first few points for debugging
    if (!result.isEmpty()) {
        qDebug() << "Timeline::getTimelineData - First point:" 
                 << "time=" << result.first().toMap()["timestamp"].toDouble()
                 << "depth=" << result.first().toMap()["depth"].toDouble();
        
        if (result.size() > 1) {
            qDebug() << "Timeline::getTimelineData - Last point:" 
                     << "time=" << result.last().toMap()["timestamp"].toDouble()
                     << "depth=" << result.last().toMap()["depth"].toDouble();
        }
    } else {
        qDebug() << "Timeline::getTimelineData - No data points generated";
    }
    
    return result;
}

QVariantMap Timeline::getCurrentDataPoint() const
{
    QVariantMap result;
    
    if (m_diveData) {
        DiveDataPoint point = m_diveData->dataAtTime(m_currentTime);
        
        // Add all basic data
        result["timestamp"] = point.timestamp;
        result["depth"] = point.depth;
        result["temperature"] = point.temperature;
        result["ndl"] = point.ndl;
        result["ceiling"] = point.ceiling;
        result["o2percent"] = point.o2percent;
        result["tts"] = point.tts;
        result["cns"] = point.cns;

        // Add tank count
        result["tankCount"] = point.tankCount();
        
        // For backward compatibility, include the first tank's pressure as "pressure"
        result["pressure"] = point.getPressure(0);
    }
    
    return result;
}

void Timeline::updateViewRange()
{
    if (!m_diveData) {
        return;
    }
    
    double fullDuration = static_cast<double>(m_diveData->durationSeconds());
    
    // Adjust the visible time range based on zoom factor
    double visibleDuration = fullDuration / m_zoomFactor;
    
    // Keep the current time centered if possible
    double halfVisible = visibleDuration / 2.0;
    double newStart = m_currentTime - halfVisible;
    double newEnd = m_currentTime + halfVisible;
    
    // Ensure the new range is within the dive duration
    if (newStart < 0.0) {
        newStart = 0.0;
        newEnd = std::min(visibleDuration, fullDuration);
    }
    
    if (newEnd > fullDuration) {
        newEnd = fullDuration;
        newStart = std::max(0.0, fullDuration - visibleDuration);
    }
    
    // Update the view range
    if (m_startTime != newStart || m_endTime != newEnd) {
        m_startTime = newStart;
        m_endTime = newEnd;
        emit viewRangeChanged();
    }
}

void Timeline::ensureTimeIsVisible(double time)
{
    if (!m_diveData) {
        return;
    }
    
    // Check if the time is already within the visible range
    if (time >= m_startTime && time <= m_endTime) {
        return;
    }
    
    // Calculate the visible range
    double visibleRange = m_endTime - m_startTime;
    
    // If time is before the visible range, adjust the start time
    if (time < m_startTime) {
        m_startTime = time;
        m_endTime = m_startTime + visibleRange;
    } 
    // If time is after the visible range, adjust the end time
    else if (time > m_endTime) {
        m_endTime = time;
        m_startTime = m_endTime - visibleRange;
    }
    
    // Ensure the start time is not negative
    if (m_startTime < 0.0) {
        m_startTime = 0.0;
        m_endTime = std::min(visibleRange, static_cast<double>(m_diveData->durationSeconds()));
    }
    
    // Ensure the end time is not beyond the dive duration
    double maxDuration = static_cast<double>(m_diveData->durationSeconds());
    if (m_endTime > maxDuration) {
        m_endTime = maxDuration;
        m_startTime = std::max(0.0, maxDuration - visibleRange);
    }
    
    emit viewRangeChanged();
}

// Video utility functions (facade reads — active clip or 0)
double Timeline::getVideoStartTime() const
{
    return videoOffset();
}

double Timeline::getVideoEndTime() const
{
    return videoOffset() + videoDuration();
}

bool Timeline::isTimeInVideo(double time) const
{
    const double start = videoOffset();
    return (time >= start && time <= (start + videoDuration()));
}
