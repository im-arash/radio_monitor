import QtQuick
import QtQuick.Shapes
import QtLocation

MapQuickItem {
    id: overlay

    property real rangeM: 0
    property real zoom: 15
    property color tint: "blue"

    property real metersPerPixel: 156543.03392
                                  * Math.cos(coordinate.latitude * Math.PI / 180)
                                  / Math.pow(2, zoom)
    property real radiusPx: rangeM / metersPerPixel

    anchorPoint.x: radiusPx
    anchorPoint.y: radiusPx

    sourceItem: Shape {
        width: overlay.radiusPx * 2
        height: overlay.radiusPx * 2

        ShapePath {
            strokeColor: Qt.rgba(overlay.tint.r, overlay.tint.g, overlay.tint.b, 0.5)
            strokeWidth: 1.5

            fillGradient: RadialGradient {
                centerX: overlay.radiusPx
                centerY: overlay.radiusPx
                centerRadius: overlay.radiusPx
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0.0; color: Qt.rgba(overlay.tint.r, overlay.tint.g, overlay.tint.b, 0.60) }
                GradientStop { position: 0.6; color: Qt.rgba(overlay.tint.r, overlay.tint.g, overlay.tint.b, 0.33) }
                GradientStop { position: 1.0; color: Qt.rgba(overlay.tint.r, overlay.tint.g, overlay.tint.b, 0.07) }
            }

            PathAngleArc {
                centerX: overlay.radiusPx
                centerY: overlay.radiusPx
                radiusX: overlay.radiusPx
                radiusY: overlay.radiusPx
                startAngle: 0
                sweepAngle: 360
            }
        }
    }
}
