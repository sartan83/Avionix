#ifndef TELEMETRYPUBLISHER_H
#define TELEMETRYPUBLISHER_H

#include "telemetrymodel.h"
#include "telemetrysample.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>

#ifdef AVIONIX_HAVE_WEBSOCKETS
#include <QHostAddress>
#include <QList>

class QWebSocket;
class QWebSocketServer;
#endif

// Optional WebSocket adapter that broadcasts TelemetryModel snapshots as compact
// JSON text frames for remote monitoring. Compiles to a no-op stub when Qt
// WebSockets is not available (AVIONIX_HAVE_WEBSOCKETS undefined).
class TelemetryPublisher : public QObject
{
    Q_OBJECT

public:
    static constexpr int kDefaultMaxRateHz = 20;
    static constexpr quint16 kDefaultPort = 8765;
    static constexpr int kProtocolVersion = 1;

    explicit TelemetryPublisher(TelemetryModel *model, QObject *parent = nullptr);
    ~TelemetryPublisher() override;

    static bool isSupported();

#ifdef AVIONIX_HAVE_WEBSOCKETS
    bool start(quint16 port = kDefaultPort,
               const QHostAddress &address = QHostAddress::LocalHost);
#else
    bool start(quint16 port = kDefaultPort);
#endif
    void stop();

    bool isListening() const;
    quint16 serverPort() const;
    QUrl serverUrl() const;
    int clientCount() const;

    // Maximum broadcast rate in messages per second (0 disables throttling).
    // Updates arriving faster than the cap are coalesced to the latest snapshot.
    int maxRateHz() const;
    void setMaxRateHz(int hz);

    static QString buildHelloMessage();
    static QString buildSampleMessage(const Telemetry::TelemetrySnapshot &snapshot,
                                      qint64 timestampMs = -1);

signals:
    void listeningChanged(bool listening);
    void clientConnected(int clientCount);
    void clientDisconnected(int clientCount);
    void errorOccurred(const QString &message);

private:
    void onModelUpdated(const Telemetry::TelemetrySnapshot &snapshot,
                        const Telemetry::TelemetrySample &sample);
    void flushPending();
    void broadcastSnapshot(const Telemetry::TelemetrySnapshot &snapshot);

#ifdef AVIONIX_HAVE_WEBSOCKETS
    void onNewConnection();
    void onClientDisconnected();

    QWebSocketServer *m_server = nullptr;
    QList<QWebSocket *> m_clients;
#endif

    QPointer<TelemetryModel> m_model;
    int m_maxRateHz = kDefaultMaxRateHz;
    QElapsedTimer m_sinceLastBroadcast;
    QTimer m_throttleTimer;
    bool m_hasPending = false;
    Telemetry::TelemetrySnapshot m_pendingSnapshot;
};

#endif // TELEMETRYPUBLISHER_H
