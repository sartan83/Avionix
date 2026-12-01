#include "telemetryparser.h"

using namespace Telemetry;

namespace {

constexpr int kCounterOffset = kHeaderLength;
constexpr int kBlockCountOffset = kHeaderLength + 1;
// Offsets inside a block.
constexpr int kBlockData = 2;
constexpr int kBlockFactor = 6;

quint16 sumBytes(const char *bytes, int count)
{
    quint16 sum = 0;
    for (int i = 0; i < count; ++i)
        sum = quint16(sum + quint8(bytes[i]));
    return sum;
}

} // namespace

quint32 TelemetryParser::readU32(const char *b)
{
    return quint32(quint8(b[0])) | (quint32(quint8(b[1])) << 8) | (quint32(quint8(b[2])) << 16)
           | (quint32(quint8(b[3])) << 24);
}

quint16 TelemetryParser::readU16(const char *b)
{
    return quint16(quint8(b[0]) | (quint8(b[1]) << 8));
}

void TelemetryParser::reset()
{
    m_lastCounter.reset();
}

TelemetryParser::Result TelemetryParser::parse(const QByteArray &frame)
{
    Result result;
    const char *raw = frame.constData();
    const int size = frame.size();

    for (int i = 0; i < kHeaderLength && i < size; ++i) {
        if (quint8(raw[i]) != kHeaderByte) {
            result.status = Status::BadHeader;
            return result;
        }
    }
    if (size < kPreambleLength) {
        result.status = Status::Truncated;
        return result;
    }

    const quint8 counter = quint8(raw[kCounterOffset]);
    const int blockCount = quint8(raw[kBlockCountOffset]);
    result.frameLength = frameLength(blockCount);

    if (m_lastCounter && *m_lastCounter == counter) {
        result.status = Status::DuplicateCounter;
        return result;
    }
    if (size < result.frameLength) {
        result.status = Status::Truncated;
        return result;
    }
    if (quint8(raw[result.frameLength - 1]) != kFooterByte) {
        result.status = Status::BadFooter;
        return result;
    }

    if (readU16(raw + kPreambleLength + blockCount * kBlockLength) != checksum(raw, blockCount)) {
        result.status = Status::BadChecksum;
        return result;
    }

    TelemetrySample sample;
    sample.counter = counter;
    for (int b = 0; b < blockCount; ++b) {
        const char *block = raw + kPreambleLength + b * kBlockLength;
        const quint8 id = quint8(block[0]);
        const bool isError = isErrorId(id);
        if (!isSensorId(id) && !isError)
            continue; // unknown block: skipped

        const quint32 data = readU32(block + kBlockData);
        const quint32 factor = readU32(block + kBlockFactor);
        if (factor == 0)
            continue;

        const float value = static_cast<float>(data) / factor;
        const int index = (isError ? id - kErrorIdOffset : id) - 1;
        const float maxValue = isError ? kErrorMaxValue : sensors()[size_t(index)].maxValue;
        if (!(value >= 0.0f && value <= maxValue))
            continue;

        if (isError)
            sample.errors[size_t(index)] = value;
        else
            sample.values[size_t(index)] = value;
    }

    m_lastCounter = counter;
    result.status = Status::Ok;
    result.sample = sample;
    return result;
}

quint16 TelemetryParser::checksum(const char *frame, int blockCount)
{
    quint16 sum = quint16(quint8(frame[kCounterOffset]) + quint8(frame[kBlockCountOffset]));
    for (int b = 0; b < blockCount; ++b) {
        const char *block = frame + kPreambleLength + b * kBlockLength;
        const quint8 id = quint8(block[0]);
        if (isSensorId(id) || isErrorId(id))
            sum = quint16(sum + id + sumBytes(block + kBlockData, 8));
    }
    return sum;
}

bool TelemetryParser::isValidFrame(const char *frame, int size)
{
    if (size < kPreambleLength)
        return false;
    for (int i = 0; i < kHeaderLength; ++i) {
        if (quint8(frame[i]) != kHeaderByte)
            return false;
    }
    const int blockCount = quint8(frame[kBlockCountOffset]);
    const int length = frameLength(blockCount);
    return size >= length && quint8(frame[length - 1]) == kFooterByte
           && readU16(frame + length - kTrailerLength) == checksum(frame, blockCount);
}

const char *TelemetryParser::statusName(Status status)
{
    switch (status) {
    case Status::Ok: return "Ok";
    case Status::Truncated: return "Truncated";
    case Status::BadHeader: return "BadHeader";
    case Status::BadFooter: return "BadFooter";
    case Status::BadChecksum: return "BadChecksum";
    case Status::DuplicateCounter: return "DuplicateCounter";
    }
    return "Unknown";
}

QByteArray TelemetryParser::encode(quint8 counter, const QVector<Block> &blocks)
{
    QByteArray out(kHeaderLength, char(kHeaderByte));
    const quint8 blockCount = quint8(blocks.size());
    out.append(char(counter));
    out.append(char(blockCount));
    quint16 sum = quint16(counter + blockCount);

    auto appendU32 = [&out](quint32 v) {
        for (int i = 0; i < 4; ++i)
            out.append(char((v >> (8 * i)) & 0xff));
    };
    for (const Block &block : blocks) {
        out.append(char(block.id));
        out.append(char(0));
        const int start = out.size();
        appendU32(block.data);
        appendU32(block.factor);
        if (isSensorId(block.id) || isErrorId(block.id))
            sum = quint16(sum + block.id + sumBytes(out.constData() + start, 8));
    }
    out.append(char(sum & 0xff));
    out.append(char(sum >> 8));
    out.append(char(kFooterByte));
    return out;
}
