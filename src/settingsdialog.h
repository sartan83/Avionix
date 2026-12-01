#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>
#include <QSerialPort>

QT_BEGIN_NAMESPACE

namespace Ui {
class SettingsDialog;
}

class QIntValidator;

QT_END_NAMESPACE

class AppSettings;

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    struct Settings {
        QString name;
        qint32 baudRate;
        QSerialPort::DataBits dataBits;
        QSerialPort::Parity parity;
        QSerialPort::StopBits stopBits;
        QSerialPort::FlowControl flowControl;
        bool notification;
    };

    // Uses its own AppSettings on the default "Avionix" store.
    explicit SettingsDialog(QWidget *parent = nullptr);
    // Loads from / saves to the given store (not owned).
    explicit SettingsDialog(AppSettings *appSettings, QWidget *parent = nullptr);
    ~SettingsDialog();

    // Last applied (persisted) settings.
    Settings settings() const;
    AppSettings *appSettings() const;

    static QStringList availableThemes();

public slots:
    // Re-populates every field from the persisted settings, discarding unapplied edits.
    void reload();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void showPortInfo(int idx);
    void apply();
    void checkCustomBaudRatePolicy(int idx);
    void checkCustomDevicePathPolicy(int idx);

private:
    void init();
    void fillPortsParameters();
    void fillPortsInfo();
    void selectPort(const QString &name);
    void saveSettings();

private:
    Ui::SettingsDialog *m_ui = nullptr;
    AppSettings *m_appSettings = nullptr;
    QIntValidator *m_intValidator = nullptr;
};

#endif // SETTINGSDIALOG_H
