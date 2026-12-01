#include "capturefile.h"

#include <QDataStream>
#include <QFile>

namespace {
const QByteArray kMagic("AVCAP1\0\0", 8);

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}
} // namespace

namespace CaptureFile {

QVector<Chunk> read(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, file.errorString());
        return {};
    }
    if (file.read(kMagic.size()) != kMagic) {
        setError(error, QStringLiteral("%1: not an Avionix capture").arg(path));
        return {};
    }
    QDataStream in(&file);
    in.setByteOrder(QDataStream::LittleEndian);
    QVector<Chunk> chunks;
    while (!in.atEnd()) {
        Chunk chunk;
        quint32 length = 0;
        in >> chunk.delayMs >> length;
        if (in.status() != QDataStream::Ok || length > (64u << 20)) {
            setError(error, QStringLiteral("%1: truncated record").arg(path));
            return {};
        }
        chunk.data.resize(static_cast<int>(length));
        if (in.readRawData(chunk.data.data(), static_cast<int>(length)) != static_cast<int>(length)) {
            setError(error, QStringLiteral("%1: truncated payload").arg(path));
            return {};
        }
        chunks.append(chunk);
    }
    return chunks;
}

bool write(const QString &path, const QVector<Chunk> &chunks, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, file.errorString());
        return false;
    }
    file.write(kMagic);
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    for (const Chunk &chunk : chunks) {
        out << chunk.delayMs << static_cast<quint32>(chunk.data.size());
        out.writeRawData(chunk.data.constData(), chunk.data.size());
    }
    return out.status() == QDataStream::Ok;
}

QByteArray concatenated(const QVector<Chunk> &chunks)
{
    QByteArray all;
    for (const Chunk &chunk : chunks)
        all.append(chunk.data);
    return all;
}

} // namespace CaptureFile
