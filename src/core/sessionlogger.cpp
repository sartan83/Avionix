#include "sessionlogger.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <QTextStream>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

namespace {

QString formatNumber(float v)
{
    return QString::number(double(v), 'g', 7);
}

} // namespace

SessionLogger::SessionLogger(QObject *parent)
    : QObject(parent)
    , m_clock(&QDateTime::currentDateTimeUtc)
{
    qRegisterMetaType<Telemetry::TelemetrySample>();
    qRegisterMetaType<Telemetry::TelemetrySnapshot>();
}

SessionLogger::~SessionLogger()
{
    stop();
}

QString SessionLogger::headerLine()
{
    QStringList columns{QStringLiteral("timestamp"), QStringLiteral("counter")};
    for (const auto &s : Telemetry::sensors())
        columns.append(QLatin1String(s.label));
    for (const auto &s : Telemetry::sensors())
        columns.append(QLatin1String(s.label) + QLatin1String(" SENSOR ERROR"));
    return columns.join(QLatin1Char(','));
}

QString SessionLogger::formatRow(const QDateTime &timestamp,
                                 const Telemetry::TelemetrySnapshot &snapshot,
                                 const Telemetry::TelemetrySample &sample)
{
    QStringList columns;
    columns.reserve(2 + 2 * Telemetry::kSensorCount);
    columns.append(timestamp.toUTC().toString(Qt::ISODateWithMs));
    columns.append(QString::number(sample.counter));
    for (float v : snapshot.values)
        columns.append(formatNumber(v));
    for (float v : snapshot.errors)
        columns.append(formatNumber(v));
    return columns.join(QLatin1Char(','));
}

QString SessionLogger::defaultSessionPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    return QDir(dir).filePath(QStringLiteral("avionix-session-%1.csv").arg(stamp));
}

bool SessionLogger::isActive() const
{
    return m_out != nullptr;
}

void SessionLogger::setClock(Clock clock)
{
    m_clock = clock ? std::move(clock) : Clock(&QDateTime::currentDateTimeUtc);
}

bool SessionLogger::start(const QString &path)
{
    stop();
    const QString target = path.isEmpty() ? defaultSessionPath() : path;
    // Binary mode on purpose: '\n' everywhere, identical bytes on Windows and Linux.
    auto file = std::make_unique<QFile>(target);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(tr("Cannot create %1: %2").arg(target, file->errorString()));
        return false;
    }
    m_file = std::move(file);
    m_out = std::make_unique<QTextStream>(m_file.get());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    m_out->setEncoding(QStringConverter::Utf8);
#else
    m_out->setCodec("UTF-8");
#endif
    m_out->setGenerateByteOrderMark(false);
    m_out->setLocale(QLocale::c());

    m_path = target;
    m_rows = 0;
    m_error.clear();
    *m_out << headerLine() << '\n';
    m_out->flush();
    emit started(m_path);
    return true;
}

void SessionLogger::log(const Telemetry::TelemetrySnapshot &snapshot, const Telemetry::TelemetrySample &sample)
{
    if (!m_out)
        return;
    *m_out << formatRow(m_clock(), snapshot, sample) << '\n';
    // Flush per message so the file is complete even if the app is killed mid-session.
    m_out->flush();
    if (m_out->status() != QTextStream::Ok) {
        fail(tr("Write to %1 failed: %2").arg(m_path, m_file->errorString()));
        stop();
        return;
    }
    ++m_rows;
}

void SessionLogger::stop()
{
    if (!m_out)
        return;
    m_out->flush();
    m_out.reset();
    m_file->close();
    m_file.reset();
    emit stopped(m_path);
}

bool SessionLogger::saveAs(const QString &destPath)
{
    if (m_path.isEmpty()) {
        fail(tr("No session to save"));
        return false;
    }
    if (m_out)
        m_out->flush();
    if (QFileInfo(destPath).absoluteFilePath() == QFileInfo(m_path).absoluteFilePath())
        return true;
    if (QFile::exists(destPath) && !QFile::remove(destPath)) {
        fail(tr("Cannot overwrite %1").arg(destPath));
        return false;
    }
    if (!QFile::copy(m_path, destPath)) {
        fail(tr("Cannot copy %1 to %2").arg(m_path, destPath));
        return false;
    }
    return true;
}

void SessionLogger::fail(const QString &message)
{
    m_error = message;
    emit errorOccurred(message);
}
