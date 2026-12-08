#include "include/core/units.h"

#include <cmath>
#include <QLocale>

Units::Units(QObject *parent)
    : QObject(parent)
{
}

double Units::metersToFeet(double meters)
{
    return meters * 3.28084;
}

double Units::feetToMeters(double feet)
{
    return feet / 3.28084;
}

double Units::celsiusToFahrenheit(double celsius)
{
    return (celsius * 9.0 / 5.0) + 32.0;
}

double Units::fahrenheitToCelsius(double fahrenheit)
{
    return (fahrenheit - 32.0) * 5.0 / 9.0;
}

double Units::barToPsi(double bar)
{
    return bar * 14.5038;
}

double Units::psiToBar(double psi)
{
    return psi / 14.5038;
}

QString Units::formatDepth(double depthMeters, UnitSystem system)
{
    if (system == UnitSystem::Imperial) {
        double feet = metersToFeet(depthMeters);
        return QString::number(feet, 'f', 1);
    } else {
        return QString::number(depthMeters, 'f', 1);
    }
}

QString Units::formatTemperature(double tempCelsius, UnitSystem system)
{
    if (system == UnitSystem::Imperial) {
        double fahrenheit = celsiusToFahrenheit(tempCelsius);
        return QString::number(fahrenheit, 'f', 1);
    } else {
        return QString::number(tempCelsius, 'f', 1);
    }
}

QString Units::formatPressure(double pressureBar, UnitSystem system)
{
    if (system == UnitSystem::Imperial) {
        double psi = barToPsi(pressureBar);
        return QString::number(psi, 'f', 0);
    } else {
        return QString::number(pressureBar, 'f', 0);
    }
}

QString Units::depthUnit(UnitSystem system)
{
    return (system == UnitSystem::Imperial) ? "ft" : "m";
}

QString Units::temperatureUnit(UnitSystem system)
{
    return (system == UnitSystem::Imperial) ? "°F" : "°C";
}

QString Units::pressureUnit(UnitSystem system)
{
    return (system == UnitSystem::Imperial) ? "psi" : "bar";
}

QString Units::formatDepthValue(double depthMeters, UnitSystem system)
{
    return formatDepth(depthMeters, system) + " " + depthUnit(system);
}

QString Units::formatTemperatureValue(double tempCelsius, UnitSystem system)
{
    return formatTemperature(tempCelsius, system) + temperatureUnit(system);
}

QString Units::formatPressureValue(double pressureBar, UnitSystem system)
{
    return formatPressure(pressureBar, system) + " " + pressureUnit(system);
}

QList<int> Units::depthAxisTicks(double maxDepthMeters, UnitSystem system, int lines)
{
    QList<int> ticks;
    const double max = system == UnitSystem::Imperial ? metersToFeet(maxDepthMeters) : maxDepthMeters;
    if (!(max > 0.0) || lines <= 0)
        return ticks;
    const int step = static_cast<int>(std::ceil(max / lines));
    // A counted loop (a 0 step can never reach here: max > 0).
    const int count = static_cast<int>(std::floor(max / step));
    for (int n = 1; n <= count; ++n)
        ticks << n * step;
    return ticks;
}

double Units::depthToMeters(double depthInUnit, UnitSystem system)
{
    return system == UnitSystem::Imperial ? feetToMeters(depthInUnit) : depthInUnit;
}

QString Units::formatGasMix(double o2Percent, double hePercent)
{
    // Round before comparing so 20.9/21.0 float noise still reads as Air
    int o2 = qRound(o2Percent);
    int he = qRound(hePercent);

    if (he > 0) {
        return QString("%1/%2").arg(o2).arg(he); // Trimix, Subsurface style
    }
    if (o2 == 100) {
        return QStringLiteral("O2");
    }
    if (o2 == 21) {
        return QStringLiteral("Air");
    }
    return QString("EAN%1").arg(o2);
}