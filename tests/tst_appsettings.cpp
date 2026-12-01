#include "appsettings.h"

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TestAppSettings : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        m_ini = m_dir.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction()));
        QFile::remove(m_ini);
    }

    void defaults()
    {
        AppSettings s(m_ini);
        QCOMPARE(s.fileName(), m_ini);

        const AppSettings::SerialConfig c = s.serialConfig();
        QVERIFY(c.portName.isEmpty());
        QCOMPARE(c.baudRate, 115200);
        QCOMPARE(c.dataBits, QSerialPort::Data8);
        QCOMPARE(c.parity, QSerialPort::OddParity);
        QCOMPARE(c.stopBits, QSerialPort::OneStop);
        QCOMPARE(c.flowControl, QSerialPort::NoFlowControl);

        QCOMPARE(s.notificationsEnabled(), true);
        QCOMPARE(s.theme(), QStringLiteral("dark"));
        QVERIFY(s.lastCaptureFile().isEmpty());
        QVERIFY(s.lastCsvDirectory().isEmpty());
        QCOMPARE(s.publisherEnabled(), false);
        QCOMPARE(s.publisherPort(), 8765);
        QVERIFY(s.windowGeometry().isEmpty());
        QVERIFY(s.windowState().isEmpty());
    }

    void defaultConstructorUsesAvionixOrganization()
    {
        AppSettings s;
        const QSettings native(QStringLiteral("Avionix"), QStringLiteral("Avionix"));
        QCOMPARE(s.fileName(), native.fileName());
    }

    void serialRoundTrip()
    {
        AppSettings::SerialConfig c;
        c.portName = QStringLiteral("/dev/ttyUSB7");
        c.baudRate = 250000;
        c.dataBits = QSerialPort::Data7;
        c.parity = QSerialPort::EvenParity;
        c.stopBits = QSerialPort::TwoStop;
        c.flowControl = QSerialPort::HardwareControl;
        {
            AppSettings s(m_ini);
            s.setSerialConfig(c);
            QCOMPARE(s.serialConfig(), c);
        }
        AppSettings reopened(m_ini);
        QCOMPARE(reopened.serialConfig(), c);
    }

    void scalarRoundTrip()
    {
        const QByteArray geometry("\x01\x02\x00\xff geometry", 13);
        const QByteArray state("\x00\x00\x00\xffstate", 9);
        {
            AppSettings s(m_ini);
            s.setNotificationsEnabled(false);
            s.setTheme(QStringLiteral("light"));
            s.setLastCaptureFile(QStringLiteral("/data/run 1/nominal.avcap"));
            s.setLastCsvDirectory(QStringLiteral("C:/Users/test/Documents/Avionix"));
            s.setPublisherEnabled(true);
            s.setPublisherPort(9001);
            s.setWindowGeometry(geometry);
            s.setWindowState(state);
        }
        AppSettings s(m_ini);
        QCOMPARE(s.notificationsEnabled(), false);
        QCOMPARE(s.theme(), QStringLiteral("light"));
        QCOMPARE(s.lastCaptureFile(), QStringLiteral("/data/run 1/nominal.avcap"));
        QCOMPARE(s.lastCsvDirectory(), QStringLiteral("C:/Users/test/Documents/Avionix"));
        QCOMPARE(s.publisherEnabled(), true);
        QCOMPARE(s.publisherPort(), 9001);
        QCOMPARE(s.windowGeometry(), geometry);
        QCOMPARE(s.windowState(), state);
    }

    void changedEmittedOnlyOnRealChanges()
    {
        AppSettings s(m_ini);
        QSignalSpy spy(&s, &AppSettings::changed);

        s.setTheme(QStringLiteral("dark")); // already the default
        s.setNotificationsEnabled(true);
        s.setPublisherPort(8765);
        s.setSerialConfig(AppSettings::SerialConfig());
        QCOMPARE(spy.count(), 0);

        s.setTheme(QStringLiteral("light"));
        QCOMPARE(spy.count(), 1);
        s.setTheme(QStringLiteral("light"));
        QCOMPARE(spy.count(), 1);

        AppSettings::SerialConfig c;
        c.portName = QStringLiteral("COM3");
        s.setSerialConfig(c);
        QCOMPARE(spy.count(), 2);
        s.setSerialConfig(c);
        QCOMPARE(spy.count(), 2);

        s.setPublisherEnabled(true);
        s.setLastCaptureFile(QStringLiteral("a.avcap"));
        s.setLastCsvDirectory(QStringLiteral("/tmp"));
        s.setWindowGeometry("g");
        s.setWindowState("s");
        s.setNotificationsEnabled(false);
        s.setPublisherPort(1234);
        QCOMPARE(spy.count(), 9);
    }

    void invalidValuesFallBackToDefaults()
    {
        {
            QSettings raw(m_ini, QSettings::IniFormat);
            raw.setValue(QStringLiteral("serial/baudRate"), QStringLiteral("fast"));
            raw.setValue(QStringLiteral("serial/dataBits"), 42);
            raw.setValue(QStringLiteral("serial/parity"), -7);
            raw.setValue(QStringLiteral("serial/stopBits"), 9);
            raw.setValue(QStringLiteral("serial/flowControl"), 5);
            raw.setValue(QStringLiteral("publisher/port"), 70000);
            raw.setValue(QStringLiteral("ui/theme"), QString());
        }
        AppSettings s(m_ini);
        QCOMPARE(s.serialConfig(), AppSettings::SerialConfig());
        QCOMPARE(s.publisherPort(), 8765);
        QCOMPARE(s.theme(), QStringLiteral("dark"));

        s.setPublisherPort(0);
        QCOMPARE(s.publisherPort(), 8765);
        s.setTheme(QStringLiteral("   "));
        QCOMPARE(s.theme(), QStringLiteral("dark"));
    }

    void twoInstancesShareTheStore()
    {
        AppSettings writer(m_ini);
        AppSettings reader(m_ini);
        writer.setTheme(QStringLiteral("high-contrast"));
        writer.sync();
        reader.sync();
        QCOMPARE(reader.theme(), QStringLiteral("high-contrast"));
    }

    void resetToDefaults()
    {
        AppSettings s(m_ini);
        s.setTheme(QStringLiteral("light"));
        s.setPublisherPort(1);
        QSignalSpy spy(&s, &AppSettings::changed);
        s.resetToDefaults();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(s.theme(), QStringLiteral("dark"));
        QCOMPARE(s.publisherPort(), 8765);
        s.resetToDefaults();
        QCOMPARE(spy.count(), 1);
    }

private:
    QTemporaryDir m_dir;
    QString m_ini;
};

QTEST_GUILESS_MAIN(TestAppSettings)
#include "tst_appsettings.moc"
