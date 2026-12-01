#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QTimer>

#include "core/appsettings.h"
#include "core/fakesource.h"
#include "core/serialsource.h"
#include "core/sessionlogger.h"
#include "core/telemetrymodel.h"
#include "core/telemetrypipeline.h"
#include "core/telemetrypublisher.h"
#include "sensorerrortable.h"
#include "settingsdialog.h"
#include "thememanager.h"
#include "ui/gaugepanel.h"
#include "ui/plotpanel.h"

namespace {
const char *const kAppIcon = ":/img/img/flight-icon.jfif";
constexpr int kTabCount = 3;

SerialPortConfig toPortConfig(const AppSettings::SerialConfig &c)
{
    SerialPortConfig p;
    p.portName = c.portName;
    p.baudRate = c.baudRate;
    p.dataBits = c.dataBits;
    p.parity = c.parity;
    p.stopBits = c.stopBits;
    p.flowControl = c.flowControl;
    return p;
}
}

MainWindow::MainWindow(AppSettings *settings, ThemeManager *themes, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_settings(settings)
    , m_themes(themes)
    , m_model(new TelemetryModel(this))
    , m_pipeline(new TelemetryPipeline(m_model))
    , m_logger(new SessionLogger(this))
    , m_publisher(new TelemetryPublisher(m_model, this))
    , m_settingsDialog(new SettingsDialog(settings, this))
    , m_gaugePanel(new GaugePanel)
    , m_plotPanel(new PlotPanel)
    , m_sensorTable(new SensorErrorTable)
    , m_sessionRefresh(new QTimer(this))
{
    ui->setupUi(this);
    setWindowIcon(QIcon(QString::fromLatin1(kAppIcon)));

    ui->widget->addPage(tr("Table Panel"), m_sensorTable);
    ui->widget->addPage(tr("Gauge Panel"), m_gaugePanel);
    ui->widget->addPage(tr("Plot Panel"), m_plotPanel);

    // Parsing runs off the GUI thread; the model is thread-safe and its signals are queued here.
    m_pipeline->moveToThread(&m_pipelineThread);
    connect(&m_pipelineThread, &QThread::finished, m_pipeline, &QObject::deleteLater);
    m_pipelineThread.setObjectName(QStringLiteral("TelemetryPipeline"));
    m_pipelineThread.start();

    connect(m_model, &TelemetryModel::updated, this, &MainWindow::onModelUpdated);
    connect(m_model, &TelemetryModel::updated, m_logger, &SessionLogger::log);

    connect(ui->connectButton, &QPushButton::clicked, this, &MainWindow::toggleSerialConnection);
    connect(ui->replayButton, &QPushButton::clicked, this, [this] {
        if (m_source && m_source->isActive())
            stopSource();
        else
            openReplay();
    });
    connect(ui->setting, &QPushButton::clicked, this, &MainWindow::showSettings);
    connect(ui->actionConnect, &QAction::triggered, this, &MainWindow::toggleSerialConnection);
    connect(ui->actionReplay, &QAction::triggered, this, &MainWindow::openReplay);
    connect(ui->actionStop, &QAction::triggered, this, &MainWindow::stopSource);
    connect(ui->actionSaveSession, &QAction::triggered, this, &MainWindow::saveSession);
    connect(ui->actionSettings, &QAction::triggered, this, &MainWindow::showSettings);
    connect(ui->actionQuit, &QAction::triggered, this, &QWidget::close);
    connect(ui->actionToggleTheme, &QAction::triggered, this, [this] {
        if (m_themes->toggle()) {
            m_savedTheme = m_themes->currentTheme();
            m_settings->setTheme(m_savedTheme);
        }
    });
    connect(ui->actionPublish, &QAction::toggled, this, &MainWindow::setPublisherEnabled);
    ui->menuView->addAction(ui->sessionDock->toggleViewAction());
    // Window-wide tab navigation; plain Left/Right (below) is consumed by focused tables/buttons.
    QAction *nextTab = ui->menuView->addAction(tr("Next Panel"));
    nextTab->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_PageDown), QKeySequence(Qt::CTRL | Qt::Key_Tab)});
    connect(nextTab, &QAction::triggered, this, [this] {
        ui->widget->setCurrentTab((ui->widget->getCurrentTab() + 1) % kTabCount);
    });
    QAction *prevTab = ui->menuView->addAction(tr("Previous Panel"));
    // Ctrl+Shift+Tab arrives as both "Ctrl+Shift+Tab" and "Ctrl+Backtab"; binding both is ambiguous.
    prevTab->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_PageUp), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab)});
    connect(prevTab, &QAction::triggered, this, [this] {
        ui->widget->setCurrentTab((ui->widget->getCurrentTab() + kTabCount - 1) % kTabCount);
    });
    buildThemeMenu();

    m_savedTheme = m_settings->theme();
    connect(m_settings, &AppSettings::changed, this, &MainWindow::onSettingsChanged);
    connect(m_logger, &SessionLogger::errorOccurred, this, &MainWindow::onSourceError);
    connect(m_publisher, &TelemetryPublisher::errorOccurred, this, &MainWindow::onSourceError);
    connect(m_publisher, &TelemetryPublisher::listeningChanged, this, &MainWindow::refreshSessionPanel);
    connect(m_publisher, &TelemetryPublisher::clientConnected, this, &MainWindow::refreshSessionPanel);
    connect(m_publisher, &TelemetryPublisher::clientDisconnected, this, &MainWindow::refreshSessionPanel);

    m_sessionRefresh->setInterval(500);
    connect(m_sessionRefresh, &QTimer::timeout, this, &MainWindow::refreshSessionPanel);
    m_sessionRefresh->start();

    createTrayIcon();
    restoreGeometry(m_settings->windowGeometry());
    restoreState(m_settings->windowState());

    ui->actionPublish->setEnabled(TelemetryPublisher::isSupported());
    ui->actionPublish->setChecked(TelemetryPublisher::isSupported() && m_settings->publisherEnabled());
    updateConnectionUi();
    refreshSessionPanel();
}

MainWindow::~MainWindow()
{
    if (m_source)
        m_source->stop();
    m_logger->stop();
    m_pipelineThread.quit();
    m_pipelineThread.wait();
    delete ui;
}

bool MainWindow::startSource(TelemetrySource *source)
{
    if (m_source) {
        m_source->disconnect(this);
        m_source->stop();
        m_source->deleteLater();
        m_logger->stop();
    }
    m_source = source;
    source->setParent(this);

    connect(source, &TelemetrySource::bytesReceived, m_pipeline, &TelemetryPipeline::consume);
    connect(source, &TelemetrySource::started, this, &MainWindow::onSourceStarted);
    connect(source, &TelemetrySource::stopped, this, &MainWindow::onSourceStopped);
    connect(source, &TelemetrySource::errorOccurred, this, &MainWindow::onSourceError);

    QMetaObject::invokeMethod(m_pipeline, &TelemetryPipeline::reset, Qt::BlockingQueuedConnection);
    m_model->reset();
    m_gaugePanel->reset();
    m_plotPanel->clear();
    m_sensorTable->setSnapshot(m_model->snapshot());

    if (!m_logger->start()) {
        onSourceError(tr("Session log: %1").arg(m_logger->errorString()));
    }
    if (!source->start()) {
        m_logger->stop();
        updateConnectionUi();
        return false;
    }
    return true;
}

bool MainWindow::startReplay(const QString &path, double speedFactor, bool loop)
{
    auto *replay = new FakeSource(path);
    replay->setSpeedFactor(speedFactor);
    replay->setLoop(loop);
    if (!startSource(replay))
        return false;
    m_settings->setLastCaptureFile(QFileInfo(path).absoluteFilePath());
    return true;
}

void MainWindow::toggleSerialConnection()
{
    if (m_source && m_source->isActive()) {
        stopSource();
        return;
    }
    auto *serial = new SerialSource(toPortConfig(m_settings->serialConfig()));
    startSource(serial);
}

void MainWindow::openReplay()
{
    const QString last = m_settings->lastCaptureFile();
    const QString path = QFileDialog::getOpenFileName(this, tr("Replay capture"),
                                                      last.isEmpty() ? QDir::currentPath() : last,
                                                      tr("Avionix capture (*.avcap)"));
    if (!path.isEmpty())
        startReplay(path);
}

void MainWindow::stopSource()
{
    if (m_source && m_source->isActive())
        m_source->stop();
}

void MainWindow::onSourceStarted()
{
    updateConnectionUi();
    if (m_source) {
        statusBar()->showMessage(tr("Receiving from %1").arg(m_source->description()));
        notify(tr("Connected Successfully"), m_source->description());
    }
}

void MainWindow::onSourceStopped()
{
    // The last chunks may still be queued on the pipeline thread (a replay stops right after
    // emitting its final bytes). Drain it, then finish after the model updates it posted to us.
    QMetaObject::invokeMethod(m_pipeline, [] {}, Qt::BlockingQueuedConnection);
    const bool promptSave = m_promptSaveOnStop;
    const QString what = m_source ? m_source->description() : QString();
    QMetaObject::invokeMethod(this, [this, promptSave, what] { finishStop(promptSave, what); },
                              Qt::QueuedConnection);
}

void MainWindow::finishStop(bool promptSave, const QString &what)
{
    m_logger->stop();
    m_gaugePanel->reset();
    updateConnectionUi();
    refreshSessionPanel();
    statusBar()->showMessage(tr("Stopped: %1").arg(what), 5000);
    notify(tr("Disconnected"), tr("%1 closed").arg(what));
    if (promptSave && m_logger->rowCount() > 0)
        saveSession();
}

void MainWindow::onSourceError(const QString &message)
{
    statusBar()->showMessage(message, 8000);
    ui->lastErrorValue->setText(message);
}

void MainWindow::onModelUpdated(const Telemetry::TelemetrySnapshot &snapshot)
{
    m_gaugePanel->setSnapshot(snapshot);
    m_plotPanel->setSnapshot(snapshot);
    m_sensorTable->setSnapshot(snapshot);
}

void MainWindow::saveSession()
{
    if (m_logger->currentPath().isEmpty() || m_logger->rowCount() == 0) {
        QMessageBox::information(this, tr("Save session"), tr("No telemetry has been recorded yet."));
        return;
    }
    const QString dir = m_settings->lastCsvDirectory().isEmpty() ? QDir::homePath()
                                                                 : m_settings->lastCsvDirectory();
    const QString fileName = QFileDialog::getSaveFileName(this, tr("Save As"), dir, tr("CSV (*.csv)"));
    if (fileName.isEmpty())
        return;
    m_settings->setLastCsvDirectory(QFileInfo(fileName).absolutePath());
    if (m_logger->saveAs(fileName))
        QMessageBox::information(this, tr("Success"), tr("File saved successfully!"));
    else
        QMessageBox::warning(this, tr("Save failed"), m_logger->errorString());
}

void MainWindow::showSettings()
{
    m_settingsDialog->show();
    m_settingsDialog->raise();
}

void MainWindow::setTheme(const QString &name)
{
    if (name == m_themes->currentTheme())
        return;
    if (m_themes->apply(*qApp, name)) {
        m_savedTheme = name;
        m_settings->setTheme(name);
    }
}

void MainWindow::setPublisherEnabled(bool enabled)
{
    if (enabled && !m_publisher->isListening()) {
        if (!m_publisher->start(quint16(m_settings->publisherPort()))) {
            QSignalBlocker block(ui->actionPublish);
            ui->actionPublish->setChecked(false);
            enabled = false;
        }
    } else if (!enabled) {
        m_publisher->stop();
    }
    m_settings->setPublisherEnabled(enabled);
    refreshSessionPanel();
}

void MainWindow::onSettingsChanged()
{
    // Only react to an actual change of the saved theme, so unrelated setting writes don't
    // undo a theme chosen for this run only (e.g. --theme).
    const QString theme = m_settings->theme();
    if (theme != m_savedTheme) {
        m_savedTheme = theme;
        if (m_themes->hasTheme(theme) && theme != m_themes->currentTheme())
            m_themes->apply(*qApp, theme);
    }
    for (QAction *a : m_themeGroup->actions())
        a->setChecked(a->data().toString() == m_themes->currentTheme());

    if (ui->actionPublish->isEnabled() && ui->actionPublish->isChecked() != m_settings->publisherEnabled())
        ui->actionPublish->setChecked(m_settings->publisherEnabled());
    if (m_publisher->isListening() && m_publisher->serverPort() != m_settings->publisherPort()) {
        m_publisher->stop();
        m_publisher->start(quint16(m_settings->publisherPort()));
    }
}

void MainWindow::buildThemeMenu()
{
    m_themeGroup = new QActionGroup(this);
    m_themeGroup->setExclusive(true);
    for (const QString &name : m_themes->availableThemes()) {
        QAction *a = ui->menuTheme->addAction(m_themes->displayName(name));
        a->setCheckable(true);
        a->setData(name);
        a->setChecked(name == m_themes->currentTheme());
        m_themeGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, name] { setTheme(name); });
    }
    connect(m_themes, &ThemeManager::themeChanged, this, [this](const QString &name) {
        for (QAction *a : m_themeGroup->actions())
            a->setChecked(a->data().toString() == name);
    });
}

void MainWindow::updateConnectionUi()
{
    const bool active = m_source && m_source->isActive();
    const bool serial = active && qobject_cast<SerialSource *>(m_source.data());
    const bool replay = active && qobject_cast<FakeSource *>(m_source.data());
    ui->connectButton->setText(serial ? tr("Disconnect") : tr("Connect"));
    ui->replayButton->setText(replay ? tr("Stop Replay") : tr("Replay..."));
    ui->connectButton->setEnabled(!replay);
    ui->replayButton->setEnabled(!serial);
    ui->actionConnect->setText(serial ? tr("&Disconnect") : tr("&Connect"));
    ui->actionConnect->setEnabled(!replay);
    ui->actionReplay->setEnabled(!active);
    ui->actionStop->setEnabled(active);
}

void MainWindow::refreshSessionPanel()
{
    const bool active = m_source && m_source->isActive();
    ui->sourceValue->setText(m_source ? m_source->description() : tr("none"));
    ui->stateValue->setText(active ? tr("receiving") : tr("idle"));
    const Telemetry::TelemetrySnapshot s = m_model->snapshot();
    ui->samplesValue->setText(QString::number(s.sampleCount));
    ui->rejectedValue->setText(QString::number(m_pipeline->rejectedFrames()));
    ui->logValue->setText(m_logger->currentPath().isEmpty()
                              ? tr("-")
                              : tr("%1 (%2 rows)").arg(QDir::toNativeSeparators(m_logger->currentPath()))
                                    .arg(m_logger->rowCount()));
    if (!TelemetryPublisher::isSupported())
        ui->publisherValue->setText(tr("unavailable (built without Qt WebSockets)"));
    else if (m_publisher->isListening())
        ui->publisherValue->setText(tr("%1 (%2 clients)").arg(m_publisher->serverUrl().toString())
                                        .arg(m_publisher->clientCount()));
    else
        ui->publisherValue->setText(tr("off"));
}

void MainWindow::notify(const QString &title, const QString &body)
{
    if (m_trayIcon && m_settings->notificationsEnabled() && QSystemTrayIcon::supportsMessages())
        m_trayIcon->showMessage(title, body, QIcon(QString::fromLatin1(kAppIcon)), 5000);
}

void MainWindow::createTrayIcon()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    auto *menu = new QMenu(this);
    menu->addAction(tr("Mi&nimize"), this, &QWidget::hide);
    menu->addAction(tr("Ma&ximize"), this, &QWidget::showMaximized);
    menu->addAction(tr("&Restore"), this, &QWidget::showNormal);
    menu->addSeparator();
    menu->addAction(tr("&Quit"), this, &QWidget::close);

    m_trayIcon = new QSystemTrayIcon(QIcon(QString::fromLatin1(kAppIcon)), this);
    m_trayIcon->setContextMenu(menu);
    m_trayIcon->show();
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    const int current = ui->widget->getCurrentTab();
    if (event->key() == Qt::Key_Left) {
        ui->widget->setCurrentTab((current + kTabCount - 1) % kTabCount);
        return;
    }
    if (event->key() == Qt::Key_Right) {
        ui->widget->setCurrentTab((current + 1) % kTabCount);
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings->setWindowGeometry(saveGeometry());
    m_settings->setWindowState(saveState());
    m_settings->sync();
    m_promptSaveOnStop = false;
    if (m_source)
        m_source->stop();
    QMainWindow::closeEvent(event);
    qApp->quit();
}
