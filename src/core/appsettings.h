#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QByteArray>
#include <QObject>
#include <QSerialPort>
#include <QString>

#include <memory>

class QSettings;
class QVariant;

// UI-free, QSettings-backed application settings (organization/application "Avionix").
// Setters persist immediately and emit changed() only when the stored value actually changes.
class AppSettings : public QObject
{
    Q_OBJECT

public:
    struct SerialConfig {
        QString portName;
        qint32 baudRate = QSerialPort::Baud115200;
        QSerialPort::DataBits dataBits = QSerialPort::Data8;
        QSerialPort::Parity parity = QSerialPort::OddParity;
        QSerialPort::StopBits stopBits = QSerialPort::OneStop;
        QSerialPort::FlowControl flowControl = QSerialPort::NoFlowControl;

        bool operator==(const SerialConfig &other) const;
        bool operator!=(const SerialConfig &other) const { return !(*this == other); }
    };

    static constexpr int kDefaultPublisherPort = 8765;
    static QString defaultTheme() { return QStringLiteral("dark"); }

    // Native store for organization/application "Avionix".
    explicit AppSettings(QObject *parent = nullptr);
    // INI file store (tests, portable installs).
    explicit AppSettings(const QString &iniFilePath, QObject *parent = nullptr);
    ~AppSettings() override;

    QString fileName() const;

    SerialConfig serialConfig() const;
    void setSerialConfig(const SerialConfig &config);

    bool notificationsEnabled() const;
    void setNotificationsEnabled(bool enabled);

    QString theme() const;
    void setTheme(const QString &theme);

    QString lastCaptureFile() const;
    void setLastCaptureFile(const QString &path);

    QString lastCsvDirectory() const;
    void setLastCsvDirectory(const QString &dir);

    bool publisherEnabled() const;
    void setPublisherEnabled(bool enabled);

    int publisherPort() const;
    void setPublisherPort(int port);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    QByteArray windowState() const;
    void setWindowState(const QByteArray &state);

public slots:
    void sync();
    // Removes every stored key; all accessors return defaults afterwards.
    void resetToDefaults();

signals:
    void changed();

private:
    void store(const QString &key, const QVariant &value);

    std::unique_ptr<QSettings> m_settings;
};

#endif // APPSETTINGS_H
