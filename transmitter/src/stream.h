// stream.h - TCP connection, timer, framing, incoming "tune" commands
#pragma once

#include "packet.h"
#include "simulator.h"

#include <QObject>
#include <QQmlEngine>
#include <QTcpSocket>
#include <QTimer>
#include <QString>
#include <QByteArray>

class Stream : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool streaming READ isStreaming NOTIFY streamingChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(double centerFrequencyHz READ centerFrequencyHz NOTIFY tuningChanged)
    Q_PROPERTY(double spanHz READ spanHz NOTIFY tuningChanged)
    Q_PROPERTY(bool dfMode READ dfMode NOTIFY tuningChanged)

public:
    explicit Stream(QObject *parent = nullptr);
    ~Stream() override;

    bool isStreaming() const { return m_streaming; }
    QString status() const { return m_status; }
    double centerFrequencyHz() const { return m_params.centerFreqHz; }
    double spanHz() const { return m_params.spanHz; }
    bool dfMode() const { return m_params.dfMode; }

    Q_INVOKABLE void startStream(const QString &host,
                                 quint16 port,
                                 int intervalMs = 100);

    Q_INVOKABLE void updateSimulation(double rxLat,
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
                                      bool dfMode = true);

    Q_INVOKABLE void triggerReset(bool resetAxis, bool resetDf);
    Q_INVOKABLE void stopStream();

signals:
    void streamingChanged();
    void statusChanged();
    void tuningChanged();
    void errorOccurred(const QString &message);

private slots:
    void onConnected();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);
    void onReadyRead();
    void onSendTick();

private:
    void setStreaming(bool streaming);
    void setStatus(const QString &status);
    void processIncomingBuffer();
    void handleCommandLine(const QByteArray &line);
    void writePacketFrame(const faraz::Packet &pkt);

    Simulator m_sim;
    SimParams m_params;

    QTcpSocket m_socket;
    QByteArray m_rxBuffer;
    QTimer m_timer;

    bool m_resetAxisPending = false;
    bool m_resetDfPending = false;

    bool m_streaming = false;
    QString m_status = QStringLiteral("Idle");
};
