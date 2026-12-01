#ifndef TELEMETRYFRAMER_H
#define TELEMETRYFRAMER_H

#include <QByteArray>
#include <QVector>
#include <QtGlobal>

// Splits a raw serial byte stream (arbitrary readAll() chunks) into frames.
// It resyncs on the 0xA5 x4 header, waits for split frames and separates coalesced ones.
// A frame is emitted only when its footer and checksum are valid (TelemetryParser::isValidFrame());
// anything else is treated as a false sync / corrupt frame and skipped byte by byte, so a damaged
// frame never swallows the frames that follow it. While a candidate is still incomplete, a later
// complete valid frame in the buffer wins, so a false header announcing a huge N cannot stall
// the stream. Duplicate counters are left to TelemetryParser. Not thread-safe.
class TelemetryFramer
{
public:
    QVector<QByteArray> feed(const QByteArray &chunk);

    void reset();
    int bufferedBytes() const { return int(m_buffer.size()); }
    // Bytes thrown away while resyncing (garbage, false syncs, corrupt frames).
    quint64 discardedBytes() const { return m_discarded; }

private:
    void discard(int count);

    QByteArray m_buffer;
    quint64 m_discarded = 0;
};

#endif // TELEMETRYFRAMER_H
