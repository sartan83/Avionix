#ifndef FAKESOURCE_H
#define FAKESOURCE_H

#include "capturefile.h"
#include "telemetrysource.h"

#include <QVector>

class QTimer;

// Replays a recorded *.avcap capture as if it came from the serial port, so the app and tests
// can run without hardware. Each chunk is emitted after its recorded delay divided by
// speedFactor(), driven by a single-shot QTimer (never blocks the event loop).
class FakeSource : public TelemetrySource
{
    Q_OBJECT

public:
    explicit FakeSource(QObject *parent = nullptr);
    explicit FakeSource(const QString &capturePath, QObject *parent = nullptr);

    QString capturePath() const { return m_path; }
    // Loaded lazily by start(); a load error is reported through errorOccurred().
    void setCapturePath(const QString &path);
    // Replays in-memory chunks instead of a file.
    void setChunks(const QVector<CaptureFile::Chunk> &chunks);
    QVector<CaptureFile::Chunk> chunks() const { return m_chunks; }

    // 1.0 = real time, 10.0 = ten times faster. <= 0 replays with no delays at all.
    double speedFactor() const { return m_speed; }
    void setSpeedFactor(double factor);

    bool loop() const { return m_loop; }
    void setLoop(bool loop) { m_loop = loop; }

    int position() const { return m_index; }          // index of the next chunk to emit
    int chunkCount() const { return int(m_chunks.size()); }
    int loopCount() const { return m_loops; }         // completed passes over the capture

    bool isActive() const override { return m_active; }
    QString description() const override;

public slots:
    bool start() override;
    void stop() override;

signals:
    // End of capture reached while not looping; followed by stopped().
    void finished();

private:
    void scheduleNext();
    void emitNext();
    bool load();

    QString m_path;
    QVector<CaptureFile::Chunk> m_chunks;
    bool m_loaded = false;
    QTimer *m_timer = nullptr;
    double m_speed = 1.0;
    bool m_loop = false;
    bool m_active = false;
    int m_index = 0;
    int m_loops = 0;
};

#endif // FAKESOURCE_H
