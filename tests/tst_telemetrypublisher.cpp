#include "telemetrymodel.h"
#include "telemetrypublisher.h"
#include "telemetrysample.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QtTest>

#ifdef AVIONIX_HAVE_WEBSOCKETS
#include <QHostAddress>
#include <QWebSocket>
#endif

using namespace Telemetry;

namespace {

QJsonObject parseJsonObject(const QString &text)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    return doc.object();
}

} // namespace

class TestTelemetryPublisher : public QObject
{
    Q_OBJECT

private slots:
    void jsonSerializationMatchesSchema()
    {
        const QString helloRaw = TelemetryPublisher::buildHelloMessage();
        QVERIFY(!helloRaw.contains(QLatin1Char('\n')));
        const QJsonObject hello = parseJsonObject(helloRaw);
        QCOMPARE(hello.value(QStringLiteral("type")).toString(), QStringLiteral("hello"));
        QCOMPARE(hello.value(QStringLiteral("version")).toInt(), TelemetryPublisher::kProtocolVersion);

        const QJsonArray sensorList = hello.value(QStringLiteral("sensors")).toArray();
        QCOMPARE(sensorList.size(), kSensorCount);
        for (int i = 0; i < kSensorCount; ++i) {
            const QJsonObject entry = sensorList.at(i).toObject();
            const SensorInfo &expected = sensors()[static_cast<size_t>(i)];
            QCOMPARE(entry.value(QStringLiteral("key")).toString(), QString::fromLatin1(expected.key));
            QCOMPARE(entry.value(QStringLiteral("label")).toString(), QString::fromLatin1(expected.label));
            QCOMPARE(entry.value(QStringLiteral("max")).toDouble(), static_cast<double>(expected.maxValue));
        }

        TelemetrySnapshot snap;
        snap.lastCounter = 77;
        snap.values[indexOf(Sensor::OilPressure)] = 512.5f;
        snap.values[indexOf(Sensor::MotorSpeed)] = 850.0f;
        snap.errors[indexOf(Sensor::Egt)] = 1.0f;

        const qint64 fixedTs = 1700000000123LL;
        const QString sampleRaw = TelemetryPublisher::buildSampleMessage(snap, fixedTs);
        QVERIFY(!sampleRaw.contains(QLatin1Char('\n')));
        const QJsonObject msg = parseJsonObject(sampleRaw);
        QCOMPARE(msg.value(QStringLiteral("type")).toString(), QStringLiteral("sample"));
        QCOMPARE(msg.value(QStringLiteral("counter")).toInt(), 77);
        QCOMPARE(msg.value(QStringLiteral("ts")).toVariant().toLongLong(), fixedTs);

        const QJsonObject values = msg.value(QStringLiteral("values")).toObject();
        const QJsonObject errors = msg.value(QStringLiteral("errors")).toObject();
        QCOMPARE(values.size(), kSensorCount);
        QCOMPARE(errors.size(), kSensorCount);
        QCOMPARE(values.value(QStringLiteral("oil_pressure")).toDouble(), 512.5);
        QCOMPARE(values.value(QStringLiteral("motor_speed")).toDouble(), 850.0);
        QCOMPARE(errors.value(QStringLiteral("egt")).toInt(), 1);
        QCOMPARE(errors.value(QStringLiteral("oil_pressure")).toInt(), 0);
    }

#ifdef AVIONIX_HAVE_WEBSOCKETS
    void connectReceivesHelloAndInitialSnapshot()
    {
        TelemetryModel model;
        TelemetrySample initial;
        initial.counter = 5;
        initial.setValue(Sensor::OilPressure, 420.0f);
        initial.setValue(Sensor::Fuel, 650.0f);
        initial.setError(Sensor::Egt, 1.0f);
        model.apply(initial);

        TelemetryPublisher publisher(&model);
        QVERIFY(TelemetryPublisher::isSupported());
        QVERIFY(!publisher.isListening());
        QCOMPARE(publisher.clientCount(), 0);
        QCOMPARE(publisher.maxRateHz(), TelemetryPublisher::kDefaultMaxRateHz);

        QSignalSpy listeningSpy(&publisher, &TelemetryPublisher::listeningChanged);
        QSignalSpy connectedSpy(&publisher, &TelemetryPublisher::clientConnected);

        QVERIFY(publisher.start(0));
        QVERIFY(publisher.isListening());
        QVERIFY(publisher.serverPort() > 0);
        QCOMPARE(publisher.serverUrl().scheme(), QStringLiteral("ws"));
        QCOMPARE(listeningSpy.count(), 1);
        QCOMPARE(listeningSpy.at(0).at(0).toBool(), true);

        QWebSocket client;
        QSignalSpy msgSpy(&client, &QWebSocket::textMessageReceived);
        client.open(publisher.serverUrl());

        QTRY_COMPARE_WITH_TIMEOUT(connectedSpy.count(), 1, 5000);
        QCOMPARE(connectedSpy.at(0).at(0).toInt(), 1);
        QCOMPARE(publisher.clientCount(), 1);

        QTRY_COMPARE_WITH_TIMEOUT(msgSpy.count(), 2, 5000);

        const QJsonObject hello = parseJsonObject(msgSpy.at(0).at(0).toString());
        QCOMPARE(hello.value(QStringLiteral("type")).toString(), QStringLiteral("hello"));
        QCOMPARE(hello.value(QStringLiteral("version")).toInt(), 1);
        QCOMPARE(hello.value(QStringLiteral("sensors")).toArray().size(), kSensorCount);

        const QJsonObject snap = parseJsonObject(msgSpy.at(1).at(0).toString());
        QCOMPARE(snap.value(QStringLiteral("type")).toString(), QStringLiteral("sample"));
        QCOMPARE(snap.value(QStringLiteral("counter")).toInt(), 5);
        QVERIFY(snap.value(QStringLiteral("ts")).toVariant().toLongLong() > 0);
        QCOMPARE(snap.value(QStringLiteral("values")).toObject().value(QStringLiteral("oil_pressure")).toDouble(), 420.0);
        QCOMPARE(snap.value(QStringLiteral("values")).toObject().value(QStringLiteral("fuel")).toDouble(), 650.0);
        QCOMPARE(snap.value(QStringLiteral("errors")).toObject().value(QStringLiteral("egt")).toInt(), 1);
        QCOMPARE(snap.value(QStringLiteral("errors")).toObject().value(QStringLiteral("fuel")).toInt(), 0);
    }

    void broadcastsModelUpdatesToClient()
    {
        TelemetryModel model;
        TelemetryPublisher publisher(&model);
        publisher.setMaxRateHz(0); // disable throttle for exact 1:1 delivery
        QVERIFY(publisher.start(0));

        QWebSocket client;
        QSignalSpy msgSpy(&client, &QWebSocket::textMessageReceived);
        client.open(publisher.serverUrl());
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy.count(), 2, 5000);
        msgSpy.clear();

        TelemetrySample s1;
        s1.counter = 10;
        s1.setValue(Sensor::Torque, 125.0f);
        s1.setError(Sensor::Vibration, 1.0f);
        model.apply(s1);

        TelemetrySample s2;
        s2.counter = 11;
        s2.setValue(Sensor::MotorSpeed, 900.0f);
        s2.setError(Sensor::Vibration, 0.0f);
        model.apply(s2);

        QTRY_COMPARE_WITH_TIMEOUT(msgSpy.count(), 2, 5000);

        const QJsonObject first = parseJsonObject(msgSpy.at(0).at(0).toString());
        QCOMPARE(first.value(QStringLiteral("counter")).toInt(), 10);
        QCOMPARE(first.value(QStringLiteral("values")).toObject().value(QStringLiteral("torque")).toDouble(), 125.0);
        QCOMPARE(first.value(QStringLiteral("errors")).toObject().value(QStringLiteral("vibration")).toInt(), 1);

        const QJsonObject second = parseJsonObject(msgSpy.at(1).at(0).toString());
        QCOMPARE(second.value(QStringLiteral("counter")).toInt(), 11);
        QCOMPARE(second.value(QStringLiteral("values")).toObject().value(QStringLiteral("torque")).toDouble(), 125.0);
        QCOMPARE(second.value(QStringLiteral("values")).toObject().value(QStringLiteral("motor_speed")).toDouble(), 900.0);
        QCOMPARE(second.value(QStringLiteral("errors")).toObject().value(QStringLiteral("vibration")).toInt(), 0);
    }

    void multiClientBroadcastAndDisconnect()
    {
        TelemetryModel model;
        TelemetryPublisher publisher(&model);
        publisher.setMaxRateHz(0);
        QVERIFY(publisher.start(0));

        QSignalSpy connectedSpy(&publisher, &TelemetryPublisher::clientConnected);
        QSignalSpy disconnectedSpy(&publisher, &TelemetryPublisher::clientDisconnected);

        QWebSocket client1;
        QWebSocket client2;
        QSignalSpy msgSpy1(&client1, &QWebSocket::textMessageReceived);
        QSignalSpy msgSpy2(&client2, &QWebSocket::textMessageReceived);

        client1.open(publisher.serverUrl());
        client2.open(publisher.serverUrl());

        QTRY_COMPARE_WITH_TIMEOUT(publisher.clientCount(), 2, 5000);
        QCOMPARE(connectedSpy.count(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy1.count(), 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy2.count(), 2, 5000);
        msgSpy1.clear();
        msgSpy2.clear();

        TelemetrySample s1;
        s1.counter = 42;
        s1.setValue(Sensor::OilTemperature, 180.0f);
        model.apply(s1);

        QTRY_COMPARE_WITH_TIMEOUT(msgSpy1.count(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy2.count(), 1, 5000);

        const QJsonObject obj1 = parseJsonObject(msgSpy1.at(0).at(0).toString());
        const QJsonObject obj2 = parseJsonObject(msgSpy2.at(0).at(0).toString());
        QCOMPARE(obj1.value(QStringLiteral("counter")).toInt(), 42);
        QCOMPARE(obj2.value(QStringLiteral("counter")).toInt(), 42);
        QCOMPARE(obj1.value(QStringLiteral("values")).toObject().value(QStringLiteral("oil_temperature")).toDouble(), 180.0);
        QCOMPARE(obj2.value(QStringLiteral("values")).toObject().value(QStringLiteral("oil_temperature")).toDouble(), 180.0);

        // Disconnect client1; client2 must continue receiving broadcasts.
        client1.close();
        QTRY_COMPARE_WITH_TIMEOUT(disconnectedSpy.count(), 1, 5000);
        QCOMPARE(disconnectedSpy.at(0).at(0).toInt(), 1);
        QCOMPARE(publisher.clientCount(), 1);

        msgSpy1.clear();
        msgSpy2.clear();

        TelemetrySample s2;
        s2.counter = 43;
        s2.setValue(Sensor::OilTemperature, 195.0f);
        model.apply(s2);

        QTRY_COMPARE_WITH_TIMEOUT(msgSpy2.count(), 1, 5000);
        QCOMPARE(msgSpy1.count(), 0);
        const QJsonObject afterDisconnect = parseJsonObject(msgSpy2.at(0).at(0).toString());
        QCOMPARE(afterDisconnect.value(QStringLiteral("counter")).toInt(), 43);
        QCOMPARE(afterDisconnect.value(QStringLiteral("values")).toObject().value(QStringLiteral("oil_temperature")).toDouble(), 195.0);
    }

    void throttlingCoalescesToLatestSnapshot()
    {
        TelemetryModel model;
        TelemetryPublisher publisher(&model);
        publisher.setMaxRateHz(5); // 200 ms minimum interval
        QCOMPARE(publisher.maxRateHz(), 5);
        QVERIFY(publisher.start(0));

        QWebSocket client;
        QSignalSpy msgSpy(&client, &QWebSocket::textMessageReceived);
        client.open(publisher.serverUrl());
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy.count(), 2, 5000);
        msgSpy.clear();

        // Burst 25 samples much faster than 5 Hz.
        for (int i = 1; i <= 25; ++i) {
            TelemetrySample s;
            s.counter = static_cast<quint8>(i);
            s.setValue(Sensor::OilPressure, static_cast<float>(i * 10));
            model.apply(s);
        }

        // Wait until the coalesced final sample arrives.
        QTRY_VERIFY_WITH_TIMEOUT(
            !msgSpy.isEmpty()
                && parseJsonObject(msgSpy.last().at(0).toString()).value(QStringLiteral("counter")).toInt() == 25,
            5000);

        // Must have coalesced aggressively (leading edge + trailing coalesced snapshot).
        QVERIFY2(msgSpy.count() <= 3,
                 qPrintable(QStringLiteral("Expected <= 3 throttled messages, got %1").arg(msgSpy.count())));

        const QJsonObject last = parseJsonObject(msgSpy.last().at(0).toString());
        QCOMPARE(last.value(QStringLiteral("counter")).toInt(), 25);
        QCOMPARE(last.value(QStringLiteral("values")).toObject().value(QStringLiteral("oil_pressure")).toDouble(), 250.0);
    }

    void stopDisconnectsClientsAndStopsListening()
    {
        TelemetryModel model;
        TelemetryPublisher publisher(&model);
        QVERIFY(publisher.start(0));

        QSignalSpy listeningSpy(&publisher, &TelemetryPublisher::listeningChanged);
        QSignalSpy pubDisconnectSpy(&publisher, &TelemetryPublisher::clientDisconnected);

        QWebSocket client;
        QSignalSpy clientDisconnectSpy(&client, &QWebSocket::disconnected);
        QSignalSpy msgSpy(&client, &QWebSocket::textMessageReceived);
        client.open(publisher.serverUrl());
        QTRY_COMPARE_WITH_TIMEOUT(msgSpy.count(), 2, 5000);
        QCOMPARE(publisher.clientCount(), 1);
        msgSpy.clear();

        publisher.stop();

        QVERIFY(!publisher.isListening());
        QCOMPARE(publisher.serverPort(), quint16(0));
        QCOMPARE(publisher.clientCount(), 0);
        QCOMPARE(listeningSpy.count(), 1);
        QCOMPARE(listeningSpy.at(0).at(0).toBool(), false);
        QCOMPARE(pubDisconnectSpy.count(), 1);
        QCOMPARE(pubDisconnectSpy.at(0).at(0).toInt(), 0);

        QTRY_COMPARE_WITH_TIMEOUT(clientDisconnectSpy.count(), 1, 5000);

        // Applying samples after stop must not crash or deliver anything.
        TelemetrySample afterStop;
        afterStop.counter = 99;
        afterStop.setValue(Sensor::Fuel, 123.0f);
        model.apply(afterStop);
        QTest::qWait(50);
        QCOMPARE(msgSpy.count(), 0);
    }

    void errorEmittedWhenPortAlreadyBound()
    {
        TelemetryModel model;
        TelemetryPublisher first(&model);
        QVERIFY(first.start(0, QHostAddress::LocalHost));

        TelemetryPublisher second(&model);
        QSignalSpy errSpy(&second, &TelemetryPublisher::errorOccurred);
        QVERIFY(!second.start(first.serverPort(), QHostAddress::LocalHost));
        QVERIFY(!second.isListening());
        QCOMPARE(errSpy.count(), 1);
        QVERIFY(!errSpy.at(0).at(0).toString().isEmpty());
    }
#else
    void stubReportsUnsupported()
    {
        TelemetryModel model;
        TelemetryPublisher publisher(&model);
        QVERIFY(!TelemetryPublisher::isSupported());
        QSignalSpy errSpy(&publisher, &TelemetryPublisher::errorOccurred);
        QVERIFY(!publisher.start(0));
        QVERIFY(!publisher.isListening());
        QCOMPARE(publisher.clientCount(), 0);
        QCOMPARE(errSpy.count(), 1);
    }
#endif
};

QTEST_GUILESS_MAIN(TestTelemetryPublisher)
#include "tst_telemetrypublisher.moc"
