// Process_message is part of the app target, not avionix_core: compile it into this test directly.
#include "process_message.cpp"
#include "moc_process_message.cpp"

#include "capturefile.h"
#include "telemetrymodel.h"

#include <QSignalSpy>
#include <QtTest>

using namespace Telemetry;

class TestProcessMessage : public QObject
{
    Q_OBJECT

private slots:
    void legacyIdsMatchProtocol()
    {
        QCOMPARE(int(OIL_PRESSURE), 0x01);
        QCOMPARE(int(AIR_TEMP), 0x0f);
        QCOMPARE(int(OIL_PRESSURE_SENSOR_ERROR), 0x11);
        QCOMPARE(int(AIR_TEMP_SENSOR_ERROR), 0x1f);
        QCOMPARE(int(HEADER_VALUE), 0xa5);
        QCOMPARE(int(FOOTER_VALUE), 0x55);
    }

    void initialFlagsAreZero()
    {
        Process_message handler;
        const QMap<char, float> flags = handler.getFlags();
        QCOMPARE(flags.size(), 2 * kSensorCount);
        for (auto it = flags.begin(); it != flags.end(); ++it)
            QCOMPARE(it.value(), 0.0f);
    }

    void packDataIsUnsigned()
    {
        Process_message handler;
        uint32_t v32 = 0;
        handler.packData32(char(0xff), char(0x80), char(0x00), char(0x00), &v32);
        QCOMPARE(v32, uint32_t(0x80ff));
        uint16_t v16 = 0;
        handler.packData16(char(0x90), char(0x01), &v16);
        QCOMPARE(v16, uint16_t(0x0190));
    }

    void fragmentedCaptureFeedsInjectedModel()
    {
        TelemetryModel model;
        Process_message handler(&model);
        QCOMPARE(handler.model(), &model);
        QSignalSpy gauge(&handler, &Process_message::updateGauge);
        QSignalSpy plot(&handler, &Process_message::updatePlot);
        QSignalSpy table(&handler, &Process_message::updateTable);
        QSignalSpy modelSpy(&model, &TelemetryModel::updated);

        const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/engine_run_fragmented.avcap"));
        QVERIFY(!chunks.isEmpty());
        for (const auto &chunk : chunks) {
            handler.setRawData(chunk.data);
            handler.processData();
        }
        QCOMPARE(gauge.count(), 60);
        QCOMPARE(plot.count(), 60);
        QCOMPARE(table.count(), 60);
        QCOMPARE(modelSpy.count(), 60);
        QCOMPARE(handler.rejectedFrames(), quint64(0));

        const TelemetrySnapshot snapshot = model.snapshot();
        QCOMPARE(int(snapshot.lastCounter), 59);
        QCOMPARE(snapshot.sampleCount, quint64(60));
        const QMap<char, float> flags = handler.getFlags();
        QCOMPARE(flags[char(OIL_PRESSURE)], snapshot.value(Sensor::OilPressure));
        QCOMPARE(flags[char(FUEL)], snapshot.value(Sensor::Fuel));
        QVERIFY(flags[char(MOTOR_SPEED)] > 0.0f);
    }

    void errorWindowVisibleInFlags()
    {
        Process_message handler;
        const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/engine_run.avcap"));
        QCOMPARE(chunks.size(), 300);
        for (int i = 0; i <= 120; ++i) {
            handler.setRawData(chunks[i].data);
            handler.processData();
        }
        QCOMPARE(handler.getFlags()[char(EGT_SENSOR_ERROR)], 1.0f);
        QCOMPARE(handler.getFlags()[char(OIL_PRESSURE_SENSOR_ERROR)], 0.0f);
        for (int i = 121; i <= 210; ++i) {
            handler.setRawData(chunks[i].data);
            handler.processData();
        }
        const QMap<char, float> flags = handler.getFlags();
        QCOMPARE(flags[char(EGT_SENSOR_ERROR)], 0.0f);
        QCOMPARE(flags[char(OIL_PRESSURE_SENSOR_ERROR)], 1.0f);
        QCOMPARE(flags[char(MOTOR_SPEED_SENSOR_ERROR)], 1.0f);
    }

    void setRawDataAccumulatesUntilProcessed()
    {
        // Legacy overwrote rawData; chunks queued before processData() must not be lost.
        Process_message handler;
        QSignalSpy gauge(&handler, &Process_message::updateGauge);
        const QByteArray a = TelemetryParser::encode(1, {{0x01, 5000, 10}});
        const QByteArray b = TelemetryParser::encode(2, {{0x01, 6000, 10}});
        handler.setRawData(a.left(10));
        handler.setRawData(a.mid(10) + b);
        handler.processData();
        QCOMPARE(gauge.count(), 2);
        QCOMPARE(handler.getFlags()[char(OIL_PRESSURE)], 600.0f);
        handler.processData(); // nothing pending
        QCOMPARE(gauge.count(), 2);
    }

    void duplicatesAreRejected()
    {
        Process_message handler;
        QSignalSpy gauge(&handler, &Process_message::updateGauge);
        const QByteArray a = TelemetryParser::encode(4, {{0x0b, 7000, 10}});
        handler.setRawData(a + a);
        handler.processData();
        QCOMPARE(gauge.count(), 1);
        QCOMPARE(handler.rejectedFrames(), quint64(1));
        QCOMPARE(handler.getFlags()[char(MOTOR_SPEED)], 700.0f);
    }
};

QTEST_GUILESS_MAIN(TestProcessMessage)
#include "tst_telemetryparser_wrapper.moc"
