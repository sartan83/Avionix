#include "telemetrymodel.h"

#include <QMutexLocker>

TelemetryModel::TelemetryModel(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<Telemetry::TelemetrySample>();
    qRegisterMetaType<Telemetry::TelemetrySnapshot>();
}

Telemetry::TelemetrySnapshot TelemetryModel::snapshot() const
{
    QMutexLocker lock(&m_mutex);
    return m_snapshot;
}

void TelemetryModel::apply(const Telemetry::TelemetrySample &sample)
{
    Telemetry::TelemetrySnapshot merged;
    {
        QMutexLocker lock(&m_mutex);
        for (int i = 0; i < Telemetry::kSensorCount; ++i) {
            if (sample.values[i])
                m_snapshot.values[i] = *sample.values[i];
            if (sample.errors[i])
                m_snapshot.errors[i] = *sample.errors[i];
        }
        m_snapshot.lastCounter = sample.counter;
        ++m_snapshot.sampleCount;
        merged = m_snapshot;
    }
    emit updated(merged, sample);
}

void TelemetryModel::reset()
{
    {
        QMutexLocker lock(&m_mutex);
        m_snapshot = Telemetry::TelemetrySnapshot{};
    }
    emit cleared();
}
