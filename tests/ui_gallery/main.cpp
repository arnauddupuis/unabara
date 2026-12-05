// ui_gallery — Unabara's control gallery: every Qt Quick Controls type the
// app uses, rendered with the UnabaraStyle style and the UnabaraTheme theme,
// with its own Style / Theme switch.
//
//   ui_gallery                     interactive window
//   ui_gallery --shots <dir>       one PNG per look x scheme (6), then exit
//   ui_gallery --check-load        exit 0 if the page loads, 2 if it does not
//   ui_gallery --style-name <s>    request another style (ui_style_test uses
//                                  it to prove a wrong name fails loudly)

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

#include <cstdio>

#include "gallery_support.h"

namespace {

void settle(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ui_gallery"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Unabara control gallery"));
    parser.addHelpOption();
    const QCommandLineOption shotsOpt(QStringLiteral("shots"),
        QStringLiteral("Save one screenshot per look x scheme into <dir>, then exit."),
        QStringLiteral("dir"));
    const QCommandLineOption checkLoadOpt(QStringLiteral("check-load"),
        QStringLiteral("Load the page and exit: 0 when it loaded, 2 when it did not."));
    const QCommandLineOption styleOpt(QStringLiteral("style-name"),
        QStringLiteral("Qt Quick Controls style to request."), QStringLiteral("name"),
        UiGallery::kStyleName);
    parser.addOptions({ shotsOpt, checkLoadOpt, styleOpt });
    parser.process(app);

    const QStringList badFonts = UiGallery::registerBundledFonts();
    if (!badFonts.isEmpty())
        fprintf(stderr, "ui_gallery: failed to register fonts: %s\n",
                qPrintable(badFonts.join(QStringLiteral(", "))));

    QQmlApplicationEngine engine;
    UiGallery::prepareEngine(engine, parser.value(styleOpt));
    engine.load(UiGallery::galleryUrl());
    if (engine.rootObjects().isEmpty()) {
        fprintf(stderr, "ui_gallery: the gallery page did not load\n");
        return 2;
    }
    if (parser.isSet(checkLoadOpt))
        return 0;

    if (!parser.isSet(shotsOpt))
        return app.exec();

    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    QObject* theme = engine.singletonInstance<QObject*>("UnabaraTheme", "Theme");
    if (!window || !theme) {
        fprintf(stderr, "ui_gallery: no window or no Theme singleton\n");
        return 2;
    }
    const QString dir = parser.value(shotsOpt);
    if (!QDir().mkpath(dir)) {
        fprintf(stderr, "ui_gallery: cannot create %s\n", qPrintable(dir));
        return 2;
    }

    // An active window, so the gallery's keyboard-focused button shows its
    // focus ring on the sheets.
    window->requestActivate();
    settle(300);
    QMetaObject::invokeMethod(window, "openPopups");
    int failures = 0;
    for (const UiGallery::Combo& combo : UiGallery::allCombos()) {
        theme->setProperty("look", combo.look);
        theme->setProperty("scheme", combo.scheme);
        settle(250);
        const QString path = QDir(dir).filePath(combo.look + QLatin1Char('-') + combo.scheme
                                                + QStringLiteral(".png"));
        if (window->grabWindow().save(path)) {
            printf("%s\n", qPrintable(path));
        } else {
            fprintf(stderr, "ui_gallery: could not save %s\n", qPrintable(path));
            ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}
