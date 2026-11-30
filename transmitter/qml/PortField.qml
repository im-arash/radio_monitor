import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

RowLayout {
    id: root

    property string label: "port"
    property alias value: portInput.text

    // Emitted when the user finishes editing with a valid port.
    signal committed()

    Layout.fillWidth: true
    spacing: 8

    Label {
        text: root.label
        color: "white"
        Layout.preferredWidth: 165
    }

    TextField {
        id: portInput
        Layout.fillWidth: true
        text: "9000"
        inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator {
            locale: "C"
            bottom: 1
            top: 65535
        }
        onEditingFinished: {
            const nextPort = Number(text)
            if (!Number.isInteger(nextPort) || nextPort < 1 || nextPort > 65535) {
                text = "9000"
                return
            }
            root.committed()
        }
    }
}
