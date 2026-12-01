#include "telemetryframer.h"

#include "telemetryparser.h"
#include "telemetrysample.h"

using namespace Telemetry;

namespace {

const QByteArray &headerPattern()
{
    static const QByteArray header(kHeaderLength, char(kHeaderByte));
    return header;
}

} // namespace

void TelemetryFramer::reset()
{
    m_buffer.clear();
    m_discarded = 0;
}

void TelemetryFramer::discard(int count)
{
    m_buffer.remove(0, count);
    m_discarded += quint64(count);
}

QVector<QByteArray> TelemetryFramer::feed(const QByteArray &chunk)
{
    QVector<QByteArray> frames;
    m_buffer.append(chunk);

    for (;;) {
        const char *data = m_buffer.constData();
        const int size = int(m_buffer.size());
        int firstIncomplete = -1;
        int found = -1;
        int foundLength = 0;

        for (int from = 0;;) {
            const int start = int(m_buffer.indexOf(headerPattern(), from));
            if (start < 0)
                break;
            const int available = size - start;
            if (available < kPreambleLength) {
                if (firstIncomplete < 0)
                    firstIncomplete = start;
                break;
            }
            const int length = frameLength(quint8(data[start + kPreambleLength - 1]));
            if (available < length) {
                if (firstIncomplete < 0)
                    firstIncomplete = start;
            } else if (TelemetryParser::isValidFrame(data + start, length)) {
                found = start;
                foundLength = length;
                break;
            }
            from = start + 1;
        }

        if (found >= 0) {
            discard(found);
            frames.append(m_buffer.left(foundLength));
            m_buffer.remove(0, foundLength);
            continue;
        }
        if (firstIncomplete >= 0) {
            discard(firstIncomplete);
        } else {
            // No header: keep a possible partial header (trailing 0xA5 bytes) for the next chunk.
            int keep = 0;
            while (keep < kHeaderLength - 1 && keep < size && quint8(data[size - 1 - keep]) == kHeaderByte)
                ++keep;
            discard(size - keep);
        }
        break;
    }
    return frames;
}
