#include "include/core/dive_data.h"
#include <QDebug>
#include <QMutexLocker>
#include <algorithm>
#include <cmath>

DiveData::DiveData(QObject *parent)
    : QObject(parent), m_diveNumber(0)
{
}

void DiveData::setDiveName(const QString &name)
{
    if (m_diveName != name) {
        m_diveName = name;
        emit diveNameChanged();
    }
}

void DiveData::setStartTime(const QDateTime &time)
{
    if (m_startTime != time) {
        m_startTime = time;
        emit startTimeChanged();
    }
}

void DiveData::setLocation(const QString &location)
{
    if (m_location != location) {
        m_location = location;
        emit locationChanged();
    }
}

void DiveData::setDiveNumber(int number)
{
    if (m_diveNumber != number) {
        m_diveNumber = number;
        emit diveNumberChanged();
    }
}

void DiveData::setDiveSiteName(const QString &siteName)
{
    if (m_diveSiteName != siteName) {
        m_diveSiteName = siteName;
        emit diveSiteNameChanged();
    }
}

void DiveData::setDiveSiteId(const QString &siteId)
{
    if (m_diveSiteId != siteId) {
        m_diveSiteId = siteId;
        emit diveSiteIdChanged();
    }
}

void DiveData::setDiveMode(DiveMode mode)
{
    if (m_diveMode != mode) {
        m_diveMode = mode;
        emit diveModeChanged();
    }
}

QString DiveData::sessionKey() const
{
    if (!m_startTime.isValid())
        return QString();
    return QString::number(m_startTime.toSecsSinceEpoch());
}

int DiveData::durationSeconds() const
{
    if (m_dataPoints.isEmpty()) {
        return 0;
    }
    
    // Return the timestamp of the last data point, which represents
    // the total duration of the dive in seconds
    return static_cast<int>(m_dataPoints.last().timestamp);
}

double DiveData::maxDepth() const
{
    if (m_dataPoints.isEmpty()) {
        return 0.0;
    }
    
    double max = 0.0;
    for (const auto &point : m_dataPoints) {
        if (point.depth > max) {
            max = point.depth;
        }
    }
    
    return max;
}

double DiveData::maxDepthUntil(double time) const
{
    // Running maximum: the deepest point reached up to 'time', like the MAX
    // field on a dive computer display during the dive.
    //
    // Every sample with timestamp <= time counts (equal timestamps included):
    // upper_bound finds the first sample strictly after 'time', and the eager
    // prefix-max (rebuilt on every m_dataPoints mutation — see
    // rebuildPrefixMaxDepth()) gives the running max of everything before it
    // in O(log n). Runs on the image-provider threads too, so no lazy state.
    auto it = std::upper_bound(m_dataPoints.begin(), m_dataPoints.end(), time,
                               [](double t, const DiveDataPoint &p) {
                                   return t < p.timestamp;
                               });
    const int i = static_cast<int>(it - m_dataPoints.begin());
    double max = i > 0 ? m_prefixMaxDepth[i - 1] : 0.0;

    if (it != m_dataPoints.end()) {
        const DiveDataPoint &point = *it;
        // 'time' falls inside the previous segment — include the
        // interpolated depth so a descent between samples still registers
        if (i > 0) {
            const DiveDataPoint &prev = m_dataPoints[i - 1];
            double dt = point.timestamp - prev.timestamp;
            if (dt > 0.0 && time > prev.timestamp) {
                double factor = (time - prev.timestamp) / dt;
                double depth = prev.depth + factor * (point.depth - prev.depth);
                if (depth > max) {
                    max = depth;
                }
            }
        }
    }

    return max;
}

void DiveData::rebuildPrefixMaxDepth()
{
    // m_prefixMaxDepth[k] = running max of depth over samples [0, k], seeded
    // at 0.0 with a strict '>' — exactly the accumulation the former linear
    // maxDepthUntil() loop performed, so results are bit-identical.
    m_prefixMaxDepth.resize(m_dataPoints.size());
    double max = 0.0;
    for (int k = 0; k < m_dataPoints.size(); ++k) {
        if (m_dataPoints[k].depth > max) {
            max = m_dataPoints[k].depth;
        }
        m_prefixMaxDepth[k] = max;
    }
}

double DiveData::meanDepth() const
{
    // Prefer the value reported by the dive computer / log file
    if (m_meanDepth >= 0.0) {
        return m_meanDepth;
    }

    if (m_dataPoints.isEmpty()) {
        return 0.0;
    }

    // Fall back to a time-weighted average of the depth samples (trapezoidal)
    double weightedSum = 0.0;
    double totalTime = 0.0;
    for (int i = 1; i < m_dataPoints.size(); ++i) {
        double dt = m_dataPoints[i].timestamp - m_dataPoints[i - 1].timestamp;
        if (dt <= 0.0) {
            continue;
        }
        weightedSum += dt * (m_dataPoints[i].depth + m_dataPoints[i - 1].depth) / 2.0;
        totalTime += dt;
    }

    if (totalTime <= 0.0) {
        return m_dataPoints.first().depth;
    }

    return weightedSum / totalTime;
}

void DiveData::setMeanDepth(double depth)
{
    if (m_meanDepth != depth) {
        m_meanDepth = depth;
        emit dataChanged();
    }
}

double DiveData::minTemperature() const
{
    if (m_dataPoints.isEmpty()) {
        return 0.0;
    }
    
    double min = m_dataPoints.first().temperature;
    for (const auto &point : m_dataPoints) {
        if (point.temperature < min && point.temperature > 0.0) {
            min = point.temperature;
        }
    }
    
    return min;
}

void DiveData::addCylinder(const CylinderInfo &cylinder)
{
    CylinderInfo newCyl = cylinder;
    newCyl.index = m_cylinders.size(); // Set the index
    m_cylinders.append(newCyl);
    emit dataChanged();
}

const CylinderInfo& DiveData::cylinderInfo(int index) const
{
    static CylinderInfo defaultCylinder;
    if (index >= 0 && index < m_cylinders.size()) {
        return m_cylinders[index];
    }
    return defaultCylinder;
}

QString DiveData::cylinderDescription(int index) const
{
    if (index >= 0 && index < m_cylinders.size()) {
        const CylinderInfo &cyl = m_cylinders[index];
        
        QString desc;
        if (!cyl.description.isEmpty()) {
            desc = cyl.description;
        } else {
            desc = QString("Tank %1").arg(index + 1);
        }
        
        // Add gas mix if available
        if (cyl.hePercent > 0.0) {
            // Trimix
            desc += QString(" (Trimix %1/%2)").arg(qRound(cyl.o2Percent)).arg(qRound(cyl.hePercent));
        } else if (cyl.o2Percent != 21.0) {
            // Non-air (Nitrox or O2)
            desc += QString(" (EAN%1)").arg(qRound(cyl.o2Percent));
        }
        
        return desc;
    }
    return QString("Unknown");
}

void DiveData::addDataPoint(const DiveDataPoint &point)
{
    // Insert the point in the right position to maintain chronological order
    auto it = std::lower_bound(m_dataPoints.begin(), m_dataPoints.end(), point,
                               [](const DiveDataPoint &a, const DiveDataPoint &b) {
                                   return a.timestamp < b.timestamp;
                               });
    
    int index = it - m_dataPoints.begin();
    m_dataPoints.insert(index, point);
    rebuildPrefixMaxDepth();

    emit dataChanged();
    emit durationChanged();
}

void DiveData::clearData()
{
    m_dataPoints.clear();
    rebuildPrefixMaxDepth();
    emit dataChanged();
    emit durationChanged();
}

DiveDataPoint DiveData::dataAtTime(double time) const
{
    if (m_dataPoints.isEmpty()) {
        return DiveDataPoint();
    }
    
    // If time is before the first data point, return the first point
    if (time <= m_dataPoints.first().timestamp) {
        return m_dataPoints.first();
    }
    
    // If time is after the last data point, return the last point
    if (time >= m_dataPoints.last().timestamp) {
        return m_dataPoints.last();
    }
    
    // Find the two data points surrounding the requested time
    // (first sample with timestamp >= time; the early returns above keep
    // index in [1, size-1])
    auto it = std::lower_bound(m_dataPoints.begin(), m_dataPoints.end(), time,
                               [](const DiveDataPoint &p, double t) {
                                   return p.timestamp < t;
                               });
    const int index = static_cast<int>(it - m_dataPoints.begin());
    
    // Points surrounding the time
    const DiveDataPoint &prev = m_dataPoints[index - 1];
    const DiveDataPoint &next = m_dataPoints[index];
    
    // Calculate interpolation factor (0.0 to 1.0)
    double factor = (time - prev.timestamp) / (next.timestamp - prev.timestamp);
    
    // Linearly interpolate all values
    DiveDataPoint result;
    result.timestamp = time;
    result.depth = prev.depth + factor * (next.depth - prev.depth);
    result.temperature = prev.temperature + factor * (next.temperature - prev.temperature);
    // NDL: -1 means "not reported by the computer" — never blend across the
    // sentinel, or missing data would fabricate deco state
    result.ndl = (prev.ndl < 0.0 || next.ndl < 0.0)
        ? (factor >= 1.0 ? next.ndl : prev.ndl)
        : prev.ndl + factor * (next.ndl - prev.ndl);
    result.o2percent = prev.o2percent + factor * (next.o2percent - prev.o2percent);
    result.tts = prev.tts + factor * (next.tts - prev.tts);

    // CNS: only interpolate between two valid values (-1 means no data).
    // Across a no-data boundary, keep the surrounding sample's state instead
    // of blending with the -1 sentinel.
    result.cns = (prev.cns < 0.0 || next.cns < 0.0)
        ? (factor >= 1.0 ? next.cns : prev.cns)
        : prev.cns + factor * (next.cns - prev.cns);

    // Do NOT interpolate ceiling - use the value from the previous point
    // Ceiling is a state that persists until changed
    result.ceiling = prev.ceiling;

    // Deco stop time is likewise a held state, not a continuous quantity
    result.stopTime = prev.stopTime;
    
    // For in_deco state, we also shouldn't interpolate (though it's not part of DiveDataPoint directly)
    
    // Interpolate all tank pressures. Cover every known cylinder, not just
    // the channels present in the samples — a dive with no per-sample
    // pressures (manually entered log) still displays the start/end ramp.
    int maxTanks = qMax(qMax(prev.tankCount(), next.tankCount()), cylinderCount());
    for (int i = 0; i < maxTanks; i++) {
        double pressure = 0.0;

        // Check if we have cylinder information
        if (i < cylinderCount()) {
            const CylinderInfo &cylinder = cylinderInfo(i);
            double prevPressure = prev.getPressure(i);
            double nextPressure = next.getPressure(i);

            // Recorded samples take precedence: they carry the actual
            // consumption curve (fast at depth, slow at the stop), which the
            // synthetic start/end ramp cannot reproduce
            if (prevPressure > 0.0 && nextPressure > 0.0) {
                pressure = prevPressure + factor * (nextPressure - prevPressure);
            }
            // Without samples, fall back to the cylinder start/end ramp,
            // which respects gas switches and handles missing data
            else if (cylinder.startPressure > 0.0 && cylinder.endPressure > 0.0) {
                if (isCylinderActiveAtTime(i, time)) {
                    // Active cylinder: use cylinder-based interpolation
                    pressure = interpolateCylinderPressure(i, time);
                } else {
                    // Inactive cylinder: use last interpolated value for continuity
                    double lastInterpolated = getLastInterpolatedPressure(i);
                    if (lastInterpolated > 0.0) {
                        pressure = lastInterpolated;
                    } else {
                        // Fallback: use start pressure if cylinder was never used
                        pressure = cylinder.startPressure;
                    }
                }
            }
        }
        // No cylinder info - use sample-based interpolation
        else {
            double prevPressure = prev.getPressure(i);
            double nextPressure = next.getPressure(i);
            if (prevPressure > 0.0 && nextPressure > 0.0) {
                pressure = prevPressure + factor * (nextPressure - prevPressure);
            }
        }

        if (pressure > 0.0) {
            result.addPressure(pressure, i);
        }
    }
    
    // Interpolate all PO2 sensors (CCR data)
    // Get the maximum number of PO2 sensors between both points
    int maxSensors = qMax(prev.po2SensorCount(), next.po2SensorCount());
    for (int i = 0; i < maxSensors; i++) {
        double prevPO2 = prev.getPO2Sensor(i);
        double nextPO2 = next.getPO2Sensor(i);
        
        // Only interpolate if both points have valid PO2 data
        if (prevPO2 > 0.0 && nextPO2 > 0.0) {
            double interpolatedPO2 = prevPO2 + factor * (nextPO2 - prevPO2);
            result.addPO2Sensor(interpolatedPO2, i);
        } else if (prevPO2 > 0.0) {
            // Use previous value if next is missing
            result.addPO2Sensor(prevPO2, i);
        } else if (nextPO2 > 0.0) {
            // Use next value if previous is missing
            result.addPO2Sensor(nextPO2, i);
        }
        // If both are 0 or missing, don't add the sensor (empty result will have 0 count)
    }
    
    return result;
}

QVector<DiveDataPoint> DiveData::dataInRange(double startTime, double endTime) const
{
    QVector<DiveDataPoint> result;

    // Find the first point after or at startTime
    auto startIt = std::lower_bound(m_dataPoints.begin(), m_dataPoints.end(), DiveDataPoint(startTime),
                                    [](const DiveDataPoint &a, const DiveDataPoint &b) {
                                        return a.timestamp < b.timestamp;
                                    });
    
    // Find the first point after endTime
    auto endIt = std::upper_bound(m_dataPoints.begin(), m_dataPoints.end(), DiveDataPoint(endTime),
                                  [](const DiveDataPoint &a, const DiveDataPoint &b) {
                                      return a.timestamp < b.timestamp;
                                  });
    
    // Insert starting point at exact startTime (interpolated if necessary)
    if (startIt != m_dataPoints.begin() && startIt != m_dataPoints.end() && startIt->timestamp != startTime) {
        result.append(dataAtTime(startTime));
    }
    
    // Copy all points in range
    for (auto it = startIt; it != endIt; ++it) {
        result.append(*it);
    }
    
    // Insert ending point at exact endTime (interpolated if necessary)
    if (endIt != m_dataPoints.begin() && endIt != m_dataPoints.end() && (endIt - 1)->timestamp != endTime) {
        result.append(dataAtTime(endTime));
    }

    return result;
}

void DiveData::addGasSwitch(double timestamp, int cylinderIndex) {
    if (cylinderIndex < 0 || cylinderIndex >= m_cylinders.size()) {
        return;  // Invalid cylinder index
    }
    
    GasSwitch gasSwitch;
    gasSwitch.timestamp = timestamp;
    gasSwitch.cylinderIndex = cylinderIndex;
    m_gasSwitches.append(gasSwitch);
    
    // Keep gas switches sorted by timestamp. Stable so that switches sharing
    // a timestamp (e.g. pre-dive switches clamped to t=0) keep their insertion
    // order — activeCylinderAtTime picks the last one at or before t.
    std::stable_sort(m_gasSwitches.begin(), m_gasSwitches.end(),
                     [](const GasSwitch &a, const GasSwitch &b) {
                         return a.timestamp < b.timestamp;
                     });
}

void DiveData::addCircuitModeOverride(double timestamp, CircuitMode status) {
    CircuitModeOverride entry;
    entry.timestamp = timestamp;
    entry.status = status;
    m_circuitModeOverrides.append(entry);

    // Keep overrides sorted by timestamp, stable for entries sharing one
    // (the last added wins) — same discipline as the gas switches.
    std::stable_sort(m_circuitModeOverrides.begin(), m_circuitModeOverrides.end(),
                     [](const CircuitModeOverride &a, const CircuitModeOverride &b) {
                         return a.timestamp < b.timestamp;
                     });
}

DiveData::CircuitMode DiveData::circuitModeAtTime(double timestamp) const {
    // Anything but a CCR dive is open circuit for the whole dive
    if (m_diveMode != ClosedCircuit) {
        return OnOpenCircuit;
    }

    // Explicit mode-change events (Subsurface 'modechange') win over the
    // cylinder derivation from their timestamp onward. Held semantics: the
    // last override at or before 'timestamp' applies.
    const CircuitModeOverride *lastOverride = nullptr;
    for (const CircuitModeOverride &entry : m_circuitModeOverrides) {
        if (entry.timestamp <= timestamp) {
            lastOverride = &entry;
        } else {
            break; // sorted; nothing later can apply
        }
    }
    if (lastOverride) {
        return static_cast<CircuitMode>(lastOverride->status);
    }

    // Without any diluent/oxygen role information the cylinders cannot
    // distinguish loop gas from bailout — never fabricate a bailout from
    // missing data, the diver is on the loop for the whole dive.
    bool hasRoleInfo = false;
    for (const CylinderInfo &cylinder : m_cylinders) {
        if (cylinder.use == CylinderInfo::Diluent || cylinder.use == CylinderInfo::Oxygen) {
            hasRoleInfo = true;
            break;
        }
    }
    if (!hasRoleInfo) {
        return OnLoop;
    }

    // Breathing a loop gas (diluent or oxygen) = on the loop; any other
    // cylinder (OC gas / not used) = bailed out. State changes exactly at
    // the gas-switch timestamp — held, never interpolated.
    const CylinderInfo &active = cylinderInfo(activeCylinderAtTime(timestamp));
    return (active.use == CylinderInfo::Diluent || active.use == CylinderInfo::Oxygen)
               ? OnLoop
               : BailedOut;
}

int DiveData::activeCylinderAtTime(double timestamp) const {
    // First cylinder is breathed from the start; each gas switch at or
    // before 'timestamp' updates the active cylinder
    int activeCylinder = 0; // Default to first cylinder

    for (const GasSwitch &gasSwitch : m_gasSwitches) {
        if (gasSwitch.timestamp <= timestamp) {
            activeCylinder = gasSwitch.cylinderIndex;
        } else {
            // Gas switches are sorted by time, so once we find one
            // that's after our timestamp, we can stop looking
            break;
        }
    }

    return activeCylinder;
}

bool DiveData::isCylinderActiveAtTime(int cylinderIndex, double timestamp) const {
    if (cylinderIndex < 0 || cylinderIndex >= m_cylinders.size()) {
        return false;  // Invalid cylinder index
    }

    return cylinderIndex == activeCylinderAtTime(timestamp);
}

double DiveData::interpolateCylinderPressure(int cylinderIndex, double timestamp) const
{
    if (cylinderIndex < 0 || cylinderIndex >= m_cylinders.size()) {
        qWarning() << "DiveData::interpolateCylinderPressure: invalid cylinder index" << cylinderIndex;
        return 0.0;
    }
    
    const CylinderInfo &cylinder = m_cylinders[cylinderIndex];
    
    if (cylinder.startPressure <= 0.0 || cylinder.endPressure <= 0.0) {
        return 0.0;
    }
    
    // Determine the time range when this cylinder was active
    double startTime = 0.0;
    double endTime = this->durationSeconds();
    
    // For multiple tanks, find when this cylinder became active
    if (!m_gasSwitches.isEmpty()) {
        bool foundActiveSwitch = false;
        
        // Find when this cylinder started being used
        for (int i = 0; i < m_gasSwitches.size(); i++) {
            if (m_gasSwitches[i].cylinderIndex == cylinderIndex) {
                startTime = m_gasSwitches[i].timestamp;
                foundActiveSwitch = true;
                break;
            }
        }
        
        // Find when this cylinder stopped being used
        if (foundActiveSwitch) {
            for (int i = 0; i < m_gasSwitches.size(); i++) {
                if (m_gasSwitches[i].timestamp > startTime && 
                    m_gasSwitches[i].cylinderIndex != cylinderIndex) {
                    endTime = m_gasSwitches[i].timestamp;
                    break;
                }
            }
        }
    }
    
    // If timestamp is outside the active period
    if (timestamp < startTime) {
        return cylinder.startPressure;
    }
    
    if (timestamp > endTime) {
        return cylinder.endPressure;
    }
    
    // Calculate fraction within the active period (0.0 to 1.0)
    double usageRange = endTime - startTime;
    if (usageRange <= 0.0) {
        return cylinder.startPressure;
    }
    
    double usageFraction = (timestamp - startTime) / usageRange;
    
    // Cap to range [0,1]
    usageFraction = std::max(0.0, std::min(1.0, usageFraction));
    
    // Linear interpolation between start and end pressures
    double interpolatedPressure = cylinder.startPressure - 
                                (usageFraction * (cylinder.startPressure - cylinder.endPressure));
    
    // Store the result for future reference. This const path runs on the
    // Qt Quick image-provider threads concurrently with the GUI thread, so
    // the cache is mutex-guarded (ProfileGenerator's discipline).
    {
        QMutexLocker locker(&m_interpolatedPressuresMutex);
        m_lastInterpolatedPressures[cylinderIndex] = interpolatedPressure;
    }

    return interpolatedPressure;
}

double DiveData::getLastInterpolatedPressure(int cylinderIndex) const
{
    QMutexLocker locker(&m_interpolatedPressuresMutex);
    return m_lastInterpolatedPressures.value(cylinderIndex, 0.0);
}
