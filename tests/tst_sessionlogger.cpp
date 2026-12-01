#include "sessionlogger.h"
#include "telemetrymodel.h"
#include "telemetrysample.h"

#include <QFile>
#include <QLocale>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace Telemetry;

namespace {

const char kHeader[] =
        "timestamp,counter,"
        "OIL PRESSURE,OIL TEMPERATURE,FUEL FLOW,FUEL,EGT,TORQUE,INDICATED POWER,FRICTIONAL POWER,"
        "THERMAL EFFICIENCY,AIR FUEL RATIO,MOTOR SPEED,OUTPUT AIR SPEED,VIBRATION,BODY TEMP,AIR TEMP,"
        "OIL PRESSURE SENSOR ERROR,OIL TEMPERATURE SENSOR ERROR,FUEL FLOW SENSOR ERROR,FUEL SENSOR ERROR,"
        "EGT SENSOR ERROR,TORQUE SENSOR ERROR,INDICATED POWER SENSOR ERROR,FRICTIONAL POWER SENSOR ERROR,"
        "THERMAL EFFICIENCY SENSOR ERROR,AIR FUEL RATIO SENSOR ERROR,MOTOR SPEED SENSOR ERROR,"
        "OUTPUT AIR SPEED SENSOR ERROR,VIBRATION SENSOR ERROR,BODY TEMP SENSOR ERROR,AIR TEMP SENSOR ERROR";

QByteArray readAll(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QDateTime t0()
{
    return QDateTime(QDate(2026, 12, 1), QTime(9, 0, 0, 0), Qt::UTC);
}

} // namespace

class TestSessionLogger : public QObject
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        QLocale::setDefault(QLocale::c());
    }

    void headerHasTimestampCounterSensorsAndErrors()
    {
        QCOMPARE(SessionLogger::headerLine(), QString::fromLatin1(kHeader));
        QCOMPARE(SessionLogger::headerLine().split(',').size(), 2 + 2 * kSensorCount);
    }

    void writesOneRowPerMessageExactly()
    {
        // Numbers must not follow the user's locale (German would give "350,5").
        QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));

        QTemporaryDir dir;
        const QString path = dir.filePath("session.csv");
        SessionLogger logger;
        int tick = 0;
        logger.setClock([&tick] { return t0().addMSecs(250 * tick++); });

        TelemetryModel model;
        connect(&model, &TelemetryModel::updated, &logger, &SessionLogger::log);

        QSignalSpy started(&logger, &SessionLogger::started);
        QSignalSpy stopped(&logger, &SessionLogger::stopped);
        QVERIFY(logger.start(path));
        QVERIFY(logger.isActive());
        QCOMPARE(logger.currentPath(), path);
        QCOMPARE(started.count(), 1);

        TelemetrySample a;
        a.counter = 7;
        a.setValue(Sensor::OilPressure, 350.5f);
        a.setValue(Sensor::AirFuelRatio, 14.7f);
        a.setValue(Sensor::MotorSpeed, 1000.f);
        a.setError(Sensor::Egt, 1.f);
        model.apply(a);

        TelemetrySample b;   // partial frame: other sensors keep their previous value
        b.counter = 8;
        b.setValue(Sensor::Torque, 0.125f);
        b.setValue(Sensor::AirTemp, 25.25f);
        b.setError(Sensor::Egt, 0.f);
        model.apply(b);

        QCOMPARE(logger.rowCount(), quint64(2));
        logger.stop();
        QVERIFY(!logger.isActive());
        QCOMPARE(stopped.count(), 1);
        QCOMPARE(logger.currentPath(), path);

        model.apply(a);   // ignored after stop()
        QCOMPARE(logger.rowCount(), quint64(2));

        const QByteArray expected = QByteArray(kHeader) + "\n"
                "2026-12-01T09:00:00.000Z,7,350.5,0,0,0,0,0,0,0,0,14.7,1000,0,0,0,0,"
                "0,0,0,0,1,0,0,0,0,0,0,0,0,0,0\n"
                "2026-12-01T09:00:00.250Z,8,350.5,0,0,0,0,0.125,0,0,0,14.7,1000,0,0,0,25.25,"
                "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0\n";
        QCOMPARE(readAll(path), expected);
    }

    void rowFormatting()
    {
        TelemetrySnapshot snap;
        snap.values[indexOf(Sensor::OilPressure)] = 0.1f;
        snap.values[indexOf(Sensor::Fuel)] = 123456.7f;
        snap.values[indexOf(Sensor::Vibration)] = 1e-6f;
        TelemetrySample sample;
        sample.counter = 255;
        const QString row = SessionLogger::formatRow(
                QDateTime(QDate(2026, 1, 2), QTime(3, 4, 5, 6), Qt::UTC), snap, sample);
        const QStringList cols = row.split(',');
        QCOMPARE(cols.size(), 2 + 2 * kSensorCount);
        QCOMPARE(cols[0], QStringLiteral("2026-01-02T03:04:05.006Z"));
        QCOMPARE(cols[1], QStringLiteral("255"));
        QCOMPARE(cols[2 + indexOf(Sensor::OilPressure)], QStringLiteral("0.1"));
        QCOMPARE(cols[2 + indexOf(Sensor::Fuel)], QStringLiteral("123456.7"));
        QCOMPARE(cols[2 + indexOf(Sensor::Vibration)], QStringLiteral("1e-06"));
    }

    void restartTruncates()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("s.csv");
        SessionLogger logger;
        logger.setClock(&t0);
        QVERIFY(logger.start(path));
        logger.log(TelemetrySnapshot{}, TelemetrySample{});
        logger.stop();
        QVERIFY(logger.start(path));
        QCOMPARE(logger.rowCount(), quint64(0));
        logger.stop();
        QCOMPARE(readAll(path), QByteArray(kHeader) + "\n");
    }

    void saveAsCopiesAndOverwrites()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("live.csv");
        const QString dest = dir.filePath("export.csv");
        QFile existing(dest);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        existing.write("old content that must disappear");
        existing.close();

        SessionLogger logger;
        logger.setClock(&t0);
        QVERIFY(logger.start(path));
        logger.log(TelemetrySnapshot{}, TelemetrySample{});
        QVERIFY(logger.saveAs(dest));          // while active: contains everything logged so far
        QCOMPARE(readAll(dest), readAll(path));
        logger.log(TelemetrySnapshot{}, TelemetrySample{});
        logger.stop();
        QVERIFY(logger.saveAs(dest));          // after stop
        QCOMPARE(readAll(dest), readAll(path));
        QCOMPARE(readAll(dest).count('\n'), 3);
        QVERIFY(logger.saveAs(path));          // same file: no-op
    }

    void saveAsWithoutSessionFails()
    {
        SessionLogger logger;
        QSignalSpy errors(&logger, &SessionLogger::errorOccurred);
        QTemporaryDir dir;
        QVERIFY(!logger.saveAs(dir.filePath("x.csv")));
        QCOMPARE(errors.count(), 1);
    }

    void startFailsOnUnwritablePath()
    {
        SessionLogger logger;
        QSignalSpy errors(&logger, &SessionLogger::errorOccurred);
        QTemporaryDir dir;
        QVERIFY(!logger.start(dir.filePath("missing/dir/s.csv")));
        QVERIFY(!logger.isActive());
        QCOMPARE(errors.count(), 1);
        QVERIFY(!logger.errorString().isEmpty());
    }

    void defaultPathIsUsedWhenEmpty()
    {
        SessionLogger logger;
        QVERIFY(logger.start());
        const QString path = logger.currentPath();
        QVERIFY(path.endsWith(".csv"));
        QVERIFY(QFile::exists(path));
        logger.stop();
        QVERIFY(readAll(path).startsWith("timestamp,counter,"));   // UTF-8, no BOM
        QFile::remove(path);
    }
};

QTEST_GUILESS_MAIN(TestSessionLogger)
#include "tst_sessionlogger.moc"
