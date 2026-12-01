#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QThread>

#include "core/telemetrysample.h"

class AppSettings;
class ThemeManager;
class TelemetryModel;
class TelemetryPipeline;
class TelemetrySource;
class TelemetryPublisher;
class SessionLogger;
class SettingsDialog;
class GaugePanel;
class PlotPanel;
class SensorErrorTable;
class QActionGroup;
class QLabel;
class QTimer;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

// View-only shell: owns the telemetry objects and wires them to the panels via signals/slots.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(AppSettings *settings, ThemeManager *themes, QWidget *parent = nullptr);
    ~MainWindow() override;

    // Replays an .avcap capture as if it came from the serial port.
    bool startReplay(const QString &path, double speedFactor = 1.0, bool loop = false);

public slots:
    void toggleSerialConnection();
    void openReplay();
    void stopSource();
    void saveSession();
    void showSettings();
    void setTheme(const QString &name);
    void setPublisherEnabled(bool enabled);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onModelUpdated(const Telemetry::TelemetrySnapshot &snapshot);
    void onSourceStarted();
    void onSourceStopped();
    void onSourceError(const QString &message);
    void onSettingsChanged();
    void refreshSessionPanel();

private:
    bool startSource(TelemetrySource *source);
    void finishStop(bool promptSave, const QString &what);
    void buildThemeMenu();
    void createTrayIcon();
    void notify(const QString &title, const QString &body);
    void updateConnectionUi();

    Ui::MainWindow *ui;
    AppSettings *m_settings;
    ThemeManager *m_themes;

    TelemetryModel *m_model;
    TelemetryPipeline *m_pipeline;
    QThread m_pipelineThread;
    QPointer<TelemetrySource> m_source;
    SessionLogger *m_logger;
    TelemetryPublisher *m_publisher;
    SettingsDialog *m_settingsDialog;

    GaugePanel *m_gaugePanel;
    PlotPanel *m_plotPanel;
    SensorErrorTable *m_sensorTable;
    QActionGroup *m_themeGroup = nullptr;
    QTimer *m_sessionRefresh;
    QSystemTrayIcon *m_trayIcon = nullptr;
    bool m_promptSaveOnStop = true;
    QString m_savedTheme;
};

#endif // MAINWINDOW_H
