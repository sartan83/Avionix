#include "serialsource.h"

#include <QSignalSpy>
#include <QtTest>

#if defined(Q_OS_LINUX)
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#define AVIONIX_HAVE_PTY 1
#endif

class TestSerialSource : public QObject
{
    Q_OBJECT

private slots:
    void defaultsFollowReadme()
    {
        const SerialPortConfig c;
        QCOMPARE(c.baudRate, 115200);
        QCOMPARE(c.dataBits, QSerialPort::Data8);
        QCOMPARE(c.parity, QSerialPort::OddParity);
        QCOMPARE(c.stopBits, QSerialPort::OneStop);
        QCOMPARE(c.flowControl, QSerialPort::NoFlowControl);

        SerialPortConfig named;
        named.portName = QStringLiteral("COM3");
        SerialSource source(named);
        QCOMPARE(source.description(), QStringLiteral("COM3 @ 115200 8O1"));
        QVERIFY(!source.isActive());
    }

    void startWithoutPortFails()
    {
        SerialSource source;
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);
        QSignalSpy started(&source, &TelemetrySource::started);
        QVERIFY(!source.start());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(started.count(), 0);
    }

    void startOnMissingPortFails()
    {
        SerialPortConfig c;
#ifdef Q_OS_WIN
        c.portName = QStringLiteral("COM250");
#else
        c.portName = QStringLiteral("/dev/avionix-does-not-exist");
#endif
        SerialSource source(c);
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);
        QSignalSpy stopped(&source, &TelemetrySource::stopped);
        QVERIFY(!source.start());
        QVERIFY(!source.isActive());
        QCOMPARE(errors.count(), 1);
        QVERIFY(errors.at(0).at(0).toString().contains(c.portName));
        source.stop();
        QCOMPARE(stopped.count(), 0);
    }

    void detectsPortListChanges()
    {
        SerialSource source;
        source.setPortScanInterval(10);
        QCOMPARE(source.portScanInterval(), 10);
        QStringList ports{QStringLiteral("ttyUSB0")};
        source.setPortLister([&ports] { return ports; });
        QSignalSpy changed(&source, &SerialSource::availablePortsChanged);

        QTRY_COMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toStringList(), ports);
        QCOMPARE(source.availablePorts(), ports);

        QTest::qWait(50);   // unchanged list: no further notifications
        QCOMPARE(changed.count(), 1);

        ports << QStringLiteral("ttyUSB1");
        QTRY_COMPARE(changed.count(), 2);
        QCOMPARE(source.availablePorts(), ports);

        source.setPortScanInterval(0);
        QCOMPARE(source.portScanInterval(), 0);
        ports.clear();
        QTest::qWait(50);
        QCOMPARE(changed.count(), 2);
        source.rescanPorts();   // manual rescan still works
        QCOMPARE(changed.count(), 3);
        QVERIFY(source.availablePorts().isEmpty());
    }

    void readsBytesFromPseudoTerminal()
    {
#ifndef AVIONIX_HAVE_PTY
        QSKIP("pseudo-terminal test only on Linux");
#else
        const int master = posix_openpt(O_RDWR | O_NOCTTY);
        QVERIFY(master >= 0);
        QVERIFY(grantpt(master) == 0);
        QVERIFY(unlockpt(master) == 0);
        const QString slave = QString::fromLocal8Bit(ptsname(master));

        SerialPortConfig c;
        c.portName = slave;
        SerialSource source(c);
        QSignalSpy bytes(&source, &TelemetrySource::bytesReceived);
        QSignalSpy started(&source, &TelemetrySource::started);
        QSignalSpy stopped(&source, &TelemetrySource::stopped);
        QSignalSpy errors(&source, &TelemetrySource::errorOccurred);
        if (!source.start()) {
            ::close(master);
            QSKIP(qPrintable(QStringLiteral("cannot open pty: ") + errors.value(0).value(0).toString()));
        }
        QVERIFY(source.isActive());
        QCOMPARE(started.count(), 1);

        const QByteArray payload("\xa5\xa5\xa5\xa5\x01\x00\x01\x00\x55", 9);
        QCOMPARE(int(::write(master, payload.constData(), size_t(payload.size()))), payload.size());
        QByteArray got;
        QTRY_VERIFY((got = [&] {
            QByteArray all;
            for (const auto &args : bytes)
                all.append(args.at(0).toByteArray());
            return all;
        }()).size() >= payload.size());
        QCOMPARE(got, payload);

        source.stop();
        QVERIFY(!source.isActive());
        QCOMPARE(stopped.count(), 1);
        ::close(master);
#endif
    }
};

QTEST_GUILESS_MAIN(TestSerialSource)
#include "tst_serialsource.moc"
