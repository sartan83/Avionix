#ifndef TELEMETRYPARSER_H
#define TELEMETRYPARSER_H

#include "telemetrysample.h"

#include <QByteArray>
#include <QVector>
#include <QtGlobal>

#include <optional>

// Pure decoder for one protocol frame (see README "Serial Communication"):
//   A5 A5 A5 A5 | counter u8 | N u8 | N x (id u8, reserve u8, data u32 LE, factor u32 LE) | checksum u16 LE | 55
// No I/O, no threads, no logging. Not thread-safe: use one instance per stream.
class TelemetryParser
{
public:
    enum class Status {
        Ok,               // checksum valid; sample is set (it may carry no values)
        Truncated,        // fewer bytes than the header / the N blocks require
        BadHeader,        // the 4 leading bytes are not 0xA5
        BadFooter,        // byte after the checksum is not 0x55
        BadChecksum,      // u16 sum mismatch
        DuplicateCounter, // same message counter as the last accepted frame
    };

    struct Result {
        Status status = Status::Truncated;
        std::optional<Telemetry::TelemetrySample> sample; // set only when status == Ok
        int frameLength = 0;                               // bytes the frame occupies (0 if unknown)

        bool ok() const { return status == Status::Ok; }
    };

    struct Block {
        quint8 id = 0;
        quint32 data = 0;
        quint32 factor = 0;
    };

    Result parse(const QByteArray &frame);

    // Forget the last accepted counter (e.g. on reconnect).
    void reset();
    std::optional<quint8> lastCounter() const { return m_lastCounter; }

    static const char *statusName(Status status);

    // Little-endian unsigned reads (bytes >= 0x80 are NOT sign-extended).
    static quint32 readU32(const char *bytes);
    static quint16 readU16(const char *bytes);

    // Legacy checksum of a frame with blockCount blocks: u16 sum of counter, N and, for every block with a
    // known sensor/error ID, id + data + factor bytes (reserve byte and unknown blocks are not summed).
    // frame must hold at least frameLength(blockCount) bytes.
    static quint16 checksum(const char *frame, int blockCount);
    // True if frame starts with a complete frame whose header, footer and checksum are valid.
    static bool isValidFrame(const char *frame, int size);

    // Builds a well-formed frame (correct checksum). Used by tests and simulators.
    static QByteArray encode(quint8 counter, const QVector<Block> &blocks);

private:
    std::optional<quint8> m_lastCounter;
};

#endif // TELEMETRYPARSER_H
