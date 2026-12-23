import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

// One icon from Icons.qml, tinted, at any size.
//
//   UIcon { name: "zoom-in"; color: Theme.accent; size: 16 }
//
// The path data lives on a 16 px grid; `size` scales the path and the
// 1.6 px stroke together, so a 24 px icon is the same drawing, larger.
// CurveRenderer is not optional: with the default geometry renderer the
// strokes come out aliased on the OpenGL/RHI path (xcb, Windows, macOS);
// the software backend antialiases either way.
Shape {
    id: icon

    property string name
    property color color: Theme.text
    property real size: 16

    readonly property real scaleFactor: size / 16

    // Explicit size, not implicit: Shape overwrites its implicit size with
    // the path bounds, which made a 16 px chevron 12.8 x 10.8 and put a
    // centred glyph off-centre.
    width: size
    height: size
    // ...and a layout must not squeeze it either.
    Layout.minimumWidth: size
    Layout.minimumHeight: size
    Layout.maximumWidth: size
    Layout.maximumHeight: size
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeColor: icon.color
        strokeWidth: 1.6 * icon.scaleFactor
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        scale: Qt.size(icon.scaleFactor, icon.scaleFactor)

        PathSvg { path: Icons.pathFor(icon.name) }
    }
}
