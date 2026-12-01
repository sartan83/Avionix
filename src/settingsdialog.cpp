#include "settingsdialog.h"
#include "ui_settingsdialog.h"

#include "core/appsettings.h"

#include <QIntValidator>
#include <QLineEdit>
#include <QSerialPortInfo>

static const char blankString[] = QT_TRANSLATE_NOOP("SettingsDialog", "N/A");

namespace {
void selectData(QComboBox *box, int value)
{
    const int idx = box->findData(value);
    if (idx != -1)
        box->setCurrentIndex(idx);
}
} // namespace

SettingsDialog::SettingsDialog(QWidget *parent) :
    SettingsDialog(nullptr, parent)
{
}

SettingsDialog::SettingsDialog(AppSettings *appSettings, QWidget *parent) :
    QDialog(parent),
    m_ui(new Ui::SettingsDialog),
    m_appSettings(appSettings ? appSettings : new AppSettings(this)),
    m_intValidator(new QIntValidator(0, 4000000, this))
{
    init();
}

void SettingsDialog::init()
{
    m_ui->setupUi(this);
    setWindowFlag(Qt::WindowStaysOnTopHint);
    setWindowIcon(QIcon(":/img/img/flight-icon.jfif"));

    m_ui->baudRateBox->setInsertPolicy(QComboBox::NoInsert);
    m_ui->publisherPortBox->setRange(1, 65535);
    m_ui->themeBox->addItems(availableThemes());

    connect(m_ui->applyButton, &QPushButton::clicked,
            this, &SettingsDialog::apply);
    connect(m_ui->serialPortInfoListBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::showPortInfo);
    connect(m_ui->baudRateBox,  QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::checkCustomBaudRatePolicy);
    connect(m_ui->serialPortInfoListBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::checkCustomDevicePathPolicy);
    connect(m_ui->publisherEnabledBox, &QCheckBox::toggled,
            m_ui->publisherPortBox, &QWidget::setEnabled);

    fillPortsParameters();
    reload();
}

SettingsDialog::~SettingsDialog()
{
    delete m_ui;
}

SettingsDialog::Settings SettingsDialog::settings() const
{
    const AppSettings::SerialConfig c = m_appSettings->serialConfig();
    Settings s;
    s.name = c.portName;
    s.baudRate = c.baudRate;
    s.dataBits = c.dataBits;
    s.parity = c.parity;
    s.stopBits = c.stopBits;
    s.flowControl = c.flowControl;
    s.notification = m_appSettings->notificationsEnabled();
    return s;
}

AppSettings *SettingsDialog::appSettings() const
{
    return m_appSettings;
}

QStringList SettingsDialog::availableThemes()
{
    return {QStringLiteral("dark"), QStringLiteral("light")};
}

void SettingsDialog::reload()
{
    fillPortsInfo();

    const AppSettings::SerialConfig c = m_appSettings->serialConfig();
    selectPort(c.portName);

    const int baudIdx = m_ui->baudRateBox->findData(c.baudRate);
    if (baudIdx != -1) {
        m_ui->baudRateBox->setCurrentIndex(baudIdx);
    } else {
        m_ui->baudRateBox->setCurrentIndex(m_ui->baudRateBox->count() - 1);
        m_ui->baudRateBox->setEditText(QString::number(c.baudRate));
    }
    selectData(m_ui->dataBitsBox, c.dataBits);
    selectData(m_ui->parityBox, c.parity);
    selectData(m_ui->stopBitsBox, c.stopBits);
    selectData(m_ui->flowControlBox, c.flowControl);

    m_ui->notification->setChecked(m_appSettings->notificationsEnabled());

    const QString theme = m_appSettings->theme();
    if (m_ui->themeBox->findText(theme) == -1)
        m_ui->themeBox->addItem(theme);
    m_ui->themeBox->setCurrentText(theme);

    m_ui->publisherEnabledBox->setChecked(m_appSettings->publisherEnabled());
    m_ui->publisherPortBox->setValue(m_appSettings->publisherPort());
    m_ui->publisherPortBox->setEnabled(m_ui->publisherEnabledBox->isChecked());
}

void SettingsDialog::showEvent(QShowEvent *event)
{
    reload();
    QDialog::showEvent(event);
}

void SettingsDialog::showPortInfo(int idx)
{
    if (idx == -1)
        return;

    const QStringList list = m_ui->serialPortInfoListBox->itemData(idx).toStringList();
    m_ui->descriptionLabel->setText(tr("Description: %1").arg(list.count() > 1 ? list.at(1) : tr(blankString)));
    m_ui->manufacturerLabel->setText(tr("Manufacturer: %1").arg(list.count() > 2 ? list.at(2) : tr(blankString)));
    m_ui->serialNumberLabel->setText(tr("Serial number: %1").arg(list.count() > 3 ? list.at(3) : tr(blankString)));
    m_ui->locationLabel->setText(tr("Location: %1").arg(list.count() > 4 ? list.at(4) : tr(blankString)));
    m_ui->vidLabel->setText(tr("Vendor Identifier: %1").arg(list.count() > 5 ? list.at(5) : tr(blankString)));
    m_ui->pidLabel->setText(tr("Product Identifier: %1").arg(list.count() > 6 ? list.at(6) : tr(blankString)));
}

void SettingsDialog::apply()
{
    saveSettings();
    hide();
}

void SettingsDialog::checkCustomBaudRatePolicy(int idx)
{
    const bool isCustomBaudRate = !m_ui->baudRateBox->itemData(idx).isValid();
    m_ui->baudRateBox->setEditable(isCustomBaudRate);
    if (isCustomBaudRate) {
        m_ui->baudRateBox->clearEditText();
        QLineEdit *edit = m_ui->baudRateBox->lineEdit();
        edit->setValidator(m_intValidator);
    }
}

void SettingsDialog::checkCustomDevicePathPolicy(int idx)
{
    const bool isCustomPath = !m_ui->serialPortInfoListBox->itemData(idx).isValid();
    m_ui->serialPortInfoListBox->setEditable(isCustomPath);
    if (isCustomPath)
        m_ui->serialPortInfoListBox->clearEditText();
}

void SettingsDialog::fillPortsParameters()
{
    m_ui->baudRateBox->addItem(QStringLiteral("9600"), QSerialPort::Baud9600);
    m_ui->baudRateBox->addItem(QStringLiteral("19200"), QSerialPort::Baud19200);
    m_ui->baudRateBox->addItem(QStringLiteral("38400"), QSerialPort::Baud38400);
    m_ui->baudRateBox->addItem(QStringLiteral("115200"), QSerialPort::Baud115200);
    m_ui->baudRateBox->addItem(tr("Custom"));

    m_ui->dataBitsBox->addItem(QStringLiteral("5"), QSerialPort::Data5);
    m_ui->dataBitsBox->addItem(QStringLiteral("6"), QSerialPort::Data6);
    m_ui->dataBitsBox->addItem(QStringLiteral("7"), QSerialPort::Data7);
    m_ui->dataBitsBox->addItem(QStringLiteral("8"), QSerialPort::Data8);

    m_ui->parityBox->addItem(tr("None"), QSerialPort::NoParity);
    m_ui->parityBox->addItem(tr("Even"), QSerialPort::EvenParity);
    m_ui->parityBox->addItem(tr("Odd"), QSerialPort::OddParity);
    m_ui->parityBox->addItem(tr("Mark"), QSerialPort::MarkParity);
    m_ui->parityBox->addItem(tr("Space"), QSerialPort::SpaceParity);

    m_ui->stopBitsBox->addItem(QStringLiteral("1"), QSerialPort::OneStop);
#ifdef Q_OS_WIN
    m_ui->stopBitsBox->addItem(tr("1.5"), QSerialPort::OneAndHalfStop);
#endif
    m_ui->stopBitsBox->addItem(QStringLiteral("2"), QSerialPort::TwoStop);

    m_ui->flowControlBox->addItem(tr("None"), QSerialPort::NoFlowControl);
    m_ui->flowControlBox->addItem(tr("RTS/CTS"), QSerialPort::HardwareControl);
    m_ui->flowControlBox->addItem(tr("XON/XOFF"), QSerialPort::SoftwareControl);
}

void SettingsDialog::fillPortsInfo()
{
    m_ui->serialPortInfoListBox->clear();
    QString description;
    QString manufacturer;
    QString serialNumber;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        QStringList list;
        description = info.description();
        manufacturer = info.manufacturer();
        serialNumber = info.serialNumber();
        list << info.portName()
             << (!description.isEmpty() ? description : blankString)
             << (!manufacturer.isEmpty() ? manufacturer : blankString)
             << (!serialNumber.isEmpty() ? serialNumber : blankString)
             << info.systemLocation()
             << (info.vendorIdentifier() ? QString::number(info.vendorIdentifier(), 16) : blankString)
             << (info.productIdentifier() ? QString::number(info.productIdentifier(), 16) : blankString);

        m_ui->serialPortInfoListBox->addItem(list.first(), list);
    }

    m_ui->serialPortInfoListBox->addItem(tr("Custom"));
}

// A saved port that is not currently connected stays selectable as its own entry.
void SettingsDialog::selectPort(const QString &name)
{
    QComboBox *box = m_ui->serialPortInfoListBox;
    if (name.isEmpty()) {
        box->setCurrentIndex(0);
        return;
    }
    int idx = box->findText(name);
    if (idx == -1) {
        idx = box->count() - 1;
        box->insertItem(idx, name, QStringList{name, tr("Not connected (saved port)")});
    }
    box->setCurrentIndex(idx);
}

void SettingsDialog::saveSettings()
{
    AppSettings::SerialConfig c;
    c.portName = m_ui->serialPortInfoListBox->currentText().trimmed();

    const int baudIdx = m_ui->baudRateBox->currentIndex();
    const QVariant baudData = m_ui->baudRateBox->itemData(baudIdx);
    bool ok = baudData.isValid();
    const qint32 baud = ok ? baudData.toInt() : m_ui->baudRateBox->currentText().toInt(&ok);
    if (ok && baud > 0)
        c.baudRate = baud;

    c.dataBits = static_cast<QSerialPort::DataBits>(m_ui->dataBitsBox->currentData().toInt());
    c.parity = static_cast<QSerialPort::Parity>(m_ui->parityBox->currentData().toInt());
    c.stopBits = static_cast<QSerialPort::StopBits>(m_ui->stopBitsBox->currentData().toInt());
    c.flowControl = static_cast<QSerialPort::FlowControl>(m_ui->flowControlBox->currentData().toInt());

    m_appSettings->setSerialConfig(c);
    m_appSettings->setNotificationsEnabled(m_ui->notification->isChecked());
    m_appSettings->setTheme(m_ui->themeBox->currentText());
    m_appSettings->setPublisherEnabled(m_ui->publisherEnabledBox->isChecked());
    m_appSettings->setPublisherPort(m_ui->publisherPortBox->value());
    m_appSettings->sync();
}
