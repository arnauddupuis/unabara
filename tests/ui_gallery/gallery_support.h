#ifndef UNABARA_TESTS_UI_GALLERY_SUPPORT_H
#define UNABARA_TESTS_UI_GALLERY_SUPPORT_H

#include <QString>
#include <QStringList>
#include <QUrl>

class QQmlApplicationEngine;

// Shared by the ui_gallery executable and ui_style_test, so the test
// exercises exactly the setup a human looks at. Mirrors the app's order in
// src/main.cpp: bundled fonts registered, style selected, ":/" added as an
// import path, then the page loaded — all from ui_gallery.qrc, which lists
// the SAME src/ui/style source files as resources.qrc (never copies).
namespace UiGallery {

inline const QString kStyleName = QStringLiteral("UnabaraStyle");

// Registers the bundled fonts the theme's type roles name. Returns the
// paths that failed to register (empty = all fine).
QStringList registerBundledFonts();

// QQuickStyle::setStyle(styleName) + ":/" import path. Call before the
// first QML load; the style is process-wide and cannot change afterwards.
void prepareEngine(QQmlApplicationEngine& engine, const QString& styleName);

QUrl galleryUrl();

// The six look x scheme combinations, in screenshot order.
struct Combo {
    QString look;
    QString scheme;
};
QList<Combo> allCombos();

} // namespace UiGallery

#endif // UNABARA_TESTS_UI_GALLERY_SUPPORT_H
