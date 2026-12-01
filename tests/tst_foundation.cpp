#include "capturefile.h"
#include "telemetrymodel.h"
#include "telemetrysample.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace Telemetry;

class TestFoundation : public QObject
{
    Q_OBJECT

private slots:
    void sensorTableMatchesProtocolIds()
    {
        QCOMPARE(int(sensors().size()), kSensorCount);
        for (int i = 0; i < kSensorCount; ++i)
            QCOMPARE(int(sensorId(sensors()[i].sensor)), i + 1);
        QCOMPARE(int(errorId(Sensor::AirTemp)), 0x1f);
        QCOMPARE(frameLength(30), 309);
    }

    void modelMergesPartialSamples()
    {
        TelemetryModel model;
        QSignalSpy spy(&model, &TelemetryModel::updated);
        TelemetrySample a;
        a.counter = 1;
        a.setValue(Sensor::OilPressure, 42.f);
        a.setError(Sensor::Egt, 1.f);
        model.apply(a);
        TelemetrySample b;
        b.counter = 2;
        b.setValue(Sensor::Torque, 7.f);
        model.apply(b);
        QCOMPARE(spy.count(), 2);
        const TelemetrySnapshot s = model.snapshot();
        QCOMPARE(s.value(Sensor::OilPressure), 42.f);
        QCOMPARE(s.value(Sensor::Torque), 7.f);
        QVERIFY(s.hasError(Sensor::Egt));
        QCOMPARE(int(s.lastCounter), 2);
        QCOMPARE(s.sampleCount, quint64(2));
        model.reset();
        QCOMPARE(model.snapshot().value(Sensor::OilPressure), 0.f);
    }

    void captureRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("x.avcap");
        QVector<CaptureFile::Chunk> chunks{{0, QByteArray("\xa5\xa5", 2)}, {50, QByteArray("abc")}};
        QVERIFY(CaptureFile::write(path, chunks));
        QString error;
        const auto back = CaptureFile::read(path, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(back.size(), 2);
        QCOMPARE(back[1].delayMs, 50u);
        QCOMPARE(CaptureFile::concatenated(back), QByteArray("\xa5\xa5" "abc", 5));
    }

    void bundledCapturesAreReadable()
    {
        for (const char *name : {"engine_run.avcap", "engine_run_fragmented.avcap", "malformed.avcap"}) {
            QString error;
            const auto chunks = CaptureFile::read(QStringLiteral(AVIONIX_TEST_DATA_DIR "/") + name, &error);
            QVERIFY2(!chunks.isEmpty(), qPrintable(name + QStringLiteral(": ") + error));
        }
    }
};

QTEST_GUILESS_MAIN(TestFoundation)
#include "tst_foundation.moc"
