#ifndef UNITS_H
#define UNITS_H

#include <QList>
#include <QObject>
#include <QString>

class Units : public QObject
{
    Q_OBJECT
    
public:
    enum class UnitSystem {
        Metric,
        Imperial
    };
    Q_ENUM(UnitSystem)
    
    explicit Units(QObject *parent = nullptr);
    
    // Depth conversions
    static double metersToFeet(double meters);
    static double feetToMeters(double feet);
    
    // Temperature conversions  
    static double celsiusToFahrenheit(double celsius);
    static double fahrenheitToCelsius(double fahrenheit);
    
    // Pressure conversions
    static double barToPsi(double bar);
    static double psiToBar(double psi);
    
    // Format values with appropriate units and precision
    static QString formatDepth(double depthMeters, UnitSystem system);
    static QString formatTemperature(double tempCelsius, UnitSystem system);
    static QString formatPressure(double pressureBar, UnitSystem system);
    
    // Get unit labels
    static QString depthUnit(UnitSystem system);
    static QString temperatureUnit(UnitSystem system);
    static QString pressureUnit(UnitSystem system);
    
    // Convert and format in one step
    static QString formatDepthValue(double depthMeters, UnitSystem system);
    static QString formatTemperatureValue(double tempCelsius, UnitSystem system);
    static QString formatPressureValue(double pressureBar, UnitSystem system);

    // Depth axis of a chart, in the SHOWN unit: whole-number ticks every
    // ceil(max / lines) units from the surface down to the maximum depth
    // (none past it, none at all for a 0 m maximum). The metric result is
    // the rule the timeline always drew (9, 18, 27, 36 m for 40.2 m).
    static QList<int> depthAxisTicks(double maxDepthMeters, UnitSystem system, int lines = 5);
    // A depth in the shown unit, back to meters (the plot's unit).
    static double depthToMeters(double depthInUnit, UnitSystem system);

    // Gas mix name (unit-agnostic): "Air", "EAN32", "21/35", "O2"
    static QString formatGasMix(double o2Percent, double hePercent);
};

#endif // UNITS_H