#ifndef SERIALSOURCE_H
#define SERIALSOURCE_H

#include "telemetrysource.h"

#include <QSerialPort>
#include <QStringList>

#include <functional>

class QTimer;

// Serial line parameters. Defaults follow README "Serial Communication" (115200 8O1, no flow control).
struct SerialPortConfig {
    QString portName;
    qint32 baudRate = 115200;
    QSerialPort::DataBits dataBits = QSerialPort::Data8;
    QSerialPort::Parity parity = QSerialPort::OddParity;
    QSerialPort::StopBits stopBits = QSerialPort::OneStop;
    QSerialPort::FlowControl flowControl = QSerialPort::NoFlowControl;
};

// Real hardware source: owns the QSerialPort and forwards every readyRead chunk as bytesReceived().
// Data arrives through the event loop (no polling). A separate, optional timer only watches the
// list of available ports so the UI can refresh its port picker (availablePortsChanged()).
class SerialSource : public TelemetrySource
{
    Q_OBJECT

public:
    using PortLister = std::function<QStringList()>;

    static constexpr int kDefaultPortScanIntervalMs = 1000;

    explicit SerialSource(QObject *parent = nullptr);
    explicit SerialSource(const SerialPortConfig &config, QObject *parent = nullptr);
    ~SerialSource() override;

    SerialPortConfig config() const { return m_config; }
    void setConfig(const SerialPortConfig &config);   // takes effect on the next start()

    bool isActive() const override;
    QString description() const override;

    // Port names currently reported by the system (cached from the last scan).
    QStringList availablePorts() const { return m_ports; }
    static QStringList systemPorts();

    // 0 disables periodic scanning; rescanPorts() can still be called manually.
    int portScanInterval() const;
    void setPortScanInterval(int ms);
    // Replaces QSerialPortInfo enumeration (tests, platforms with custom device discovery).
    void setPortLister(PortLister lister);

public slots:
    bool start() override;
    void stop() override;
    void rescanPorts();

signals:
    void availablePortsChanged(const QStringList &ports);

private:
    void onReadyRead();
    void onPortError(QSerialPort::SerialPortError error);

    SerialPortConfig m_config;
    QSerialPort *m_port = nullptr;
    QTimer *m_scanTimer = nullptr;
    PortLister m_lister;
    QStringList m_ports;
    bool m_opening = false;
};

#endif // SERIALSOURCE_H
