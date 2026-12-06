#ifndef DIVE_DATA_H
#define DIVE_DATA_H

#include <QObject>
#include <QDateTime>
#include <QVector>
#include <QPair>
#include <QMap>
#include <QMutex>
#include <QString>


struct DiveDataPoint {
    double timestamp;           // Time in seconds from dive start
    double depth;               // Depth in meters
    double temperature;         // Temperature in Celsius
    QVector<double> pressures;  // Tank pressures in bar (multiple cylinders)
    double ndl;                 // No Decompression Limit in minutes (-1 = no data, 0 = in deco)
    double ceiling;             // Decompression ceiling in meters
    double o2percent;           // O2 percentage
    double tts;                 // Time To Surface in minutes
    double cns;                 // CNS oxygen toxicity in percent (-1 = no data)
    double stopTime;            // Time at the current deco stop in minutes (0 = no stop)
    QVector<double> po2Sensors; // PO2 sensor values in bar (for CCR dives)

    // Constructor with default values
    DiveDataPoint(double time = 0.0, double d = 0.0, double temp = 0.0,
                  double n = -1.0, double ceil = 0.0,
                  double o2 = 21.0, double t = 0.0)
        : timestamp(time), depth(d), temperature(temp),
          ndl(n), ceiling(ceil), o2percent(o2), tts(t), cns(-1.0), stopTime(0.0) {}
          
    // Get the pressure for a specific tank (returns 0 if tank doesn't exist)
    Q_INVOKABLE double getPressure(int tankIndex = 0) const {
        return (tankIndex >= 0 && tankIndex < pressures.size()) ? pressures[tankIndex] : 0.0;
    }
    
    // Add a pressure value for a tank
    void addPressure(double pressure, int tankIndex = 0) {
        // Resize the vector if necessary
        if (tankIndex >= pressures.size()) {
            pressures.resize(tankIndex + 1, 0.0);
        }
        pressures[tankIndex] = pressure;
    }
    
    // Get the number of tanks with pressure data
    Q_INVOKABLE int tankCount() const {
        return pressures.size();
    }
    
    // PO2 sensor access methods
    Q_INVOKABLE double getPO2Sensor(int sensorIndex) const {
        return (sensorIndex >= 0 && sensorIndex < po2Sensors.size()) ? po2Sensors[sensorIndex] : 0.0;
    }
    
    void addPO2Sensor(double po2Value, int sensorIndex) {
        // Resize the vector if necessary
        if (sensorIndex >= po2Sensors.size()) {
            po2Sensors.resize(sensorIndex + 1, 0.0);
        }
        po2Sensors[sensorIndex] = po2Value;
    }
    
    Q_INVOKABLE int po2SensorCount() const {
        return po2Sensors.size();
    }
    
    // Get the composite PO2 (last sensor)
    Q_INVOKABLE double getCompositePO2() const {
        if (po2Sensors.isEmpty()) return 0.0;
        return po2Sensors.last();
    }
};

// Represents a cylinder (tank) used in a dive
struct CylinderInfo {
    // Role of the cylinder's gas in the dive (Subsurface cylinder 'use'
    // attribute / FIT dive_gas mode). OcGas covers both plain open-circuit
    // dives and CCR bailout cylinders — the log carries no finer distinction.
    enum CylinderUse {
        OcGas = 0,   // no role recorded: OC gas (or CCR bailout)
        Diluent,     // CCR diluent
        Oxygen,      // CCR oxygen
        NotUsed      // carried but never breathed
    };

    int index;              // Index of this cylinder in the dive
    QString description;    // Cylinder description (e.g., "AL80")
    double size;            // Cylinder size in liters
    double workPressure;    // Working pressure in bar
    double o2Percent;       // O2 percentage
    double hePercent;       // Helium percentage (for trimix)
    double startPressure;   // Starting pressure in bar
    double endPressure;     // Ending pressure in bar
    CylinderUse use;        // Gas role (default: OC gas)

    CylinderInfo()
        : index(0), size(0.0), workPressure(0.0), o2Percent(21.0), hePercent(0.0),
          startPressure(0.0), endPressure(0.0), use(OcGas) {}
};

struct GasSwitch {
    double timestamp;  // Time in seconds when switch occurred
    int cylinderIndex; // Which cylinder was switched to
};

// Explicit dive-computer mode-change event (Subsurface 'modechange'):
// overrides the cylinder-derived circuit mode from its timestamp onward.
struct CircuitModeOverride {
    double timestamp;  // Time in seconds when the mode change occurred
    int status;        // DiveData::CircuitMode value
};

class DiveData : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString diveName READ diveName WRITE setDiveName NOTIFY diveNameChanged)
    Q_PROPERTY(QDateTime startTime READ startTime WRITE setStartTime NOTIFY startTimeChanged)
    Q_PROPERTY(int durationSeconds READ durationSeconds NOTIFY durationChanged)
    Q_PROPERTY(double maxDepth READ maxDepth NOTIFY dataChanged)
    Q_PROPERTY(double meanDepth READ meanDepth NOTIFY dataChanged)
    Q_PROPERTY(double minTemperature READ minTemperature NOTIFY dataChanged)
    Q_PROPERTY(QString location READ location WRITE setLocation NOTIFY locationChanged)
    Q_PROPERTY(int cylinderCount READ cylinderCount NOTIFY dataChanged)
    Q_PROPERTY(int diveNumber READ diveNumber WRITE setDiveNumber NOTIFY diveNumberChanged)
    Q_PROPERTY(QString diveSiteName READ diveSiteName WRITE setDiveSiteName NOTIFY diveSiteNameChanged)
    Q_PROPERTY(QString diveSiteId READ diveSiteId WRITE setDiveSiteId NOTIFY diveSiteIdChanged)
    Q_PROPERTY(DiveMode diveMode READ diveMode WRITE setDiveMode NOTIFY diveModeChanged)

public:
    enum DiveMode {
        UnknownMode = 0,
        OpenCircuit = 1,
        ClosedCircuit = 2
    };
    Q_ENUM(DiveMode)

    // Per-time circuit mode: what the diver is breathing from at a given
    // moment. OC dives are OnOpenCircuit throughout; CCR dives are OnLoop
    // while breathing a diluent/oxygen cylinder and BailedOut on any other.
    enum CircuitMode {
        OnOpenCircuit = 0,  // open-circuit dive
        OnLoop = 1,         // CCR diver on the loop
        BailedOut = 2       // CCR diver bailed out to open circuit
    };
    Q_ENUM(CircuitMode)

    explicit DiveData(QObject *parent = nullptr);

    // Getters
    QString diveName() const { return m_diveName; }
    QDateTime startTime() const { return m_startTime; }
    int durationSeconds() const;
    double maxDepth() const;
    Q_INVOKABLE double maxDepthUntil(double time) const;
    double meanDepth() const;
    double minTemperature() const;
    QString location() const { return m_location; }
    int diveNumber() const { return m_diveNumber; }
    QString diveSiteName() const { return m_diveSiteName; }
    QString diveSiteId() const { return m_diveSiteId; }
    DiveMode diveMode() const { return m_diveMode; }
    // The log file this dive was read from (absolute path; "" for a dive
    // built in code). Stamped by LogParser; the recent-dives list reopens a
    // dive from it.
    QString sourceFile() const { return m_sourceFile; }
    void setSourceFile(const QString &path) { m_sourceFile = path; }
    // What tells this dive from any other, across logs and sessions: its
    // start instant as epoch seconds ("" for an undated dive — dive number
    // and site collide across logs). The key of the per-dive clip sessions
    // and of the recent-dives list.
    QString sessionKey() const;

    // Setters
    void setDiveName(const QString &name);
    void setStartTime(const QDateTime &time);
    void setLocation(const QString &location);
    void setDiveNumber(int number);
    void setMeanDepth(double depth);
    void setDiveSiteName(const QString &siteName);
    void setDiveSiteId(const QString &siteId);
    void setDiveMode(DiveMode mode);

    // Cylinder management
    int cylinderCount() const { return m_cylinders.size(); }
    void addCylinder(const CylinderInfo &cylinder);
    const CylinderInfo& cylinderInfo(int index) const;
    QVector<CylinderInfo> cylinders() const { return m_cylinders; }
    bool isCylinderActiveAtTime(int cylinderIndex, double timestamp) const;
    Q_INVOKABLE int activeCylinderAtTime(double timestamp) const;
    double interpolateCylinderPressure(int cylinderIndex, double timestamp) const;
    double getLastInterpolatedPressure(int cylinderIndex) const;

    // Get a descriptive string for a cylinder
    QString cylinderDescription(int index) const;
    
    // Data management
    void addDataPoint(const DiveDataPoint &point);
    void clearData();
    
    // Get data for a specific time point (interpolated if necessary)
    DiveDataPoint dataAtTime(double time) const;
    
    // Get all data points
    const QVector<DiveDataPoint>& allDataPoints() const { return m_dataPoints; }
    
    // Get data within a time range
    QVector<DiveDataPoint> dataInRange(double startTime, double endTime) const;

    // Public method to add a gas switch
    void addGasSwitch(double timestamp, int cylinderIndex);

    // Circuit mode (CC/BO/OC) — held semantics like ceiling/stopTime: the
    // state changes exactly at a gas switch or mode-change timestamp, never
    // interpolated.
    Q_INVOKABLE CircuitMode circuitModeAtTime(double timestamp) const;
    // Explicit mode-change event (e.g. Subsurface 'modechange'): overrides
    // the cylinder-derived status from 'timestamp' onward (until the next
    // override). Ignored on non-CCR dives, where the status is always OC.
    void addCircuitModeOverride(double timestamp, CircuitMode status);

signals:
    void diveNameChanged();
    void startTimeChanged();
    void durationChanged();
    void dataChanged();
    void locationChanged();
    void diveNumberChanged();
    void diveSiteNameChanged();
    void diveSiteIdChanged();
    void diveModeChanged();

private:
    QString m_diveName;
    QDateTime m_startTime;
    QString m_location;
    int m_diveNumber;
    double m_meanDepth = -1.0; // parsed from the log; < 0 means "not provided", fall back to computing from samples
    QString m_diveSiteName;
    QString m_diveSiteId;
    QString m_sourceFile;
    DiveMode m_diveMode = UnknownMode;
    QVector<DiveDataPoint> m_dataPoints;
    QVector<CylinderInfo> m_cylinders;
    QList<GasSwitch> m_gasSwitches;
    QList<CircuitModeOverride> m_circuitModeOverrides;
    // Running max depth over m_dataPoints[0..k] (maxDepthUntil's O(log n)
    // lookup). Rebuilt EAGERLY by every m_dataPoints mutation
    // (addDataPoint/clearData) — never lazily, because maxDepthUntil runs on
    // the image-provider threads as well as the GUI thread.
    QVector<double> m_prefixMaxDepth;
    void rebuildPrefixMaxDepth();
    // Written from const dataAtTime() paths on the image-provider threads
    // concurrently with the GUI thread — every access holds the mutex.
    mutable QMutex m_interpolatedPressuresMutex;
    mutable QMap<int, double> m_lastInterpolatedPressures;
};

#endif // DIVE_DATA_H