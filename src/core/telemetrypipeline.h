#ifndef TELEMETRYPIPELINE_H
#define TELEMETRYPIPELINE_H

#include <QObject>
#include <QByteArray>
#include <atomic>

#include "telemetryframer.h"
#include "telemetryparser.h"
#include "telemetrysample.h"

class TelemetryModel;

// Raw byte chunks (any alignment) -> TelemetryFramer -> TelemetryParser -> TelemetryModel.
// Designed to live on a worker thread: connect TelemetrySource::bytesReceived to consume().
class TelemetryPipeline : public QObject
{
    Q_OBJECT
public:
    explicit TelemetryPipeline(TelemetryModel *model, QObject *parent = nullptr);

    quint64 acceptedFrames() const { return m_accepted.load(); }
    quint64 rejectedFrames() const { return m_rejected.load(); }

public slots:
    void consume(const QByteArray &chunk);
    void reset();

signals:
    void sampleDecoded(const Telemetry::TelemetrySample &sample);
    void frameRejected(const QString &reason);

private:
    TelemetryModel *m_model;
    TelemetryFramer m_framer;
    TelemetryParser m_parser;
    std::atomic<quint64> m_accepted{0};
    std::atomic<quint64> m_rejected{0};
};

#endif // TELEMETRYPIPELINE_H
