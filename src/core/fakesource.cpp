#include "fakesource.h"

#include <QFileInfo>
#include <QTimer>

#include <cmath>
#include <limits>

FakeSource::FakeSource(QObject *parent)
    : TelemetrySource(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &FakeSource::emitNext);
}

FakeSource::FakeSource(const QString &capturePath, QObject *parent)
    : FakeSource(parent)
{
    setCapturePath(capturePath);
}

void FakeSource::setCapturePath(const QString &path)
{
    m_path = path;
    m_chunks.clear();
    m_loaded = false;
}

void FakeSource::setChunks(const QVector<CaptureFile::Chunk> &chunks)
{
    m_path.clear();
    m_chunks = chunks;
    m_loaded = true;
}

void FakeSource::setSpeedFactor(double factor)
{
    m_speed = factor;
}

QString FakeSource::description() const
{
    const QString name = m_path.isEmpty() ? QStringLiteral("<memory>") : QFileInfo(m_path).fileName();
    return QStringLiteral("Replay %1 (x%2%3)")
            .arg(name)
            .arg(m_speed)
            .arg(m_loop ? QStringLiteral(", loop") : QString());
}

bool FakeSource::load()
{
    if (m_loaded)
        return true;
    QString error;
    m_chunks = CaptureFile::read(m_path, &error);
    if (m_chunks.isEmpty()) {
        emit errorOccurred(error.isEmpty() ? tr("%1: empty capture").arg(m_path) : error);
        return false;
    }
    m_loaded = true;
    return true;
}

bool FakeSource::start()
{
    if (m_active)
        return true;
    if (!load())
        return false;
    if (m_chunks.isEmpty()) {
        emit errorOccurred(tr("Nothing to replay"));
        return false;
    }
    m_index = 0;
    m_loops = 0;
    m_active = true;
    emit started();
    scheduleNext();
    return true;
}

void FakeSource::stop()
{
    if (!m_active)
        return;
    m_timer->stop();
    m_active = false;
    emit stopped();
}

void FakeSource::scheduleNext()
{
    const quint32 delay = m_chunks[m_index].delayMs;
    double ms = m_speed > 0.0 ? std::round(delay / m_speed) : 0.0;
    ms = qBound(0.0, ms, double(std::numeric_limits<int>::max()));
    m_timer->start(int(ms));
}

void FakeSource::emitNext()
{
    if (!m_active)
        return;
    const QByteArray data = m_chunks[m_index].data;
    ++m_index;
    const bool wrapped = m_index >= m_chunks.size();
    if (wrapped) {
        ++m_loops;
        if (m_loop)
            m_index = 0;
    }
    const bool ended = wrapped && !m_loop;
    if (!ended)
        scheduleNext();

    emit bytesReceived(data);

    // A receiver may have stopped (or restarted) the replay from within bytesReceived().
    if (ended && m_active && !m_timer->isActive()) {
        m_active = false;
        emit finished();
        emit stopped();
    }
}
