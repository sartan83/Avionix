#include "serialsource.h"

#include <QSerialPortInfo>
#include <QTimer>

SerialSource::SerialSource(QObject *parent)
    : SerialSource(SerialPortConfig{}, parent)
{
}

SerialSource::SerialSource(const SerialPortConfig &config, QObject *parent)
    : TelemetrySource(parent)
    , m_config(config)
    , m_port(new QSerialPort(this))
    , m_scanTimer(new QTimer(this))
    , m_lister(&SerialSource::systemPorts)
{
    connect(m_port, &QSerialPort::readyRead, this, &SerialSource::onReadyRead);
    connect(m_port, &QSerialPort::errorOccurred, this, &SerialSource::onPortError);
    connect(m_scanTimer, &QTimer::timeout, this, &SerialSource::rescanPorts);

    m_ports = m_lister();
    m_scanTimer->setInterval(kDefaultPortScanIntervalMs);
    m_scanTimer->start();
}

SerialSource::~SerialSource()
{
    if (m_port->isOpen())
        m_port->close();
}

void SerialSource::setConfig(const SerialPortConfig &config)
{
    m_config = config;
}

bool SerialSource::isActive() const
{
    return m_port->isOpen();
}

QString SerialSource::description() const
{
    const char *parity = "N";
    switch (m_config.parity) {
    case QSerialPort::EvenParity: parity = "E"; break;
    case QSerialPort::OddParity: parity = "O"; break;
    case QSerialPort::SpaceParity: parity = "S"; break;
    case QSerialPort::MarkParity: parity = "M"; break;
    default: break;
    }
    const QString stop = m_config.stopBits == QSerialPort::OneAndHalfStop
            ? QStringLiteral("1.5")
            : QString::number(int(m_config.stopBits));
    return QStringLiteral("%1 @ %2 %3%4%5")
            .arg(m_config.portName.isEmpty() ? QStringLiteral("<no port>") : m_config.portName)
            .arg(m_config.baudRate)
            .arg(int(m_config.dataBits))
            .arg(QLatin1String(parity))
            .arg(stop);
}

QStringList SerialSource::systemPorts()
{
    QStringList names;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos)
        names.append(info.portName());
    names.sort();
    return names;
}

int SerialSource::portScanInterval() const
{
    return m_scanTimer->isActive() ? m_scanTimer->interval() : 0;
}

void SerialSource::setPortScanInterval(int ms)
{
    if (ms <= 0) {
        m_scanTimer->stop();
        return;
    }
    m_scanTimer->start(ms);
}

void SerialSource::setPortLister(PortLister lister)
{
    m_lister = lister ? std::move(lister) : PortLister(&SerialSource::systemPorts);
}

bool SerialSource::start()
{
    if (m_port->isOpen())
        return true;
    if (m_config.portName.isEmpty()) {
        emit errorOccurred(tr("No serial port selected"));
        return false;
    }

    m_port->setPortName(m_config.portName);
    m_port->setBaudRate(m_config.baudRate);
    m_port->setDataBits(m_config.dataBits);
    m_port->setParity(m_config.parity);
    m_port->setStopBits(m_config.stopBits);
    m_port->setFlowControl(m_config.flowControl);

    m_opening = true;
    const bool ok = m_port->open(QIODevice::ReadOnly);
    m_opening = false;
    if (!ok) {
        emit errorOccurred(tr("Cannot open %1: %2").arg(m_config.portName, m_port->errorString()));
        m_port->clearError();
        return false;
    }
    emit started();
    return true;
}

void SerialSource::stop()
{
    if (!m_port->isOpen())
        return;
    m_port->close();
    emit stopped();
}

void SerialSource::rescanPorts()
{
    const QStringList ports = m_lister();
    if (ports == m_ports)
        return;
    m_ports = ports;
    emit availablePortsChanged(m_ports);
}

void SerialSource::onReadyRead()
{
    const QByteArray chunk = m_port->readAll();
    if (!chunk.isEmpty())
        emit bytesReceived(chunk);
}

void SerialSource::onPortError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError || m_opening)
        return;
    const QString message = tr("%1: %2").arg(m_config.portName, m_port->errorString());
    // Device unplugged / access revoked: the port is unusable, close it like a user stop.
    const bool fatal = error == QSerialPort::ResourceError || error == QSerialPort::PermissionError;
    if (fatal || error != QSerialPort::TimeoutError)
        emit errorOccurred(message);
    m_port->clearError();
    if (fatal)
        stop();
}
