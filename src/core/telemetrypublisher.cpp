#include "telemetrypublisher.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <utility>

#ifdef AVIONIX_HAVE_WEBSOCKETS
#include <QWebSocket>
#include <QWebSocketServer>
#endif

TelemetryPublisher::TelemetryPublisher(TelemetryModel *model, QObject *parent)
    : QObject(parent)
    , m_model(model)
{
    m_throttleTimer.setSingleShot(true);
    connect(&m_throttleTimer, &QTimer::timeout, this, &TelemetryPublisher::flushPending);

    if (m_model) {
        connect(m_model, &TelemetryModel::updated,
                this, &TelemetryPublisher::onModelUpdated);
    }
}

TelemetryPublisher::~TelemetryPublisher()
{
    stop();
}

bool TelemetryPublisher::isSupported()
{
#ifdef AVIONIX_HAVE_WEBSOCKETS
    return true;
#else
    return false;
#endif
}

QString TelemetryPublisher::buildHelloMessage()
{
    QJsonArray sensorList;
    for (const Telemetry::SensorInfo &info : Telemetry::sensors()) {
        QJsonObject entry;
        entry.insert(QStringLiteral("key"), QString::fromLatin1(info.key));
        entry.insert(QStringLiteral("label"), QString::fromLatin1(info.label));
        entry.insert(QStringLiteral("max"), static_cast<double>(info.maxValue));
        sensorList.append(entry);
    }

    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("hello"));
    root.insert(QStringLiteral("version"), kProtocolVersion);
    root.insert(QStringLiteral("sensors"), sensorList);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

QString TelemetryPublisher::buildSampleMessage(const Telemetry::TelemetrySnapshot &snapshot,
                                               qint64 timestampMs)
{
    const qint64 ts = timestampMs >= 0 ? timestampMs : QDateTime::currentMSecsSinceEpoch();
    const auto &allSensors = Telemetry::sensors();

    QJsonObject valuesObj;
    QJsonObject errorsObj;
    for (int i = 0; i < Telemetry::kSensorCount; ++i) {
        const QString key = QString::fromLatin1(allSensors[static_cast<size_t>(i)].key);
        valuesObj.insert(key, static_cast<double>(snapshot.values[static_cast<size_t>(i)]));
        errorsObj.insert(key, snapshot.errors[static_cast<size_t>(i)] > 0.0f ? 1 : 0);
    }

    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("sample"));
    root.insert(QStringLiteral("counter"), static_cast<int>(snapshot.lastCounter));
    root.insert(QStringLiteral("ts"), ts);
    root.insert(QStringLiteral("values"), valuesObj);
    root.insert(QStringLiteral("errors"), errorsObj);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

int TelemetryPublisher::maxRateHz() const
{
    return m_maxRateHz;
}

void TelemetryPublisher::setMaxRateHz(int hz)
{
    m_maxRateHz = qMax(0, hz);
    if (m_maxRateHz == 0 && m_hasPending) {
        m_throttleTimer.stop();
        flushPending();
    }
}

void TelemetryPublisher::onModelUpdated(const Telemetry::TelemetrySnapshot &snapshot,
                                        const Telemetry::TelemetrySample &)
{
    if (!isListening() || clientCount() == 0)
        return;

    if (m_maxRateHz <= 0) {
        broadcastSnapshot(snapshot);
        return;
    }

    const qint64 intervalMs = qMax<qint64>(1, 1000 / m_maxRateHz);
    if (!m_throttleTimer.isActive()
        && (!m_sinceLastBroadcast.isValid() || m_sinceLastBroadcast.elapsed() >= intervalMs)) {
        m_hasPending = false;
        broadcastSnapshot(snapshot);
        m_sinceLastBroadcast.restart();
        return;
    }

    m_pendingSnapshot = snapshot;
    m_hasPending = true;
    if (!m_throttleTimer.isActive()) {
        const qint64 remaining = qMax<qint64>(1, intervalMs - m_sinceLastBroadcast.elapsed());
        m_throttleTimer.start(static_cast<int>(remaining));
    }
}

void TelemetryPublisher::flushPending()
{
    if (!m_hasPending)
        return;

    m_hasPending = false;
    if (!isListening() || clientCount() == 0)
        return;

    broadcastSnapshot(m_pendingSnapshot);
    m_sinceLastBroadcast.restart();
}

#ifdef AVIONIX_HAVE_WEBSOCKETS

bool TelemetryPublisher::start(quint16 port, const QHostAddress &address)
{
    if (isListening())
        stop();

    if (!m_server) {
        m_server = new QWebSocketServer(QStringLiteral("Avionix Telemetry"),
                                        QWebSocketServer::NonSecureMode,
                                        this);
        connect(m_server, &QWebSocketServer::newConnection,
                this, &TelemetryPublisher::onNewConnection);
        connect(m_server, &QWebSocketServer::acceptError, this, [this](QAbstractSocket::SocketError) {
            if (m_server)
                emit errorOccurred(m_server->errorString());
        });
        connect(m_server, &QWebSocketServer::serverError, this, [this](QWebSocketProtocol::CloseCode) {
            if (m_server)
                emit errorOccurred(m_server->errorString());
        });
    }

    bool emittedError = false;
    const QMetaObject::Connection errConn =
        connect(this, &TelemetryPublisher::errorOccurred, this, [&emittedError]() {
            emittedError = true;
        });
    const bool ok = m_server->listen(address, port);
    disconnect(errConn);
    if (!ok) {
        if (!emittedError)
            emit errorOccurred(m_server->errorString());
        return false;
    }

    m_sinceLastBroadcast.invalidate();
    m_hasPending = false;
    emit listeningChanged(true);
    return true;
}

void TelemetryPublisher::stop()
{
    m_throttleTimer.stop();
    m_hasPending = false;
    m_sinceLastBroadcast.invalidate();

    const bool wasListening = isListening();
    if (m_server && m_server->isListening())
        m_server->close();

    while (!m_clients.isEmpty()) {
        QWebSocket *client = m_clients.takeLast();
        if (!client)
            continue;
        client->disconnect(this);
        connect(client, &QWebSocket::disconnected, client, &QObject::deleteLater);
        if (client->state() == QAbstractSocket::UnconnectedState)
            client->deleteLater();
        else
            client->close();
        emit clientDisconnected(m_clients.size());
    }

    if (wasListening)
        emit listeningChanged(false);
}

bool TelemetryPublisher::isListening() const
{
    return m_server && m_server->isListening();
}

quint16 TelemetryPublisher::serverPort() const
{
    return isListening() ? m_server->serverPort() : 0;
}

QUrl TelemetryPublisher::serverUrl() const
{
    return isListening() ? m_server->serverUrl() : QUrl();
}

int TelemetryPublisher::clientCount() const
{
    return m_clients.size();
}

void TelemetryPublisher::broadcastSnapshot(const Telemetry::TelemetrySnapshot &snapshot)
{
    if (m_clients.isEmpty())
        return;

    const QString payload = buildSampleMessage(snapshot);
    for (QWebSocket *client : std::as_const(m_clients)) {
        if (client && client->state() == QAbstractSocket::ConnectedState)
            client->sendTextMessage(payload);
    }
}

void TelemetryPublisher::onNewConnection()
{
    if (!m_server)
        return;

    while (m_server->hasPendingConnections()) {
        QWebSocket *client = m_server->nextPendingConnection();
        if (!client)
            continue;

        m_clients.append(client);
        connect(client, &QWebSocket::disconnected,
                this, &TelemetryPublisher::onClientDisconnected);

        client->sendTextMessage(buildHelloMessage());
        if (m_model)
            client->sendTextMessage(buildSampleMessage(m_model->snapshot()));

        emit clientConnected(m_clients.size());
    }
}

void TelemetryPublisher::onClientDisconnected()
{
    auto *client = qobject_cast<QWebSocket *>(sender());
    if (!client)
        return;

    const bool removed = m_clients.removeOne(client);
    client->deleteLater();
    if (removed)
        emit clientDisconnected(m_clients.size());
}

#else // !AVIONIX_HAVE_WEBSOCKETS

bool TelemetryPublisher::start(quint16)
{
    emit errorOccurred(QStringLiteral("Qt WebSockets support is not enabled in this build."));
    return false;
}

void TelemetryPublisher::stop()
{
    m_throttleTimer.stop();
    m_hasPending = false;
    m_sinceLastBroadcast.invalidate();
}

bool TelemetryPublisher::isListening() const
{
    return false;
}

quint16 TelemetryPublisher::serverPort() const
{
    return 0;
}

QUrl TelemetryPublisher::serverUrl() const
{
    return QUrl();
}

int TelemetryPublisher::clientCount() const
{
    return 0;
}

void TelemetryPublisher::broadcastSnapshot(const Telemetry::TelemetrySnapshot &)
{
}

#endif // AVIONIX_HAVE_WEBSOCKETS
