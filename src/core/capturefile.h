#ifndef CAPTUREFILE_H
#define CAPTUREFILE_H

#include <QByteArray>
#include <QString>
#include <QVector>
#include <QtGlobal>

// Recorded serial capture (*.avcap): the raw chunks returned by QSerialPort::readAll(),
// with the delay since the previous chunk, so a session can be replayed faithfully.
//
// Layout (all integers little-endian):
//   magic "AVCAP1\0\0" (8 bytes)
//   repeated: u32 delayMs, u32 length, length bytes of payload
namespace CaptureFile {

struct Chunk {
    quint32 delayMs = 0;
    QByteArray data;
};

QVector<Chunk> read(const QString &path, QString *error = nullptr);
bool write(const QString &path, const QVector<Chunk> &chunks, QString *error = nullptr);
QByteArray concatenated(const QVector<Chunk> &chunks);

} // namespace CaptureFile

#endif // CAPTUREFILE_H
