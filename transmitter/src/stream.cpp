// stream.cpp
#include "stream.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

Stream::Stream(QObject *parent)
    : QObject(parent)
{
    m_timer.setTimerType(Qt::PreciseTimer);

    connect(&m_socket, &QTcpSocket::connected, this, &Stream::onConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &Stream::onDisconnected);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, &Stream::onSocketError);
    connect(&m_socket, &QTcpSocket::readyRead, this, &Stream::onReadyRead);
    connect(&m_timer, &QTimer::timeout, this, &Stream::onSendTick);
}

Stream::~Stream()
{
    stopStream();
}

void Stream::startStream(const QString &host, quint16 port, int intervalMs)
{
    if (intervalMs < 1) {
        intervalMs = 1;
    }
    m_timer.setInterval(intervalMs);

    if (m_socket.state() == QAbstractSocket::ConnectedState) {
        if (!m_timer.isActive()) {
            m_timer.start();
        }
        setStreaming(true);
        onSendTick();
        return;
    }

    m_socket.abort();
    setStatus(QStringLiteral("Connecting to %1:%2...").arg(host).arg(port));
    m_socket.connectToHost(host, port);
}

void Stream::updateSimulation(double rxLat,
                              double rxLon,
                              double txLat,
                              double txLon,
                              double centerFreqHz,
                              double spanHz,
                              double noiseFloorDbm,
                              double txFreqHz,
                              double txBandwidthHz,
                              double receivedDbm,
                              bool detected,
                              bool dfMode)
{
    m_params.rxLat = rxLat;
    m_params.rxLon = rxLon;
    m_params.txLat = txLat;
    m_params.txLon = txLon;
    m_params.centerFreqHz = centerFreqHz;
    m_params.spanHz = std::max(1.0, spanHz);
    m_params.noiseFloorDbm = noiseFloorDbm;
    m_params.txFreqHz = txFreqHz;
    m_params.txBandwidthHz = std::max(100.0, txBandwidthHz);
    m_params.receivedDbm = receivedDbm;
    m_params.detected = detected;
    m_params.dfMode = dfMode;
}

void Stream::triggerReset(bool resetAxis, bool resetDf)
{
    m_resetAxisPending = m_resetAxisPending || resetAxis;
    m_resetDfPending = m_resetDfPending || resetDf;
    if (m_streaming) {
        onSendTick();
    }
}

void Stream::stopStream()
{
    m_timer.stop();
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.disconnectFromHost();
        if (m_socket.state() != QAbstractSocket::UnconnectedState) {
            m_socket.abort();
        }
    }
    setStreaming(false);
    setStatus(QStringLiteral("Stopped"));
}

void Stream::onConnected()
{
    m_rxBuffer.clear();
    m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
    setStreaming(true);
    setStatus(QStringLiteral("Streaming to %1:%2")
                  .arg(m_socket.peerAddress().toString())
                  .arg(m_socket.peerPort()));
    m_timer.start();
    onSendTick();
}

void Stream::onDisconnected()
{
    m_timer.stop();
    m_rxBuffer.clear();
    setStreaming(false);
    setStatus(QStringLiteral("Disconnected"));
}

void Stream::onSocketError(QAbstractSocket::SocketError)
{
    const QString msg = m_socket.errorString();
    setStatus(QStringLiteral("Error: %1").arg(msg));
    emit errorOccurred(msg);
}

void Stream::onSendTick()
{
    if (m_socket.state() != QAbstractSocket::ConnectedState) {
        return;
    }

    constexpr qint64 maxBufferedBytes = 1024 * 1024;
    if (m_socket.bytesToWrite() > maxBufferedBytes) {
        return;
    }

    faraz::Packet pkt = m_sim.buildPacket(m_params);

    if (m_resetAxisPending) {
        pkt.flags |= faraz::PacketFlagResetAxis;
        m_resetAxisPending = false;
    }
    if (m_resetDfPending) {
        pkt.flags |= faraz::PacketFlagResetDf;
        m_resetDfPending = false;
    }

    writePacketFrame(pkt);
}

void Stream::writePacketFrame(const faraz::Packet &pkt)
{
    const quint32 count = std::min<quint32>(pkt.binCount, static_cast<quint32>(faraz::kMaxPacketBins));
    const quint32 headerOnlyBytes = static_cast<quint32>(offsetof(faraz::Packet, bins));
    const quint32 payloadBytes = headerOnlyBytes + count * static_cast<quint32>(sizeof(float));

    QByteArray frame(static_cast<int>(sizeof(quint32) + payloadBytes), Qt::Uninitialized);
    auto *dst = reinterpret_cast<uchar *>(frame.data());

    dst[0] = static_cast<uchar>((payloadBytes >> 24) & 0xFFu);
    dst[1] = static_cast<uchar>((payloadBytes >> 16) & 0xFFu);
    dst[2] = static_cast<uchar>((payloadBytes >> 8) & 0xFFu);
    dst[3] = static_cast<uchar>(payloadBytes & 0xFFu);

    std::memcpy(dst + sizeof(quint32), &pkt, static_cast<size_t>(payloadBytes));
    m_socket.write(frame);
}

void Stream::setStreaming(bool streaming)
{
    if (m_streaming == streaming) {
        return;
    }
    m_streaming = streaming;
    emit streamingChanged();
}

void Stream::setStatus(const QString &status)
{
    if (m_status == status) {
        return;
    }
    m_status = status;
    emit statusChanged();
}

void Stream::onReadyRead()
{
    m_rxBuffer.append(m_socket.readAll());
    processIncomingBuffer();
}

void Stream::processIncomingBuffer()
{
    constexpr qsizetype kMaxLineBytes = 64 * 1024;

    while (true) {
        const qsizetype newlineIdx = m_rxBuffer.indexOf('\n');
        if (newlineIdx < 0) {
            if (m_rxBuffer.size() > kMaxLineBytes) {
                qWarning() << "Stream: command line too long, clearing rx buffer";
                m_rxBuffer.clear();
            }
            return;
        }

        const QByteArray line = m_rxBuffer.left(newlineIdx).trimmed();
        m_rxBuffer.remove(0, newlineIdx + 1);

        if (!line.isEmpty()) {
            handleCommandLine(line);
        }
    }
}

void Stream::handleCommandLine(const QByteArray &line)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "Stream: ignoring invalid control JSON:" << err.errorString();
        return;
    }

    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("type")).toString() != QLatin1String("tune")) {
        return;
    }

    bool axisChanged = false;
    bool stateChanged = false;

    const QJsonValue freqVal = obj.value(QStringLiteral("centerFrequencyHz"));
    if (freqVal.isDouble()) {
        const double nextFreq = std::max(0.0, freqVal.toDouble());
        if (std::isfinite(nextFreq) && !qFuzzyCompare(m_params.centerFreqHz + 1.0, nextFreq + 1.0)) {
            m_params.centerFreqHz = nextFreq;
            axisChanged = true;
            stateChanged = true;
        }
    }

    const QJsonValue spanVal = obj.value(QStringLiteral("spanHz"));
    if (spanVal.isDouble()) {
        const double nextSpan = std::max(1.0, spanVal.toDouble());
        if (std::isfinite(nextSpan) && !qFuzzyCompare(m_params.spanHz, nextSpan)) {
            m_params.spanHz = nextSpan;
            axisChanged = true;
            stateChanged = true;
        }
    }

    const QJsonValue dfVal = obj.value(QStringLiteral("dfMode"));
    if (dfVal.isBool()) {
        const bool nextDf = dfVal.toBool();
        if (m_params.dfMode != nextDf) {
            m_params.dfMode = nextDf;
            if (!m_params.dfMode) {
                m_resetDfPending = true;
            }
            stateChanged = true;
        }
    }

    if (axisChanged) {
        m_resetAxisPending = true;
    }

    if (stateChanged) {
        emit tuningChanged();
        if (m_socket.state() == QAbstractSocket::ConnectedState) {
            onSendTick();
        }
    }
}
