#include "gallery_support.h"

#include <QFontDatabase>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

namespace UiGallery {

QStringList registerBundledFonts()
{
    QStringList failed;
    for (const char* path : {":/fonts/Orbitron.ttf", ":/fonts/ShareTechMono-Regular.ttf",
                             ":/fonts/DejaVuSans.ttf", ":/fonts/DejaVuSans-Bold.ttf"}) {
        if (QFontDatabase::addApplicationFont(QLatin1String(path)) == -1)
            failed << QLatin1String(path);
    }
    return failed;
}

void prepareEngine(QQmlApplicationEngine& engine, const QString& styleName)
{
    QQuickStyle::setStyle(styleName);
    engine.addImportPath(QStringLiteral(":/"));
}

QUrl galleryUrl()
{
    return QUrl(QStringLiteral("qrc:/Gallery.qml"));
}

QList<Combo> allCombos()
{
    QList<Combo> combos;
    for (const char* look : {"unabara", "deepblue", "neutral"})
        for (const char* scheme : {"dark", "light"})
            combos.append({ QLatin1String(look), QLatin1String(scheme) });
    return combos;
}

} // namespace UiGallery
