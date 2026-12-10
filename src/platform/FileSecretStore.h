// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SecretStore.h"

#include <QString>

// Fallback storage of secrets when the keychain cannot be used (ADR-007): an INI file (AppPaths::secretsFile(),
// <config>/secrets.ini) that only its owner may read and write. The file is created with mode 0600; every read and
// write checks the mode again and narrows a wider one back to 0600 with a warning (makara.secrets).
// The file is never created by a read. Values are plain text, so the directory must not be shared (never in a
// library folder, NFR-08).
//
// The INI file is read and written directly (no QSettings, whose process-wide cache would keep a change that could not
// be saved): a write or remove is a read-modify-write under a lock file (<file>.lock, other instances) that replaces
// the file atomically through QSaveFile. A failed write or remove changes nothing, on disk or in memory.
// Keys are "group/name" (stored as "[group]" + "name=value"; backslash, CR and LF in values are escaped).
class FileSecretStore : public SecretStore
{
    Q_OBJECT

public:
    explicit FileSecretStore(QString filePath, QObject *parent = nullptr);

    void read(const QString &key, ReadCallback done) override;
    void write(const QString &key, const QString &value, WriteCallback done) override;
    void remove(const QString &key, WriteCallback done) override;
    [[nodiscard]] Storage storage() const override { return Storage::File; }

    [[nodiscard]] QString filePath() const { return m_filePath; }

    // Synchronous forms of the operations above (the asynchronous ones queue their results).
    [[nodiscard]] ReadResult readNow(const QString &key) const;
    [[nodiscard]] WriteResult writeNow(const QString &key, const QString &value) const;
    [[nodiscard]] WriteResult removeNow(const QString &key) const;

private:
    // Narrows the file's mode to 0600 if it is wider (warning). False if that failed.
    bool ensureOwnerOnly() const;
    // Creates the directory and an empty 0600 file if missing.
    [[nodiscard]] WriteResult createIfMissing() const;

    QString m_filePath;
};
