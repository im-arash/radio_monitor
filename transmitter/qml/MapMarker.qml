import QtQuick
import QtLocation

MapQuickItem {
    id: marker

    property color dotColor: "red"

    visible: false
    anchorPoint.x: sourceItem.width / 2
    anchorPoint.y: sourceItem.height / 2

    sourceItem: Rectangle {
        width: 20
        height: 20
        radius: width / 2
        color: marker.dotColor
        border.color: "white"
        border.width: 2
    }
}
