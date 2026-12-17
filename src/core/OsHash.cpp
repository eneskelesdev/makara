// SPDX-License-Identifier: GPL-3.0-or-later
#include "OsHash.h"

#include <QFile>
#include <QtEndian>

using namespace Qt::StringLiterals;

namespace {

// Adds the words of the 64 KiB at `offset` to `sum`; false if they cannot be read in full.
bool addChunk(QIODevice &device, qint64 offset, quint64 &sum)
{
    if (!device.seek(offset)) {
        return false;
    }
    const QByteArray chunk = device.read(OsHash::kChunkSize);
    if (chunk.size() != OsHash::kChunkSize) {
        return false;
    }
    for (qsizetype i = 0; i < chunk.size(); i += qsizetype{sizeof(quint64)}) {
        sum += qFromLittleEndian<quint64>(chunk.constData() + i);
    }
    return true;
}

} // namespace

std::expected<QString, Error> OsHash::compute(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected(
            Error{.code = ErrorCode::IoError, .detail = u"hash of %1: %2"_s.arg(path, file.errorString())});
    }
    return compute(file);
}

std::expected<QString, Error> OsHash::compute(QIODevice &device)
{
    const qint64 size = device.size();
    if (size < kMinFileSize) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument,
                                     .detail = u"hash: %1 bytes, at least %2 needed"_s.arg(size).arg(kMinFileSize)});
    }
    auto sum = static_cast<quint64>(size);
    if (!addChunk(device, 0, sum) || !addChunk(device, size - kChunkSize, sum)) {
        return std::unexpected(
            Error{.code = ErrorCode::IoError, .detail = u"hash: read failed: %1"_s.arg(device.errorString())});
    }
    return u"%1"_s.arg(sum, 16, 16, QLatin1Char('0'));
}
