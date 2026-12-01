#include "capturefile.h"
#include "telemetryframer.h"
#include "telemetryparser.h"
#include "telemetrysample.h"

#include <QtTest>

#include <algorithm>
#include <cmath>

using namespace Telemetry;
using Status = TelemetryParser::Status;

Q_DECLARE_METATYPE(TelemetryParser::Status)

namespace {

QVector<CaptureFile::Chunk> loadCapture(const char *name)
{
    QString error;
    const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/") + name, &error);
    if (chunks.isEmpty())
        qWarning("%s: %s", name, qPrintable(error));
    return chunks;
}

// Mirror of tools/gen_capture.py engine_values() (before clamping and quantisation).
double expectedValue(int id, double t)
{
    const double ramp = std::min(1.0, t / 10.0);
    switch (id) {
    case 1: return 350 + 300 * ramp + 20 * std::sin(t);
    case 2: return 90 + 150 * ramp + 5 * std::sin(t / 3);
    case 3: return 100 + 400 * ramp;
    case 4: return std::max(0.0, 780 - 12 * t);
    case 5: return 200 + 150 * ramp;
    case 6: return 50 + 250 * ramp + 10 * std::sin(2 * t);
    case 7: return 120 + 200 * ramp;
    case 8: return 20 + 30 * ramp;
    case 9: return 30 + 10 * ramp;
    case 10: return 14.7 + std::sin(t / 2);
    case 11: return 100 + 700 * ramp + 30 * std::sin(t);
    case 12: return 50 + 400 * ramp;
    case 13: return 5 + 3 * std::abs(std::sin(5 * t));
    case 14: return 60 + 80 * ramp;
    case 15: return 25 + 2 * std::sin(t / 10);
    }
    return -1;
}

QByteArray frameOf(quint8 counter, const QVector<TelemetryParser::Block> &blocks)
{
    return TelemetryParser::encode(counter, blocks);
}

} // namespace

class TestTelemetryParser : public QObject
{
    Q_OBJECT

private slots:
    void engineRunDecodesEveryFrame()
    {
        const auto chunks = loadCapture("engine_run.avcap");
        QCOMPARE(chunks.size(), 300);

        TelemetryParser parser;
        for (int i = 0; i < chunks.size(); ++i) {
            const auto result = parser.parse(chunks[i].data);
            QVERIFY2(result.ok(), qPrintable(QStringLiteral("frame %1: %2").arg(i).arg(TelemetryParser::statusName(result.status))));
            QCOMPARE(result.frameLength, frameLength(30));
            QCOMPARE(result.frameLength, int(chunks[i].data.size()));
            const TelemetrySample &s = *result.sample;
            QCOMPARE(int(s.counter), i & 0xff);

            const double t = i * 50 / 1000.0;
            for (const SensorInfo &info : sensors()) {
                const int id = sensorId(info.sensor);
                const double expected = std::max(0.0, std::min(double(info.maxValue), expectedValue(id, t)));
                QVERIFY2(s.value(info.sensor).has_value(), info.key);
                // Factor is 10, 100 or 1000: quantisation error <= 0.05.
                QVERIFY2(std::abs(*s.value(info.sensor) - expected) <= 0.051,
                         qPrintable(QStringLiteral("frame %1 %2: %3 vs %4").arg(i).arg(info.key).arg(*s.value(info.sensor)).arg(expected)));

                const bool egtWindow = i >= 100 && i < 140 && info.sensor == Sensor::Egt;
                const bool oilMotorWindow = i >= 200 && i < 230
                                            && (info.sensor == Sensor::OilPressure || info.sensor == Sensor::MotorSpeed);
                QVERIFY(s.error(info.sensor).has_value());
                QCOMPARE(*s.error(info.sensor), (egtWindow || oilMotorWindow) ? 1.0f : 0.0f);
            }
        }
        QCOMPARE(int(*parser.lastCounter()), 299 & 0xff);
    }

    void engineRunKnownFrames()
    {
        const auto chunks = loadCapture("engine_run.avcap");
        QCOMPARE(chunks.size(), 300);
        TelemetryParser parser;

        // Frame 0, t = 0: exact generator values.
        auto s = *parser.parse(chunks[0].data).sample;
        QCOMPARE(*s.value(Sensor::OilPressure), 350.0f);
        QCOMPARE(*s.value(Sensor::OilTemperature), 90.0f);
        QCOMPARE(*s.value(Sensor::FuelFlow), 100.0f);
        QCOMPARE(*s.value(Sensor::Fuel), 780.0f);
        QCOMPARE(*s.value(Sensor::Egt), 200.0f);
        QCOMPARE(*s.value(Sensor::AirFuelRatio), 14.7f);
        QCOMPARE(*s.value(Sensor::AirTemp), 25.0f);

        // Frame 120 (t = 6 s): inside the EGT error window only.
        s = *parser.parse(chunks[120].data).sample;
        QCOMPARE(*s.error(Sensor::Egt), 1.0f);
        QCOMPARE(*s.error(Sensor::OilPressure), 0.0f);
        QCOMPARE(*s.value(Sensor::FuelFlow), 340.0f);

        // Frame 210 (t = 10.5 s): oil pressure + motor speed errors, ramp complete, fuel = 654.
        s = *parser.parse(chunks[210].data).sample;
        QCOMPARE(*s.error(Sensor::OilPressure), 1.0f);
        QCOMPARE(*s.error(Sensor::MotorSpeed), 1.0f);
        QCOMPARE(*s.error(Sensor::Egt), 0.0f);
        QCOMPARE(*s.value(Sensor::Egt), 350.0f);
        QCOMPARE(*s.value(Sensor::Fuel), 654.0f);

        // Window edges.
        QCOMPARE(*parser.parse(chunks[99].data).sample->error(Sensor::Egt), 0.0f);
        QCOMPARE(*parser.parse(chunks[100].data).sample->error(Sensor::Egt), 1.0f);
        QCOMPARE(*parser.parse(chunks[139].data).sample->error(Sensor::Egt), 1.0f);
        QCOMPARE(*parser.parse(chunks[140].data).sample->error(Sensor::Egt), 0.0f);
        QCOMPARE(*parser.parse(chunks[199].data).sample->error(Sensor::MotorSpeed), 0.0f);
        QCOMPARE(*parser.parse(chunks[229].data).sample->error(Sensor::OilPressure), 1.0f);
        QCOMPARE(*parser.parse(chunks[230].data).sample->error(Sensor::OilPressure), 0.0f);
    }

    void fragmentedMatchesAligned()
    {
        const auto aligned = loadCapture("engine_run.avcap");
        const auto fragmented = loadCapture("engine_run_fragmented.avcap");
        QVERIFY(aligned.size() >= 60);
        QVERIFY(fragmented.size() > 1);

        // The capture must really contain split and coalesced frames.
        bool sawSmall = false, sawLarge = false;
        for (const auto &c : fragmented) {
            sawSmall |= c.data.size() < frameLength(30);
            sawLarge |= c.data.size() > frameLength(30);
        }
        QVERIFY(sawSmall && sawLarge);

        TelemetryFramer framer;
        TelemetryParser parser;
        QVector<TelemetrySample> samples;
        for (const auto &chunk : fragmented) {
            for (const QByteArray &frame : framer.feed(chunk.data)) {
                const auto result = parser.parse(frame);
                QVERIFY2(result.ok(), TelemetryParser::statusName(result.status));
                samples.append(*result.sample);
            }
        }
        QCOMPARE(samples.size(), 60);
        QCOMPARE(framer.bufferedBytes(), 0);
        QCOMPARE(framer.discardedBytes(), quint64(0));

        TelemetryParser reference;
        for (int i = 0; i < 60; ++i) {
            const auto expected = *reference.parse(aligned[i].data).sample;
            QCOMPARE(samples[i].counter, expected.counter);
            QVERIFY(samples[i].values == expected.values);
            QVERIFY(samples[i].errors == expected.errors);
        }
    }

    void malformedCapture()
    {
        const auto chunks = loadCapture("malformed.avcap");
        const QVector<Status> expected{
            Status::Ok,               // good(1)
            Status::BadChecksum,      // counter 2
            Status::BadHeader,        // counter 3
            Status::BadFooter,        // counter 4
            Status::Ok,               // good(4): a rejected frame does not consume the counter
            Status::DuplicateCounter, // good(4) again
            Status::Ok,               // counter 5, 2000 > 1000
            Status::Ok,               // counter 6, factor 0
            Status::Ok,               // counter 7, unknown id 0x30
            Status::Ok,               // counter 8, bytes >= 0x80
            Status::Truncated,        // A5 A5 A5
        };
        QCOMPARE(chunks.size(), expected.size());

        TelemetryParser parser;
        QVector<TelemetryParser::Result> results;
        for (int i = 0; i < chunks.size(); ++i) {
            results.append(parser.parse(chunks[i].data));
            QVERIFY2(results[i].status == expected[i],
                     qPrintable(QStringLiteral("case %1: got %2, expected %3").arg(i)
                                    .arg(TelemetryParser::statusName(results[i].status), TelemetryParser::statusName(expected[i]))));
            QCOMPARE(results[i].sample.has_value(), expected[i] == Status::Ok);
        }

        QCOMPARE(*results[0].sample->value(Sensor::OilPressure), 500.0f);
        QCOMPARE(*results[0].sample->value(Sensor::MotorSpeed), 700.0f);
        QCOMPARE(int(results[4].sample->counter), 4);
        QVERIFY(results[6].sample->isEmpty());
        QVERIFY(results[7].sample->isEmpty());
        QVERIFY(!results[8].sample->value(Sensor::OilPressure));
        QCOMPARE(*results[8].sample->value(Sensor::OilTemperature), 123.4f);
        QCOMPARE(*results[9].sample->value(Sensor::OilPressure), float(0x80FF) / 0x80);
    }

    void malformedStreamThroughFramer()
    {
        // As one stream, the framer drops the corrupt checksum/header/footer frames and keeps the trailing partial header.
        const QByteArray stream = CaptureFile::concatenated(loadCapture("malformed.avcap"));
        TelemetryFramer framer;
        TelemetryParser parser;
        QVector<int> counters;
        int badChecksum = 0, duplicates = 0;
        for (const QByteArray &frame : framer.feed(stream)) {
            const auto result = parser.parse(frame);
            if (result.ok())
                counters.append(result.sample->counter);
            badChecksum += result.status == Status::BadChecksum;
            duplicates += result.status == Status::DuplicateCounter;
        }
        QCOMPARE(counters, (QVector<int>{1, 4, 5, 6, 7, 8}));
        QCOMPARE(badChecksum, 0);
        QCOMPARE(duplicates, 1);
        QCOMPARE(framer.bufferedBytes(), 3);
        QVERIFY(framer.discardedBytes() > 0);
    }

    void highBytesAreNotSignExtended()
    {
        const char bytes[4] = {char(0xff), char(0x80), char(0x00), char(0x90)};
        QCOMPARE(TelemetryParser::readU32(bytes), 0x900080ffu);
        QCOMPARE(TelemetryParser::readU16(bytes), quint16(0x80ff));

        // Checksum with a low byte >= 0x80 (legacy packData16 rejected it).
        const QByteArray frame = frameOf(0x7f, {{0x01, 0x000000ff, 1}});
        QCOMPARE(quint8(frame.at(frame.size() - 3)), quint8(0x7f + 1 + 0x01 + 0xff + 0x01));
        TelemetryParser parser;
        const auto result = parser.parse(frame);
        QVERIFY(result.ok());
        QCOMPARE(*result.sample->value(Sensor::OilPressure), 255.0f);
    }

    void counterAbove0x7f()
    {
        TelemetryParser parser;
        QVERIFY(parser.parse(frameOf(0xfe, {})).ok());
        QCOMPARE(parser.parse(frameOf(0xfe, {})).status, Status::DuplicateCounter);
        QVERIFY(parser.parse(frameOf(0xff, {})).ok());
        QVERIFY(parser.parse(frameOf(0x00, {})).ok()); // wrap-around is not a duplicate
        parser.reset();
        QVERIFY(!parser.lastCounter());
        QVERIFY(parser.parse(frameOf(0x00, {})).ok());
    }

    void factorZeroIgnored()
    {
        TelemetryParser parser;
        const auto r = parser.parse(frameOf(1, {{0x02, 50, 0}, {0x03, 50, 1}}));
        QVERIFY(r.ok());
        QVERIFY(!r.sample->value(Sensor::OilTemperature));
        QCOMPARE(*r.sample->value(Sensor::FuelFlow), 50.0f);
    }

    void rangeCheck_data()
    {
        QTest::addColumn<int>("id");
        QTest::addColumn<quint32>("data");
        QTest::addColumn<quint32>("factor");
        QTest::addColumn<bool>("accepted");
        for (const SensorInfo &info : sensors()) {
            const int id = sensorId(info.sensor);
            const quint32 maxTimes10 = quint32(info.maxValue * 10);
            QTest::addRow("%s max", info.key) << id << maxTimes10 << 10u << true;
            QTest::addRow("%s above", info.key) << id << maxTimes10 + 1 << 10u << false;
            QTest::addRow("%s zero", info.key) << id << 0u << 1u << true;
            QTest::addRow("%s error 1", info.key) << int(errorId(info.sensor)) << 1u << 1u << true;
            QTest::addRow("%s error 0.5", info.key) << int(errorId(info.sensor)) << 1u << 2u << true;
            QTest::addRow("%s error 2", info.key) << int(errorId(info.sensor)) << 2u << 1u << false;
        }
    }

    void rangeCheck()
    {
        QFETCH(int, id);
        QFETCH(quint32, data);
        QFETCH(quint32, factor);
        QFETCH(bool, accepted);
        TelemetryParser parser;
        const auto r = parser.parse(frameOf(9, {{quint8(id), data, factor}}));
        QVERIFY(r.ok());
        const bool isError = isErrorId(quint8(id));
        const Sensor sensor = Sensor(isError ? id - kErrorIdOffset : id);
        const auto value = isError ? r.sample->error(sensor) : r.sample->value(sensor);
        QCOMPARE(value.has_value(), accepted);
        if (accepted)
            QCOMPARE(*value, float(data) / factor);
        // Only the targeted slot may be set.
        int set = 0;
        for (int i = 0; i < kSensorCount; ++i)
            set += int(r.sample->values[i].has_value()) + int(r.sample->errors[i].has_value());
        QCOMPARE(set, accepted ? 1 : 0);
    }

    void unknownIdsSkippedAndNotSummed()
    {
        for (quint8 id : {quint8(0x00), quint8(0x10), quint8(0x20), quint8(0x30), quint8(0xff)}) {
            const QByteArray frame = frameOf(3, {{id, 0x12345678, 7}, {0x0b, 4000, 10}});
            // encode() leaves unknown blocks out of the checksum, as the device does.
            const quint16 sum = quint16(3 + 2 + 0x0b + (4000 & 0xff) + (4000 >> 8) + 10);
            QCOMPARE(TelemetryParser::readU16(frame.constData() + frame.size() - 3), sum);
            TelemetryParser parser;
            const auto r = parser.parse(frame);
            QVERIFY2(r.ok(), TelemetryParser::statusName(r.status));
            QCOMPARE(*r.sample->value(Sensor::MotorSpeed), 400.0f);
            int set = 0;
            for (int i = 0; i < kSensorCount; ++i)
                set += int(r.sample->values[i].has_value()) + int(r.sample->errors[i].has_value());
            QCOMPARE(set, 1);
        }
    }

    void reserveByteNotSummed()
    {
        QByteArray frame = frameOf(1, {{0x01, 100, 1}});
        frame[kPreambleLength + 1] = char(0x99); // reserve byte
        TelemetryParser parser;
        QVERIFY(parser.parse(frame).ok());
    }

    void corruptedDataFailsChecksum()
    {
        QByteArray frame = frameOf(1, {{0x01, 100, 1}});
        frame[kPreambleLength + 2] = char(101);
        TelemetryParser parser;
        QCOMPARE(parser.parse(frame).status, Status::BadChecksum);
        // A rejected frame does not consume the counter.
        QVERIFY(parser.parse(frameOf(1, {{0x01, 100, 1}})).ok());
    }

    void lastBlockWins()
    {
        TelemetryParser parser;
        const auto r = parser.parse(frameOf(1, {{0x01, 100, 1}, {0x01, 200, 1}}));
        QVERIFY(r.ok());
        QCOMPARE(*r.sample->value(Sensor::OilPressure), 200.0f);
    }

    void emptyFrame()
    {
        TelemetryParser parser;
        const QByteArray frame = frameOf(5, {});
        QCOMPARE(frame.size(), frameLength(0));
        const auto r = parser.parse(frame);
        QVERIFY(r.ok());
        QVERIFY(r.sample->isEmpty());
    }

    void truncatedNeverReadsOutOfBounds()
    {
        const QByteArray full = frameOf(1, {{0x01, 5000, 10}, {0x15, 1, 1}});
        for (int n = 0; n < full.size(); ++n) {
            TelemetryParser parser;
            // Copy into an exact-size heap buffer so ASan/valgrind catch any overread.
            const QByteArray prefix(full.constData(), n);
            QCOMPARE(parser.parse(prefix).status, Status::Truncated);
            QVERIFY(!parser.lastCounter());
        }
        TelemetryParser parser;
        QVERIFY(parser.parse(full).ok());
        // Trailing bytes beyond the announced length are ignored, like the legacy code.
        parser.reset();
        QVERIFY(parser.parse(full + QByteArray("\x00\x01", 2)).ok());
    }

    void blockCountLargerThanData()
    {
        QByteArray frame = frameOf(1, {{0x01, 5000, 10}});
        frame[kPreambleLength - 1] = char(0xff); // N = 255
        TelemetryParser parser;
        const auto r = parser.parse(frame);
        QCOMPARE(r.status, Status::Truncated);
        QCOMPARE(r.frameLength, frameLength(255));
    }

    void badHeaderEachByte()
    {
        for (int i = 0; i < kHeaderLength; ++i) {
            QByteArray frame = frameOf(1, {});
            frame[i] = char(0xa4);
            TelemetryParser parser;
            QCOMPARE(parser.parse(frame).status, Status::BadHeader);
            QCOMPARE(parser.parse(frame.left(i + 1)).status, Status::BadHeader);
        }
    }

    void garbageInput()
    {
        // Pseudo-random garbage never crashes and never decodes a sample by accident (checksum).
        quint32 seed = 1234;
        auto next = [&seed]() { seed = seed * 1103515245u + 12345u; return quint8(seed >> 16); };
        TelemetryParser parser;
        TelemetryFramer framer;
        for (int round = 0; round < 500; ++round) {
            QByteArray junk;
            const int n = next() % 64;
            for (int i = 0; i < n; ++i)
                junk.append(char(next()));
            if (round % 3 == 0)
                junk.prepend(QByteArray(4, char(0xa5)));
            parser.parse(junk);
            for (const QByteArray &frame : framer.feed(junk))
                parser.parse(frame);
        }
        QVERIFY(framer.bufferedBytes() <= frameLength(255));
    }

    // ---- TelemetryFramer ------------------------------------------------------------------

    void framerByteByByte()
    {
        const QByteArray a = frameOf(1, {{0x01, 5000, 10}});
        const QByteArray b = frameOf(2, {{0x02, 1000, 10}, {0x12, 1, 1}});
        const QByteArray stream = a + b;
        TelemetryFramer framer;
        QVector<QByteArray> frames;
        for (char c : stream)
            frames += framer.feed(QByteArray(1, c));
        QCOMPARE(frames, (QVector<QByteArray>{a, b}));
        QCOMPARE(framer.bufferedBytes(), 0);
    }

    void framerCoalesced()
    {
        QVector<QByteArray> expected;
        QByteArray stream;
        for (int i = 0; i < 10; ++i) {
            expected.append(frameOf(quint8(i), {{0x01, quint32(i * 10), 10}}));
            stream += expected.last();
        }
        TelemetryFramer framer;
        QCOMPARE(framer.feed(stream), expected);
    }

    void framerResyncAfterGarbage()
    {
        const QByteArray a = frameOf(1, {{0x01, 5000, 10}});
        const QByteArray b = frameOf(2, {{0x01, 6000, 10}});
        // Leading garbage that contains partial and false headers.
        const QByteArray garbage = QByteArray("\x00\x55\xa5\xa5\x13\xa5\xa5\xa5\xa5\x01\x02\xa5\xa5\xa5", 14);
        TelemetryFramer framer;
        TelemetryParser parser;
        QVector<int> counters;
        for (const QByteArray &f : framer.feed(garbage))
            counters.append(parser.parse(f).sample ? parser.lastCounter().value() : -1);
        for (const QByteArray &f : framer.feed(a + QByteArray("junk") + b)) {
            const auto r = parser.parse(f);
            QVERIFY(r.ok());
            counters.append(r.sample->counter);
        }
        QCOMPARE(counters, (QVector<int>{1, 2}));
        QCOMPARE(framer.bufferedBytes(), 0);
        QVERIFY(framer.discardedBytes() >= quint64(garbage.size() + 4 - 3));
    }

    void framerFalseHeaderDoesNotStall()
    {
        // A false header announcing N = 0xff (2559 bytes) must not hold back the real frames behind it.
        const QByteArray falseSync = QByteArray("\xa5\xa5\xa5\xa5\x10\xff", 6);
        const QByteArray a = frameOf(1, {{0x01, 5000, 10}});
        const QByteArray b = frameOf(2, {{0x01, 6000, 10}});
        TelemetryFramer framer;
        QCOMPARE(framer.feed(falseSync + a), QVector<QByteArray>{a});
        QCOMPARE(framer.feed(b), QVector<QByteArray>{b});
        QCOMPARE(framer.bufferedBytes(), 0);
        QCOMPARE(framer.discardedBytes(), quint64(falseSync.size()));
    }

    void framerCorruptFrameDoesNotSwallowNext()
    {
        // Payload damaged so that the footer still matches but the checksum does not.
        QByteArray corrupt = frameOf(1, {{0x01, 5000, 10}});
        corrupt[kPreambleLength + 3] = char(0x42);
        const QByteArray next = frameOf(2, {{0x01, 6000, 10}});
        TelemetryFramer framer;
        QCOMPARE(framer.feed(corrupt + next), QVector<QByteArray>{next});
        QCOMPARE(framer.discardedBytes(), quint64(corrupt.size()));
    }

    void framerCounterA5()
    {
        // Counter 0xA5 makes the header look 5 bytes long; the frame must still be found.
        const QByteArray a = frameOf(0xa5, {{0x01, 5000, 10}});
        TelemetryFramer framer;
        QCOMPARE(framer.feed(QByteArray(1, char(0xa5)) + a), QVector<QByteArray>{a});
        QCOMPARE(framer.discardedBytes(), quint64(1));
    }

    void framerKeepsPartialHeader()
    {
        const QByteArray a = frameOf(7, {{0x0b, 100, 1}});
        TelemetryFramer framer;
        QVERIFY(framer.feed(QByteArray("xyz") + a.left(3)).isEmpty());
        QCOMPARE(framer.bufferedBytes(), 3);
        QCOMPARE(framer.feed(a.mid(3)), QVector<QByteArray>{a});
    }

    void framerBadFooterResyncs()
    {
        QByteArray broken = frameOf(1, {{0x01, 5000, 10}});
        broken[broken.size() - 1] = 0x00;
        const QByteArray good = frameOf(2, {{0x01, 5000, 10}});
        TelemetryFramer framer;
        QCOMPARE(framer.feed(broken + good), QVector<QByteArray>{good});
        QCOMPARE(framer.discardedBytes(), quint64(broken.size()));
        framer.reset();
        QCOMPARE(framer.discardedBytes(), quint64(0));
        QCOMPARE(framer.bufferedBytes(), 0);
    }
};

QTEST_GUILESS_MAIN(TestTelemetryParser)
#include "tst_telemetryparser.moc"
