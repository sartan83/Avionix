#include "capturefile.h"
#include "telemetrymodel.h"
#include "telemetrypipeline.h"

#include <QSignalSpy>
#include <QtTest>

using namespace Telemetry;

class TestTelemetryPipeline : public QObject
{
    Q_OBJECT

private slots:
    void fragmentedCaptureFeedsModel()
    {
        TelemetryModel model;
        TelemetryPipeline pipeline(&model);
        QSignalSpy decoded(&pipeline, &TelemetryPipeline::sampleDecoded);
        QSignalSpy updated(&model, &TelemetryModel::updated);

        const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/engine_run_fragmented.avcap"));
        QVERIFY(!chunks.isEmpty());
        for (const auto &chunk : chunks)
            pipeline.consume(chunk.data);

        QCOMPARE(decoded.count(), 60);
        QCOMPARE(updated.count(), 60);
        QCOMPARE(pipeline.acceptedFrames(), quint64(60));
        QCOMPARE(pipeline.rejectedFrames(), quint64(0));
        const TelemetrySnapshot snapshot = model.snapshot();
        QCOMPARE(int(snapshot.lastCounter), 59);
        QCOMPARE(snapshot.sampleCount, quint64(60));
        QVERIFY(snapshot.value(Sensor::MotorSpeed) > 0.0f);
    }

    void errorWindowsReachModel()
    {
        TelemetryModel model;
        TelemetryPipeline pipeline(&model);
        const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/engine_run.avcap"));
        QCOMPARE(chunks.size(), 300);
        for (int i = 0; i <= 120; ++i)
            pipeline.consume(chunks[i].data);
        QVERIFY(model.snapshot().hasError(Sensor::Egt));
        QVERIFY(!model.snapshot().hasError(Sensor::OilPressure));
        for (int i = 121; i <= 210; ++i)
            pipeline.consume(chunks[i].data);
        const TelemetrySnapshot s = model.snapshot();
        QVERIFY(!s.hasError(Sensor::Egt));
        QVERIFY(s.hasError(Sensor::OilPressure));
        QVERIFY(s.hasError(Sensor::MotorSpeed));
    }

    void splitAndCoalescedChunks()
    {
        TelemetryModel model;
        TelemetryPipeline pipeline(&model);
        const QByteArray a = TelemetryParser::encode(1, {{0x01, 5000, 10}});
        const QByteArray b = TelemetryParser::encode(2, {{0x01, 6000, 10}});
        pipeline.consume(a.left(10));
        pipeline.consume(a.mid(10) + b);
        QCOMPARE(pipeline.acceptedFrames(), quint64(2));
        QCOMPARE(model.snapshot().value(Sensor::OilPressure), 600.0f);
    }

    void duplicatesAndMalformedAreRejected()
    {
        TelemetryModel model;
        TelemetryPipeline pipeline(&model);
        QSignalSpy rejected(&pipeline, &TelemetryPipeline::frameRejected);
        const QByteArray a = TelemetryParser::encode(4, {{0x0b, 7000, 10}});
        pipeline.consume(a + a);
        QCOMPARE(pipeline.acceptedFrames(), quint64(1));
        QCOMPARE(pipeline.rejectedFrames(), quint64(1));
        QCOMPARE(rejected.count(), 1);
        QCOMPARE(model.snapshot().value(Sensor::MotorSpeed), 700.0f);

        const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/malformed.avcap"));
        QVERIFY(!chunks.isEmpty());
        pipeline.reset();
        for (const auto &chunk : chunks)
            pipeline.consume(chunk.data);
        QVERIFY(pipeline.rejectedFrames() > 0);
    }
};

QTEST_GUILESS_MAIN(TestTelemetryPipeline)
#include "tst_telemetrypipeline.moc"
