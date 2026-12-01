#include "capturefile.h"
#include "fakesource.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QtTest>

namespace {

QString dataFile(const char *name)
{
    return QStringLiteral(AVIONIX_TEST_DATA_DIR "/") + QLatin1String(name);
}

QByteArray received(const QSignalSpy &spy)
{
    QByteArray all;
    for (const QList<QVariant> &args : spy)
        all.append(args.at(0).toByteArray());
    return all;
}

} // namespace

class TestFakeSource : public QObject
{
    Q_OBJECT

private slots:
    void replaysCaptureByteExact_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("engine_run") << dataFile("engine_run.avcap");
        QTest::newRow("engine_run_fragmented") << dataFile("engine_run_fragmented.avcap");
    }

    void replaysCaptureByteExact()
    {
        QFETCH(QString, file);
        QString error;
        const QVector<CaptureFile::Chunk> chunks = CaptureFile::read(file, &error);
        QVERIFY2(!chunks.isEmpty(), qPrintable(error));

        FakeSource source(file);
        source.setSpeedFactor(1000.0);
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QSignalSpy started(&source, &TelemetrySource::started);
        QSignalSpy stopped(&source, &TelemetrySource::stopped);
        QSignalSpy finished(&source, &FakeSource::finished);
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);

        QVERIFY(source.start());
        QVERIFY(source.isActive());
        QCOMPARE(started.count(), 1);
        QCOMPARE(source.chunkCount(), int(chunks.size()));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 30000);
        QCOMPARE(stopped.count(), 1);
        QVERIFY(!source.isActive());
        QCOMPARE(errors.count(), 0);
        QCOMPARE(bytes.count(), int(chunks.size()));
        for (int i = 0; i < chunks.size(); ++i)
            QCOMPARE(bytes.at(i).at(0).toByteArray(), chunks[i].data);
        QCOMPARE(received(bytes), CaptureFile::concatenated(chunks));
        QCOMPARE(source.position(), int(chunks.size()));
        QCOMPARE(source.loopCount(), 1);
    }

    void startNeverEmitsSynchronously()
    {
        FakeSource source;
        source.setChunks({{0, "a"}, {0, "b"}});
        source.setSpeedFactor(0);
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QVERIFY(source.start());
        QCOMPARE(bytes.count(), 0);
        QTRY_COMPARE(bytes.count(), 2);
        QCOMPARE(received(bytes), QByteArray("ab"));
    }

    void honorsChunkDelays()
    {
        FakeSource source;
        source.setChunks({{0, "a"}, {300, "b"}});
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QSignalSpy finished(&source, &FakeSource::finished);
        QElapsedTimer clock;
        clock.start();
        QVERIFY(source.start());
        QTRY_COMPARE(bytes.count(), 1);
        QTest::qWait(100);
        QCOMPARE(bytes.count(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
        QVERIFY2(clock.elapsed() >= 290, qPrintable(QString::number(clock.elapsed())));
        QCOMPARE(received(bytes), QByteArray("ab"));
    }

    void speedFactorScalesDelays()
    {
        FakeSource source;
        source.setChunks({{0, "a"}, {4000, "b"}});
        source.setSpeedFactor(40.0);   // 4000 ms -> 100 ms
        QCOMPARE(source.speedFactor(), 40.0);
        QSignalSpy finished(&source, &FakeSource::finished);
        QElapsedTimer clock;
        clock.start();
        QVERIFY(source.start());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QVERIFY2(clock.elapsed() >= 90 && clock.elapsed() < 3000, qPrintable(QString::number(clock.elapsed())));
    }

    void loopsUntilStopped()
    {
        FakeSource source;
        source.setChunks({{0, "x"}, {1, "y"}, {1, "z"}});
        source.setLoop(true);
        source.setSpeedFactor(0);
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QSignalSpy finished(&source, &FakeSource::finished);
        QSignalSpy stopped(&source, &TelemetrySource::stopped);
        QVERIFY(source.start());
        QTRY_VERIFY(bytes.count() >= 7);
        QVERIFY(source.loopCount() >= 2);
        QVERIFY(source.isActive());
        QCOMPARE(finished.count(), 0);
        QVERIFY(received(bytes).startsWith("xyzxyzx"));

        source.stop();
        QVERIFY(!source.isActive());
        QCOMPARE(stopped.count(), 1);
        const int count = bytes.count();
        QTest::qWait(50);
        QCOMPARE(bytes.count(), count);
        QCOMPARE(finished.count(), 0);
    }

    void restartReplaysFromBeginning()
    {
        FakeSource source;
        source.setChunks({{0, "1"}, {1000, "2"}});
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QVERIFY(source.start());
        QTRY_COMPARE(bytes.count(), 1);
        source.stop();
        QVERIFY(source.start());
        QCOMPARE(source.position(), 0);
        QTRY_COMPARE(bytes.count(), 2);
        QCOMPARE(received(bytes), QByteArray("11"));
        source.stop();
    }

    void stopFromReceiverOnLastChunk()
    {
        FakeSource source;
        source.setChunks({{0, "only"}});
        QSignalSpy finished(&source, &FakeSource::finished);
        QSignalSpy stopped(&source, &TelemetrySource::stopped);
        connect(&source, &TelemetrySource::bytesReceived, &source, &FakeSource::stop);
        QVERIFY(source.start());
        QTRY_COMPARE(stopped.count(), 1);
        QTest::qWait(20);
        QCOMPARE(stopped.count(), 1);
        QCOMPARE(finished.count(), 0);
    }

    void missingFileReportsError()
    {
        FakeSource source(dataFile("does_not_exist.avcap"));
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);
        QSignalSpy started(&source, &TelemetrySource::started);
        QVERIFY(!source.start());
        QVERIFY(!source.isActive());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(started.count(), 0);
    }

    void emptyChunksReportError()
    {
        FakeSource source;
        source.setChunks({});
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);
        QVERIFY(!source.start());
        QCOMPARE(errors.count(), 1);
    }

    void describesItself()
    {
        FakeSource source(dataFile("engine_run.avcap"));
        source.setSpeedFactor(2);
        source.setLoop(true);
        QCOMPARE(source.description(), QStringLiteral("Replay engine_run.avcap (x2, loop)"));
    }
};

QTEST_GUILESS_MAIN(TestFakeSource)
#include "tst_fakesource.moc"
