#include "telemetrypipeline.h"

#include "telemetrymodel.h"

TelemetryPipeline::TelemetryPipeline(TelemetryModel *model, QObject *parent)
    : QObject(parent)
    , m_model(model)
{
}

void TelemetryPipeline::consume(const QByteArray &chunk)
{
    const QVector<QByteArray> frames = m_framer.feed(chunk);
    for (const QByteArray &frame : frames) {
        const TelemetryParser::Result result = m_parser.parse(frame);
        if (!result.ok()) {
            ++m_rejected;
            emit frameRejected(QString::fromLatin1(TelemetryParser::statusName(result.status)));
            continue;
        }
        ++m_accepted;
        m_model->apply(*result.sample);
        emit sampleDecoded(*result.sample);
    }
}

void TelemetryPipeline::reset()
{
    m_framer.reset();
    m_parser.reset();
    m_accepted = 0;
    m_rejected = 0;
}
