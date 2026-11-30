// Transmitter Main.qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtLocation
import QtPositioning
import transmitter
import "Hata.js" as Hata

Window {
    id: root
    width: 800
    height: 600
    visible: true
    title: qsTr("Station Sim")

    Stream {
        id: packetStream
        onErrorOccurred: (message) => console.warn("TCP stream error:", message)
    }

    Connections {
        target: packetStream
        function onTuningChanged() {
            const nextFreq = String(Math.round(packetStream.centerFrequencyHz))
            if (rxFreq.value !== nextFreq)
                rxFreq.value = nextFreq

            const nextSpan = String(Math.round(packetStream.spanHz))
            if (rxSpan.value !== nextSpan)
                rxSpan.value = nextSpan
        }
    }

    // ---- State ----
    property string pickingRole: ""

    property bool receiverSelected: false
    property bool transmitterSelected: false

    property real receiverLon: 0
    property real receiverLat: 0
    property real transmitterLon: 0
    property real transmitterLat: 0

    property real txAntennaHeightM: 10
    property real rxAntennaHeightM: 1.5
    property real txGainDbi: 0
    property real rxGainDbi: 0

    property real txFreqHz: Number(txFreq.value)
    property real txPowerDbm: Number(txPower.value)
    property real txThresholdDbm: Number(txThreshold.value)
    property real txBandwidthHz: Number(txBandwidth.value)

    property real rxFreqHz: Number(rxFreq.value)
    property real rxThresholdDbm: Number(rxThreshold.value)
    property real rxNoiseFloorDbm: Number(rxNoiseFloor.value)
    property real rxSpanHz: Number(rxSpan.value)

    // ---- Derived values ----
    property real detectionRangeM: Hata.rangeM(txFreqHz, txPowerDbm, rxThresholdDbm,
                                               txAntennaHeightM, rxAntennaHeightM,
                                               txGainDbi + rxGainDbi)

    property real linkDistanceM: (receiverSelected && transmitterSelected)
        ? QtPositioning.coordinate(receiverLat, receiverLon)
              .distanceTo(QtPositioning.coordinate(transmitterLat, transmitterLon))
        : -1

    property real receivedDbm: linkDistanceM >= 0
        ? txPowerDbm + txGainDbi + rxGainDbi
              - Hata.pathLossDb(txFreqHz, linkDistanceM, txAntennaHeightM, rxAntennaHeightM)
        : NaN

    property bool txInSpan: Math.abs(txFreqHz - rxFreqHz) <= rxSpanHz / 2
    property bool detected: linkDistanceM >= 0 && txInSpan
                            && isFinite(receivedDbm) && receivedDbm >= rxThresholdDbm

    // ---- Stream sync ----
    function sendSimState() {
        packetStream.updateSimulation(
                    receiverLat, receiverLon,
                    transmitterLat, transmitterLon,
                    rxFreqHz, rxSpanHz, rxNoiseFloorDbm,
                    txFreqHz, txBandwidthHz, receivedDbm,
                    detected, true)
    }

    function pushSimState() {
        if (!packetStream.streaming || !receiverSelected || !transmitterSelected)
            return
        sendSimState()
    }

    onReceiverLonChanged: pushSimState()
    onReceiverLatChanged: pushSimState()
    onTransmitterLonChanged: pushSimState()
    onTransmitterLatChanged: pushSimState()
    onTxFreqHzChanged: pushSimState()
    onTxBandwidthHzChanged: pushSimState()
    onRxFreqHzChanged: {
        pushSimState()
        packetStream.triggerReset(true, false)
    }
    onRxSpanHzChanged: {
        pushSimState()
        packetStream.triggerReset(true, false)
    }
    onRxNoiseFloorDbmChanged: pushSimState()
    onReceivedDbmChanged: pushSimState()
    onDetectedChanged: pushSimState()

    function generate() {
        const tx = {
            frequency_hz: txFreqHz,
            transmit_power_dbm: txPowerDbm,
            detection_threshold_dbm: txThresholdDbm,
            bandwidth_hz: txBandwidthHz
        }
        const rx = {
            frequency_hz: rxFreqHz,
            detection_threshold_dbm: rxThresholdDbm,
            noise_floor_dbm: rxNoiseFloorDbm,
            span_hz: rxSpanHz
        }

        for (const o of [tx, rx]) {
            for (const k in o) {
                if (Number.isNaN(o[k])) {
                    console.warn("Invalid parameter:", k)
                    return
                }
            }
        }

        const port = Number(rxPort.value)
        if (!Number.isInteger(port) || port < 1 || port > 65535) {
            console.warn("Invalid TCP port:", rxPort.value)
            return
        }

        console.log("Generate:",
                    "RX", receiverLon, receiverLat, JSON.stringify(rx),
                    "TX", transmitterLon, transmitterLat, JSON.stringify(tx),
                    "port", port,
                    "distance_m", linkDistanceM,
                    "detection_range_m", detectionRangeM,
                    "received_dbm", receivedDbm,
                    "detected", detected)

        sendSimState()
        packetStream.startStream("127.0.0.1", port, 33)
    }

    // ---- UI ----
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Left panel: controls
        Rectangle {
            Layout.preferredWidth: 360
            Layout.fillHeight: true
            color: "black"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Button {
                        Layout.fillWidth: true
                        text: (receiverSelected ? "✅ " : "") + "Receiver"
                        highlighted: pickingRole === "Receiver"
                        onClicked: pickingRole = (pickingRole === "Receiver") ? "" : "Receiver"
                    }

                    Label {
                        Layout.fillWidth: true
                        color: "white"
                        wrapMode: Text.WordWrap
                        text: receiverSelected
                              ? "lon: " + receiverLon.toFixed(6) + "  lat: " + receiverLat.toFixed(6)
                              : (pickingRole === "Receiver" ? "click on the map..." : "not selected")
                    }

                    NumField { id: rxFreq;       label: "frequency_hz";             value: "446000000" }
                    NumField { id: rxThreshold;  label: "detection_threshold_dbm";  value: "-100" }
                    NumField { id: rxNoiseFloor; label: "noise_floor_dbm";          value: "-118" }
                    NumField { id: rxSpan;       label: "span_hz";                  value: "200000" }
                    PortField {
                        id: rxPort
                        label: "port"
                        value: "9000"
                        onCommitted: {
                            if (packetStream.streaming) {
                                packetStream.stopStream()
                                generate()
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Button {
                        Layout.fillWidth: true
                        text: (transmitterSelected ? "✅ " : "") + "Transmitter"
                        highlighted: pickingRole === "Transmitter"
                        onClicked: pickingRole = (pickingRole === "Transmitter") ? "" : "Transmitter"
                    }

                    Label {
                        Layout.fillWidth: true
                        color: "white"
                        wrapMode: Text.WordWrap
                        text: transmitterSelected
                              ? "lon: " + transmitterLon.toFixed(6) + "  lat: " + transmitterLat.toFixed(6)
                              : (pickingRole === "Transmitter" ? "click on the map..." : "not selected")
                    }

                    NumField { id: txFreq;      label: "frequency_hz";             value: "446000000" }
                    NumField { id: txPower;     label: "transmit_power_dbm";       value: "27" }
                    NumField { id: txThreshold; label: "detection_threshold_dbm";  value: "-100" }
                    NumField { id: txBandwidth; label: "bandwidth_hz";             value: "12500" }

                    Label {
                        color: "#7fb2ff"
                        text: "Receiver can detect up to: " + (detectionRangeM / 1000).toFixed(2) + " km"
                    }
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: linkDistanceM >= 0
                    color: detected ? "#7dff9a" : "#ff8a8a"
                    text: (detected ? "✅ Detected" : (txInSpan ? "❌ Below threshold" : "❌ Outside span"))
                          + "\ndistance " + (linkDistanceM / 1000).toFixed(2) + " km"
                          + ", received " + (isFinite(receivedDbm) ? receivedDbm.toFixed(1) : "-") + " dBm"
                }

                Button {
                    Layout.fillWidth: true
                    text: packetStream.streaming ? "Streaming (Click to Stop)" : "Generate"
                    enabled: receiverSelected && transmitterSelected
                    onClicked: {
                        if (packetStream.streaming)
                            packetStream.stopStream()
                        else
                            generate()
                    }
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: "#9fb0c0"
                    font.pixelSize: 12
                    text: "TCP: " + packetStream.status
                }

                Item { Layout.fillHeight: true }
            }
        }

        // Right side: map
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Plugin {
                id: osmPlugin
                name: "osm"

                PluginParameter {
                    name: "osm.useragent"
                    value: "Qt6MapDemo/1.0"
                }

                PluginParameter {
                    name: "osm.mapping.custom.host"
                    value: "https://tile.openstreetmap.org/"
                }

                PluginParameter {
                    name: "osm.mapping.copyright"
                    value: "© OpenStreetMap contributors"
                }
            }

            Map {
                id: map
                anchors.fill: parent
                plugin: osmPlugin
                center: QtPositioning.coordinate(35.701241, 51.340391)
                zoomLevel: 15

                Component.onCompleted: {
                    for (let i = 0; i < supportedMapTypes.length; ++i) {
                        if (supportedMapTypes[i].style === MapType.CustomMap) {
                            activeMapType = supportedMapTypes[i]
                            break
                        }
                    }
                }

                property geoCoordinate startCentroid

                CoverageOverlay {
                    visible: transmitterSelected && detectionRangeM > 0 && txInSpan
                    coordinate: transmitterItem.coordinate
                    rangeM: detectionRangeM
                    zoom: map.zoomLevel
                    tint: "#0066ff"
                }

                MapMarker { id: receiverItem;    dotColor: "red" }
                MapMarker { id: transmitterItem; dotColor: "blue" }

                Label {
                    id: hoverLabel
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 6
                    padding: 4
                    color: "white"
                    background: Rectangle { color: "#99000000" }
                    text: "lon: -   lat: -"
                }

                HoverHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    cursorShape: pickingRole !== "" ? Qt.CrossCursor : Qt.ArrowCursor
                    onPointChanged: {
                        const coord = map.toCoordinate(point.position, false)
                        if (coord.isValid) {
                            hoverLabel.text = "lon: " + coord.longitude.toFixed(6)
                                            + "   lat: " + coord.latitude.toFixed(6)
                        }
                    }
                }

                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onTapped: (eventPoint, button) => {
                        if (pickingRole === "")
                            return

                        const coord = map.toCoordinate(eventPoint.position, false)
                        if (!coord.isValid)
                            return

                        if (pickingRole === "Receiver") {
                            receiverLon = coord.longitude
                            receiverLat = coord.latitude
                            receiverItem.coordinate = coord
                            receiverItem.visible = true
                            receiverSelected = true
                        } else if (pickingRole === "Transmitter") {
                            transmitterLon = coord.longitude
                            transmitterLat = coord.latitude
                            transmitterItem.coordinate = coord
                            transmitterItem.visible = true
                            transmitterSelected = true
                        }

                        pickingRole = ""
                    }
                }

                DragHandler {
                    id: drag
                    target: null
                    onTranslationChanged: (delta) => map.pan(-delta.x, -delta.y)
                }

                PinchHandler {
                    id: pinch
                    target: null
                    onActiveChanged: if (active) {
                        map.startCentroid = map.toCoordinate(pinch.centroid.position, false)
                    }
                    onScaleChanged: (delta) => {
                        map.zoomLevel += Math.log2(delta)
                        map.alignCoordinateToPoint(map.startCentroid, pinch.centroid.position)
                    }
                    onRotationChanged: (delta) => {
                        map.bearing -= delta
                        map.alignCoordinateToPoint(map.startCentroid, pinch.centroid.position)
                    }
                    grabPermissions: PointerHandler.TakeOverForbidden
                }

                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    rotationScale: 1 / 120
                    property: "zoomLevel"
                }
            }
        }
    }
}
