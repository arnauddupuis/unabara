// Tests for OverlayGenerator's v1.2 cell geometry: anchor-resolved boxes, the
// invariant that changing alignment or freezing the size never moves a cell,
// hit-testing against those boxes, and the selection/visibility bookkeeping
// the inspector relies on.
//
// The generator is constructed without the app's resource bundle, so no
// template image loads and it falls back to its 640x120 default canvas.

#include "settings_isolation.h"
#include <QtTest>

#include <QJsonDocument>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtMath>

#include "include/core/dive_data.h"
#include "include/core/overlay_template.h"
#include "include/generators/overlay_gen.h"

using Unabara::CellData;
using Unabara::CellType;
using Unabara::HAlign;
using Unabara::OverlayTemplate;
using Unabara::VAlign;

namespace {

OverlayTemplate makeTemplate(const QVector<CellData> &cells)
{
    OverlayTemplate templ;
    templ.setTemplateName(QStringLiteral("Geometry"));
    templ.setBackgroundImagePath(QStringLiteral(":/does-not-exist.png"));
    templ.setDefaultFont(QFont(QStringLiteral("DejaVu Sans"), 12));
    for (const CellData &cell : cells)
        templ.addCell(cell);
    return templ;
}

CellData depthCell(const QString &id, double x, double y)
{
    CellData cell(id, CellType::Depth);
    cell.setPosition(QPointF(x, y));
    cell.setVisible(true);
    return cell;
}

QRectF boxOf(const OverlayGenerator &gen, DiveData *dive, double t, const QString &id)
{
    const auto rects = gen.cellRects(dive, t);
    for (const auto &r : rects) {
        if (r.first == id)
            return r.second;
    }
    return QRectF();
}

// Re-anchoring must be pixel-exact: cellGeometry's epsilon floor absorbs the
// representation error of the normalized-anchor round trip, so positions
// (floored integers) compare exactly. Sizes get 1e-9 slack only because a
// frozen fixed size multiplied back from its normalized form can sit one ulp
// off its pixel value — invisible, and never the 1 px class this guards.
bool sameBox(const QRectF &a, const QRectF &b)
{
    return a.x() == b.x() && a.y() == b.y()
        && qAbs(a.width() - b.width()) <= 1e-9
        && qAbs(a.height() - b.height()) <= 1e-9;
}

} // namespace

class OverlayGeometryTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_settingsDir;
    DiveData *m_dive = nullptr;
    const double m_t = 120.0;

private slots:
    void initTestCase()
    {
        // OverlayGenerator reads Config (QSettings) in its constructor; keep
        // the test away from the developer's real settings file. Config uses
        // the QSettings(org, app) constructor, i.e. NativeFormat: on Linux
        // that is IniFormat and setPath() redirects it into the temp dir,
        // but on Windows (registry) and macOS (plists) Qt ignores setPath()
        // for NativeFormat — there is no way to redirect those, so rather
        // than silently touching the developer's real settings, skip.
#if !defined(Q_OS_LINUX)
        QSKIP("Config's NativeFormat QSettings (registry/plist) cannot be redirected off Linux");
#endif
        QVERIFY(m_settingsDir.isValid());
        isolateUserSettings(m_settingsDir.path()); // see settings_isolation.h

        m_dive = new DiveData(this);
        for (int t = 0; t <= 600; t += 10)
            m_dive->addDataPoint(DiveDataPoint(t, 18.0 + (t % 60) / 10.0, 22.0, 40.0));
    }

    void legacyAnchorIsTheTopLeftCorner()
    {
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("depth"), 0.25, 0.5)}));

        const QRectF box = boxOf(gen, m_dive, m_t, QStringLiteral("depth"));
        QVERIFY(!box.isNull());
        // Pre-1.2 rendering: position is the box's top-left, truncated like
        // the old static_cast<int>
        QCOMPARE(box.x(), double(qFloor(0.25 * gen.templateWidth())));
        QCOMPARE(box.y(), double(qFloor(0.5 * gen.templateHeight())));
        // Auto-size: measured text plus 8 px padding
        QVERIFY(box.width() > 8.0);
        QVERIFY(box.height() > 8.0);
    }

    void alignmentShiftsTheBoxByItsOwnSize()
    {
        CellData left = depthCell(QStringLiteral("l"), 0.5, 0.5);
        CellData center = depthCell(QStringLiteral("c"), 0.5, 0.5);
        center.setHAlign(HAlign::Center);
        center.setVAlign(VAlign::Middle);
        CellData right = depthCell(QStringLiteral("r"), 0.5, 0.5);
        right.setHAlign(HAlign::Right);
        right.setVAlign(VAlign::Bottom);

        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({left, center, right}));

        const QRectF l = boxOf(gen, m_dive, m_t, QStringLiteral("l"));
        const QRectF c = boxOf(gen, m_dive, m_t, QStringLiteral("c"));
        const QRectF r = boxOf(gen, m_dive, m_t, QStringLiteral("r"));

        // Same content → same size whatever the anchor
        QCOMPARE(c.size(), l.size());
        QCOMPARE(r.size(), l.size());
        // The only rounding left is flooring a half-odd box size for the
        // centered anchors; the full-size shifts are integer-exact
        QVERIFY(qAbs((l.x() - c.x()) - l.width() / 2.0) <= 0.5);
        QVERIFY(qAbs((l.y() - c.y()) - l.height() / 2.0) <= 0.5);
        QCOMPARE(l.x() - r.x(), l.width());
        QCOMPARE(l.y() - r.y(), l.height());
    }

    void fixedSizeOverridesTheMeasuredSize()
    {
        CellData cell = depthCell(QStringLiteral("depth"), 0.1, 0.1);
        cell.setFixedSize(QSizeF(0.5, 0.25));

        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({cell}));

        const QRectF box = boxOf(gen, m_dive, m_t, QStringLiteral("depth"));
        QCOMPARE(box.width(), 0.5 * gen.templateWidth());
        QCOMPARE(box.height(), 0.25 * gen.templateHeight());
    }

    void changingAlignmentKeepsTheBoxInPlace()
    {
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("depth"), 0.3, 0.4)}));
        const QString id = QStringLiteral("depth");
        const QRectF before = boxOf(gen, m_dive, m_t, id);

        gen.setCellHAlign(id, int(HAlign::Center), m_dive, m_t);
        QCOMPARE(gen.getCellHAlign(id), int(HAlign::Center));
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before), "center anchor moved the cell");

        gen.setCellVAlign(id, int(VAlign::Bottom), m_dive, m_t);
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before), "bottom anchor moved the cell");

        gen.setCellHAlign(id, int(HAlign::Right), m_dive, m_t);
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before), "right anchor moved the cell");

        gen.setCellHAlign(id, int(HAlign::Left), m_dive, m_t);
        gen.setCellVAlign(id, int(VAlign::Top), m_dive, m_t);
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before), "back to legacy anchor moved the cell");

        // Out-of-range values clamp to the enum instead of corrupting state
        gen.setCellHAlign(id, 99, m_dive, m_t);
        QCOMPARE(gen.getCellHAlign(id), int(HAlign::Right));
    }

    // Regression: the anchor round trip (anchor stored normalized by the
    // re-anchoring setters, multiplied back in cellGeometry) can land ~1e-13
    // below the intended integer, and a plain qFloor then eats a whole pixel
    // (e.g. (51 + 21/2) / 1920 * 1920 - 21/2 == 50.99999999999999). These
    // exact values reproduce it on both axes at the HUD templates' 1920x1080
    // resolution; cellGeometry's epsilon floor must absorb it. The cell is
    // fixed-size so the box does not depend on this Qt's font metrics.
    void anchorRoundTripDoesNotLoseAPixel()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // BMP: built into Qt, no image-format plugin needed offscreen
        const QString bgPath = dir.filePath(QStringLiteral("bg.bmp"));
        QImage bg(1920, 1080, QImage::Format_ARGB32);
        bg.fill(Qt::black);
        QVERIFY(bg.save(bgPath));

        CellData cell = depthCell(QStringLiteral("depth"),
                                  (51.0 + 21.0 / 2.0) / 1920.0,  // x=51, boxW=21
                                  (34.0 + 10.0 / 2.0) / 1080.0); // y=34, boxH=10
        cell.setHAlign(HAlign::Center);
        cell.setVAlign(VAlign::Middle);
        cell.setFixedSize(QSizeF(21.0 / 1920.0, 10.0 / 1080.0));

        OverlayTemplate templ = makeTemplate({cell});
        templ.setBackgroundImagePath(bgPath);

        OverlayGenerator gen;
        gen.loadTemplate(templ);
        QCOMPARE(gen.templateWidth(), 1920);

        const QRectF box = boxOf(gen, m_dive, m_t, QStringLiteral("depth"));
        // Without the epsilon both axes floor one pixel low, to (50, 33)
        QCOMPARE(box.x(), 51.0);
        QCOMPARE(box.y(), 34.0);
    }

    // Regression: Left/Top targets keep the plain pre-1.2 floor at render
    // time, so the re-anchoring setters bake the epsilon into the STORED
    // anchor instead — integer/width alone can multiply back one ulp low
    // (123/1920*1920 and 78/1080*1080 both do; unbiased, the toggles below
    // settle at (122, 77)). Also proves the biased value survives a .utp
    // JSON round trip: Qt writes shortest-round-trip doubles.
    void leftTopReanchorDoesNotLoseAPixel()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString bgPath = dir.filePath(QStringLiteral("bg.bmp"));
        QImage bg(1920, 1080, QImage::Format_ARGB32);
        bg.fill(Qt::black);
        QVERIFY(bg.save(bgPath));

        // Center/middle-anchored fixed-size cell whose box lands at (123, 78)
        CellData cell = depthCell(QStringLiteral("depth"),
                                  (123.0 + 21.0 / 2.0) / 1920.0,
                                  (78.0 + 10.0 / 2.0) / 1080.0);
        cell.setHAlign(HAlign::Center);
        cell.setVAlign(VAlign::Middle);
        cell.setFixedSize(QSizeF(21.0 / 1920.0, 10.0 / 1080.0));

        OverlayTemplate templ = makeTemplate({cell});
        templ.setBackgroundImagePath(bgPath);

        OverlayGenerator gen;
        gen.loadTemplate(templ);
        const QString id = QStringLiteral("depth");
        const QRectF before = boxOf(gen, m_dive, m_t, id);
        QCOMPARE(before.x(), 123.0);
        QCOMPARE(before.y(), 78.0);

        gen.setCellHAlign(id, int(HAlign::Left), m_dive, m_t);
        gen.setCellVAlign(id, int(VAlign::Top), m_dive, m_t);
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before),
                 "toggling to the legacy anchor moved the cell");

        // The stored bias must survive template serialization
        const OverlayTemplate roundTripped =
            OverlayTemplate::fromJson(QJsonDocument::fromJson(
                QJsonDocument(gen.exportTemplate().toJson()).toJson()).object());
        OverlayGenerator gen2;
        gen2.loadTemplate(roundTripped);
        QVERIFY2(sameBox(boxOf(gen2, m_dive, m_t, id), before),
                 "JSON round trip lost the stored anchor epsilon");
    }

    // A saved template stores a font only for the cells that have their
    // own (CellData::toJson); loadTemplate() must give the others the
    // template's common font back, as it does for shadow and colours.
    // They used to stay at CellData's built-in Arial 12 pt: a template
    // designed with "All cells" at 28 pt came back small after a reload.
    void loadedTemplateGivesItsCommonFontToCellsWithoutOne()
    {
        const QFont common(QStringLiteral("DejaVu Sans"), 28);
        CellData plain = depthCell(QStringLiteral("depth"), 0.2, 0.2);
        CellData own(QStringLiteral("time"), CellType::Time);
        own.setPosition(QPointF(0.6, 0.2));
        own.setVisible(true);
        own.setFont(QFont(QStringLiteral("DejaVu Sans"), 32), true);
        OverlayTemplate templ = makeTemplate({plain, own});
        templ.setDefaultFont(common);

        // Through the file format, as a user's template travels
        const OverlayTemplate fromFile =
            OverlayTemplate::fromJson(QJsonDocument::fromJson(
                QJsonDocument(templ.toJson()).toJson()).object());

        OverlayGenerator gen;
        gen.loadTemplate(fromFile);
        // The font STORED in each cell is what the Edit view shows (CellModel
        // serves cell.font()); getCellFont() and the C++ renderer fall back
        // to the common font by themselves, which is why Render and exports
        // were right while Edit was not.
        const auto storedFont = [&gen](const QString &id) {
            const auto cells = gen.cells();
            for (const CellData &cell : cells) {
                if (cell.cellId() == id)
                    return cell.font();
            }
            return QFont();
        };
        const QString depth = QStringLiteral("depth"), time = QStringLiteral("time");
        QVERIFY(!gen.getCellHasCustomFont(depth));
        QCOMPARE(storedFont(depth).family(), common.family());
        QCOMPARE(storedFont(depth).pointSize(), 28);
        // A cell's own font is untouched
        QVERIFY(gen.getCellHasCustomFont(time));
        QCOMPARE(storedFont(time).pointSize(), 32);

        // The inherited cell still follows the common font afterwards; the
        // other one still does not
        gen.setFont(QFont(QStringLiteral("DejaVu Sans"), 20));
        QCOMPARE(storedFont(depth).pointSize(), 20);
        QCOMPARE(storedFont(time).pointSize(), 32);
    }

    void freezingTheSizeKeepsTheBoxInPlace()
    {
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("depth"), 0.3, 0.4)}));
        const QString id = QStringLiteral("depth");
        const QRectF before = boxOf(gen, m_dive, m_t, id);

        // Without a dive there is nothing to measure: the request is declined
        // and the cell stays auto-sized (the QML re-syncs its checkbox)
        QSignalSpy layoutSpy(&gen, &OverlayGenerator::cellLayoutChanged);
        gen.setCellAutoSize(id, false, nullptr, m_t);
        QVERIFY(!gen.getCellHasFixedSize(id));
        QCOMPARE(layoutSpy.count(), 0);

        gen.setCellAutoSize(id, false, m_dive, m_t);
        QVERIFY(gen.getCellHasFixedSize(id));
        QVERIFY2(sameBox(boxOf(gen, m_dive, m_t, id), before), "freezing the size moved the cell");

        gen.setCellAutoSize(id, true, m_dive, m_t);
        QVERIFY(!gen.getCellHasFixedSize(id));
        QVERIFY(sameBox(boxOf(gen, m_dive, m_t, id), before));
    }

    void hitTestMatchesTheBoxesTopmostFirst()
    {
        // Two cells at the same spot: the later one paints on top and wins
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("under"), 0.2, 0.2),
                                       depthCell(QStringLiteral("over"), 0.2, 0.2)}));

        const QRectF box = boxOf(gen, m_dive, m_t, QStringLiteral("over"));
        const QPointF center(box.center().x() / gen.templateWidth(),
                             box.center().y() / gen.templateHeight());
        QCOMPARE(gen.cellIdAt(m_dive, m_t, center), QStringLiteral("over"));

        // Hidden cells are not hit
        gen.setCellVisible(QStringLiteral("over"), false);
        QCOMPARE(gen.cellIdAt(m_dive, m_t, center), QStringLiteral("under"));

        // Empty space and a null dive yield no id
        QCOMPARE(gen.cellIdAt(m_dive, m_t, QPointF(0.99, 0.99)), QString());
        QCOMPARE(gen.cellIdAt(nullptr, m_t, center), QString());
    }

    void selectionIsDroppedWhenItsCellDisappears()
    {
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("depth"), 0.2, 0.2),
                                       depthCell(QStringLiteral("other"), 0.6, 0.6)}));
        const QString id = QStringLiteral("depth");

        // Hiding the selected cell clears the selection
        gen.setSelectedCellId(id);
        gen.setCellVisible(id, false);
        QVERIFY(gen.selectedCellId().isEmpty());

        // Hiding a different cell leaves it alone
        gen.setCellVisible(id, true);
        gen.setSelectedCellId(id);
        gen.setCellTypeVisible(QStringLiteral("other"), false);
        QCOMPARE(gen.selectedCellId(), id);

        // A template without the selected cell clears it
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("other"), 0.6, 0.6)}));
        QVERIFY(gen.selectedCellId().isEmpty());
    }

    void unchangedVisibilityEmitsNothing()
    {
        // loadTemplate() fires every show*Changed and the canvas answers each
        // with setCellTypeVisible(); a no-op must not cost a layout refresh
        OverlayGenerator gen;
        gen.loadTemplate(makeTemplate({depthCell(QStringLiteral("depth"), 0.2, 0.2)}));

        QSignalSpy layoutSpy(&gen, &OverlayGenerator::cellLayoutChanged);
        gen.setCellTypeVisible(QStringLiteral("depth"), true);
        gen.setCellVisible(QStringLiteral("depth"), true);
        QCOMPARE(layoutSpy.count(), 0);

        gen.setCellTypeVisible(QStringLiteral("depth"), false);
        QCOMPARE(layoutSpy.count(), 1);
    }

    // The template background is decoded once per template change and
    // cached; the render path must still notice an on-disk background that
    // was overwritten after the decode (cache keyed by path + mtime), and a
    // background that was missing at load time but appears later.
    void backgroundCacheFollowsOnDiskFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString bgPath = dir.filePath(QStringLiteral("bg.png"));
        const auto writeSolid = [&](const QColor &color, const QDateTime &mtime) {
            QImage img(400, 200, QImage::Format_RGB32);
            img.fill(color);
            QVERIFY(img.save(bgPath, "PNG"));
            // Explicit mtime: two writes inside one filesystem timestamp
            // tick must not look unchanged
            QFile f(bgPath);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(mtime, QFileDevice::FileModificationTime));
        };
        const auto isRed = [](QRgb p) { return qRed(p) > 200 && qBlue(p) < 50; };
        const auto isBlue = [](QRgb p) { return qBlue(p) > 200 && qRed(p) < 50; };
        const QDateTime t0 = QDateTime::currentDateTime().addSecs(-3600);

        // Missing at load: placeholder canvas, no crash
        OverlayTemplate templ = makeTemplate({depthCell(QStringLiteral("depth"), 0.5, 0.5)});
        templ.setBackgroundImagePath(bgPath);
        OverlayGenerator gen;
        gen.loadTemplate(templ);
        QCOMPARE(gen.generateOverlay(m_dive, m_t).size(), QSize(640, 120));

        // Appears after the load: picked up by the very next frame
        writeSolid(Qt::red, t0);
        const QImage first = gen.generateOverlay(m_dive, m_t);
        QCOMPARE(first.size(), QSize(400, 200));
        QVERIFY(isRed(first.pixel(1, 1)));

        // The pre-cache stale-path render must equal the cached render byte
        // for byte (same decode + conversions, different code path)
        QCOMPARE(first, gen.generateOverlay(m_dive, m_t));

        // Template change re-caches; the cached render is byte-identical to
        // a fresh generator's render of the same template
        gen.loadTemplate(templ);
        const QImage cached = gen.generateOverlay(m_dive, m_t);
        QVERIFY(isRed(cached.pixel(1, 1)));
        OverlayGenerator fresh;
        fresh.loadTemplate(templ);
        QCOMPARE(cached, fresh.generateOverlay(m_dive, m_t));
        // Rendering never paints into the cache: a second render from the
        // same cached image is byte-identical to the first
        QCOMPARE(gen.generateOverlay(m_dive, m_t), cached);

        // Overwritten on disk after the decode: the stale cache must not win
        writeSolid(Qt::blue, t0.addSecs(10));
        QVERIFY(isBlue(gen.generateOverlay(m_dive, m_t).pixel(1, 1)));
        QVERIFY(isBlue(gen.generateOverlay(m_dive, m_t).pixel(1, 1)));

        // Same-mtime overwrite (cp -p / coarse filesystem tick): the size
        // part of the cache key must catch it. Write a DIFFERENT-SIZED
        // image with the identical mtime the cache was refreshed with.
        gen.loadTemplate(templ); // re-cache the blue 400x200 at t0+10
        {
            QImage bigger(500, 250, QImage::Format_RGB32);
            bigger.fill(Qt::red);
            QVERIFY(bigger.save(bgPath, "PNG"));
            QFile f(bgPath);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(t0.addSecs(10), QFileDevice::FileModificationTime));
        }
        const QImage afterSameMtime = gen.generateOverlay(m_dive, m_t);
        QCOMPARE(afterSameMtime.size(), QSize(500, 250));
        QVERIFY(isRed(afterSameMtime.pixel(1, 1)));
    }
};

QTEST_MAIN(OverlayGeometryTest)
#include "overlay_geometry_test.moc"
