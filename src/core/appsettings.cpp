#include "appsettings.h"

#include <QSettings>

namespace {
const QString kSerialPort = QStringLiteral("serial/portName");
const QString kSerialBaud = QStringLiteral("serial/baudRate");
const QString kSerialDataBits = QStringLiteral("serial/dataBits");
const QString kSerialParity = QStringLiteral("serial/parity");
const QString kSerialStopBits = QStringLiteral("serial/stopBits");
const QString kSerialFlow = QStringLiteral("serial/flowControl");
const QString kNotifications = QStringLiteral("ui/notifications");
const QString kTheme = QStringLiteral("ui/theme");
const QString kLastCapture = QStringLiteral("files/lastCaptureFile");
const QString kLastCsvDir = QStringLiteral("files/lastCsvDirectory");
const QString kPublisherEnabled = QStringLiteral("publisher/enabled");
const QString kPublisherPort = QStringLiteral("publisher/port");
const QString kWindowGeometry = QStringLiteral("window/geometry");
const QString kWindowState = QStringLiteral("window/state");

int readInt(const QSettings &s, const QString &key, int fallback)
{
    bool ok = false;
    const int v = s.value(key, fallback).toInt(&ok);
    return ok ? v : fallback;
}

template <typename Enum>
Enum readEnum(const QSettings &s, const QString &key, Enum fallback, std::initializer_list<Enum> allowed)
{
    const int v = readInt(s, key, int(fallback));
    for (Enum e : allowed) {
        if (int(e) == v)
            return e;
    }
    return fallback;
}
} // namespace

bool AppSettings::SerialConfig::operator==(const SerialConfig &o) const
{
    return portName == o.portName && baudRate == o.baudRate && dataBits == o.dataBits
        && parity == o.parity && stopBits == o.stopBits && flowControl == o.flowControl;
}

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<QSettings>(QStringLiteral("Avionix"), QStringLiteral("Avionix")))
{
}

AppSettings::AppSettings(const QString &iniFilePath, QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<QSettings>(iniFilePath, QSettings::IniFormat))
{
}

AppSettings::~AppSettings() = default;

QString AppSettings::fileName() const
{
    return m_settings->fileName();
}

AppSettings::SerialConfig AppSettings::serialConfig() const
{
    const SerialConfig d;
    SerialConfig c;
    c.portName = m_settings->value(kSerialPort, d.portName).toString();
    c.baudRate = readInt(*m_settings, kSerialBaud, d.baudRate);
    if (c.baudRate <= 0)
        c.baudRate = d.baudRate;
    c.dataBits = readEnum(*m_settings, kSerialDataBits, d.dataBits,
                          {QSerialPort::Data5, QSerialPort::Data6, QSerialPort::Data7, QSerialPort::Data8});
    c.parity = readEnum(*m_settings, kSerialParity, d.parity,
                        {QSerialPort::NoParity, QSerialPort::EvenParity, QSerialPort::OddParity,
                         QSerialPort::SpaceParity, QSerialPort::MarkParity});
    c.stopBits = readEnum(*m_settings, kSerialStopBits, d.stopBits,
                          {QSerialPort::OneStop, QSerialPort::OneAndHalfStop, QSerialPort::TwoStop});
    c.flowControl = readEnum(*m_settings, kSerialFlow, d.flowControl,
                             {QSerialPort::NoFlowControl, QSerialPort::HardwareControl,
                              QSerialPort::SoftwareControl});
    return c;
}

void AppSettings::setSerialConfig(const SerialConfig &config)
{
    if (config == serialConfig())
        return;
    m_settings->setValue(kSerialPort, config.portName);
    m_settings->setValue(kSerialBaud, config.baudRate);
    m_settings->setValue(kSerialDataBits, int(config.dataBits));
    m_settings->setValue(kSerialParity, int(config.parity));
    m_settings->setValue(kSerialStopBits, int(config.stopBits));
    m_settings->setValue(kSerialFlow, int(config.flowControl));
    emit changed();
}

bool AppSettings::notificationsEnabled() const
{
    return m_settings->value(kNotifications, true).toBool();
}

void AppSettings::setNotificationsEnabled(bool enabled)
{
    if (enabled != notificationsEnabled())
        store(kNotifications, enabled);
}

QString AppSettings::theme() const
{
    const QString t = m_settings->value(kTheme).toString();
    return t.isEmpty() ? defaultTheme() : t;
}

void AppSettings::setTheme(const QString &theme)
{
    const QString t = theme.trimmed().isEmpty() ? defaultTheme() : theme.trimmed();
    if (t != this->theme())
        store(kTheme, t);
}

QString AppSettings::lastCaptureFile() const
{
    return m_settings->value(kLastCapture).toString();
}

void AppSettings::setLastCaptureFile(const QString &path)
{
    if (path != lastCaptureFile())
        store(kLastCapture, path);
}

QString AppSettings::lastCsvDirectory() const
{
    return m_settings->value(kLastCsvDir).toString();
}

void AppSettings::setLastCsvDirectory(const QString &dir)
{
    if (dir != lastCsvDirectory())
        store(kLastCsvDir, dir);
}

bool AppSettings::publisherEnabled() const
{
    return m_settings->value(kPublisherEnabled, false).toBool();
}

void AppSettings::setPublisherEnabled(bool enabled)
{
    if (enabled != publisherEnabled())
        store(kPublisherEnabled, enabled);
}

int AppSettings::publisherPort() const
{
    const int port = readInt(*m_settings, kPublisherPort, kDefaultPublisherPort);
    return (port > 0 && port <= 65535) ? port : kDefaultPublisherPort;
}

void AppSettings::setPublisherPort(int port)
{
    if (port <= 0 || port > 65535)
        port = kDefaultPublisherPort;
    if (port != publisherPort())
        store(kPublisherPort, port);
}

QByteArray AppSettings::windowGeometry() const
{
    return m_settings->value(kWindowGeometry).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &geometry)
{
    if (geometry != windowGeometry())
        store(kWindowGeometry, geometry);
}

QByteArray AppSettings::windowState() const
{
    return m_settings->value(kWindowState).toByteArray();
}

void AppSettings::setWindowState(const QByteArray &state)
{
    if (state != windowState())
        store(kWindowState, state);
}

void AppSettings::sync()
{
    m_settings->sync();
}

void AppSettings::resetToDefaults()
{
    if (m_settings->allKeys().isEmpty())
        return;
    m_settings->clear();
    emit changed();
}

void AppSettings::store(const QString &key, const QVariant &value)
{
    m_settings->setValue(key, value);
    emit changed();
}
