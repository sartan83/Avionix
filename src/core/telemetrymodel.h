#ifndef TELEMETRYMODEL_H
#define TELEMETRYMODEL_H

#include "telemetrysample.h"

#include <QMutex>
#include <QObject>

// Thread-safe latest-state store that replaces the legacy QMap<char,float> + m_mtx.
// Producers (parser thread) call apply(); consumers read snapshot() or react to updated().
class TelemetryModel : public QObject
{
    Q_OBJECT

public:
    explicit TelemetryModel(QObject *parent = nullptr);

    Telemetry::TelemetrySnapshot snapshot() const;

public slots:
    void apply(const Telemetry::TelemetrySample &sample);
    void reset();

signals:
    // Emitted after each applied sample, with the merged state and the raw sample.
    void updated(const Telemetry::TelemetrySnapshot &snapshot, const Telemetry::TelemetrySample &sample);
    void cleared();

private:
    mutable QMutex m_mutex;
    Telemetry::TelemetrySnapshot m_snapshot;
};

#endif // TELEMETRYMODEL_H
