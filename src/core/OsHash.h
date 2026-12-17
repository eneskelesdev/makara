// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QString>

#include <expected>

class QIODevice;

// OpenSubtitles "moviehash" (US-027): the file size plus the 64-bit little-endian words of the first and the last
// 64 KiB, modulo 2^64, as 16 lowercase hex digits. Reads 128 KiB only. Reentrant: call it on a worker thread (the file
// is on an external disk).
class OsHash
{
public:
    static constexpr qint64 kChunkSize = 64 * 1024;
    // The algorithm is not defined for smaller files.
    static constexpr qint64 kMinFileSize = 2 * kChunkSize;

    // InvalidArgument: smaller than kMinFileSize; IoError: cannot be opened or read. Opens the file read-only.
    [[nodiscard]] static std::expected<QString, Error> compute(const QString &path);
    // The same for an open, seekable device.
    [[nodiscard]] static std::expected<QString, Error> compute(QIODevice &device);
};
