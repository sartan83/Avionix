#include "process_message.h"

#include "core/telemetrymodel.h"

#include <QMutexLocker>

Process_message::Process_message(TelemetryModel *model, QObject *parent)
    : QObject(parent)
    , m_model(model ? model : new TelemetryModel(this))
{
}

void Process_message::setRawData(QByteArray data)
{
    QMutexLocker lock(&m_pendingMtx);
    m_pending.append(data);
}

QMap<char,float> Process_message::getFlags()
{
    const Telemetry::TelemetrySnapshot snapshot = m_model->snapshot();
    QMap<char,float> flags;
    for (const Telemetry::SensorInfo &info : Telemetry::sensors()) {
        flags[char(Telemetry::sensorId(info.sensor))] = snapshot.value(info.sensor);
        flags[char(Telemetry::errorId(info.sensor))] = snapshot.error(info.sensor);
    }
    return flags;
}

quint64 Process_message::rejectedFrames() const
{
    QMutexLocker lock(&m_mtx);
    return m_rejected;
}

void Process_message::processData()
{
    QByteArray chunk;
    {
        QMutexLocker lock(&m_pendingMtx);
        chunk.swap(m_pending);
    }

    QVector<Telemetry::TelemetrySample> samples;
    {
        QMutexLocker lock(&m_mtx);
        const QVector<QByteArray> frames = m_framer.feed(chunk);
        for (const QByteArray &frame : frames) {
            TelemetryParser::Result result = m_parser.parse(frame);
            if (result.ok())
                samples.append(*result.sample);
            else
                ++m_rejected;
        }
    }

    for (const Telemetry::TelemetrySample &sample : samples) {
        m_model->apply(sample);
        emit sampleDecoded(sample);
        emit updateGauge();
        emit updatePlot();
        emit updateTable();
    }
}

void Process_message::packData32(char byte1, char byte2, char byte3, char byte4, uint32_t *data)
{
    const char bytes[4] = {byte1, byte2, byte3, byte4};
    *data = TelemetryParser::readU32(bytes);
}

void Process_message::packData16(char byte1, char byte2, uint16_t *data)
{
    const char bytes[2] = {byte1, byte2};
    *data = TelemetryParser::readU16(bytes);
}
