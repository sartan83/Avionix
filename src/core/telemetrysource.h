#ifndef TELEMETRYSOURCE_H
#define TELEMETRYSOURCE_H

#include <QByteArray>
#include <QObject>
#include <QString>

// A producer of raw protocol bytes (real serial port, capture replay, ...).
// Chunks are delivered as read from the device; they are not guaranteed to be frame-aligned.
class TelemetrySource : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~TelemetrySource() override = default;

    virtual bool isActive() const = 0;
    virtual QString description() const = 0;

public slots:
    virtual bool start() = 0;
    virtual void stop() = 0;

signals:
    void bytesReceived(const QByteArray &chunk);
    void started();
    void stopped();
    void errorOccurred(const QString &message);
};

#endif // TELEMETRYSOURCE_H
