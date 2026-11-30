import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

RowLayout {
    property string label: ""
    property alias value: field.text

    Layout.fillWidth: true
    spacing: 8

    Label {
        text: parent.label
        color: "white"
        Layout.preferredWidth: 165
    }
    TextField {
        id: field
        Layout.fillWidth: true
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        validator: DoubleValidator {
            locale: "C"
            notation: DoubleValidator.StandardNotation
        }
    }
}
