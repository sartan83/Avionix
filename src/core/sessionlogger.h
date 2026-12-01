#ifndef SESSIONLOGGER_H
#define SESSIONLOGGER_H

#include "telemetrysample.h"

#include <QDateTime>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

class QFile;
class QTextStream;

// Session CSV log: one row per received message (README "Data Storage in Excel Format").
//
//   timestamp,counter,OIL PRESSURE,...,AIR TEMP,OIL PRESSURE SENSOR ERROR,...,AIR TEMP SENSOR ERROR
//   2026-12-01T09:00:00.000Z,1,350.5,...,0
//
// Values are the merged snapshot (latest known value of every sensor) after the message was
// applied. Timestamps are UTC ISO-8601 with milliseconds. Output is UTF-8, C-locale numbers,
// '\n' line endings, so Qt5/Qt6 and Windows/Linux produce byte-identical files.
// (The legacy MainWindow wrote a "Data,Value" block of 31 lines per message instead.)
class SessionLogger : public QObject
{
    Q_OBJECT

public:
    using Clock = std::function<QDateTime()>;

    explicit SessionLogger(QObject *parent = nullptr);
    ~SessionLogger() override;

    static QString headerLine();
    static QString formatRow(const QDateTime &timestamp,
                             const Telemetry::TelemetrySnapshot &snapshot,
                             const Telemetry::TelemetrySample &sample);
    // e.g. <temp>/avionix-session-20261201-090000.csv
    static QString defaultSessionPath();

    bool isActive() const;
    QString currentPath() const { return m_path; }   // kept after stop() so saveAs() still works
    quint64 rowCount() const { return m_rows; }
    QString errorString() const { return m_error; }

    // Overrides the row timestamp source (default: QDateTime::currentDateTimeUtc).
    void setClock(Clock clock);

    // Copies the current session file to destPath (overwriting it). Works while logging or after stop().
    bool saveAs(const QString &destPath);

public slots:
    // Truncates/creates path (defaultSessionPath() when empty) and writes the header row.
    bool start(const QString &path = QString());
    void log(const Telemetry::TelemetrySnapshot &snapshot, const Telemetry::TelemetrySample &sample);
    void stop();

signals:
    void started(const QString &path);
    void stopped(const QString &path);
    void errorOccurred(const QString &message);

private:
    void fail(const QString &message);

    std::unique_ptr<QFile> m_file;
    std::unique_ptr<QTextStream> m_out;
    QString m_path;
    QString m_error;
    quint64 m_rows = 0;
    Clock m_clock;
};

#endif // SESSIONLOGGER_H
