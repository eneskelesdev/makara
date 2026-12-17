// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SecretStore.h"

#include <QHash>

#include <functional>
#include <memory>

// The application's SecretStore (ADR-007): the keychain first; once it fails (no Secret Service, access denied, the
// user cancelled the unlock prompt) reads and writes go to the file store, and storage() turns File
// (Settings > TMDB says so). The switch is announced with a warning and storageChanged().
// Removal always needs both stores to prevent a stale copy from returning on restart.
//
// While the keychain works, a read also looks in the file: a value there was saved while the keychain was unavailable
// and is newer than the keychain's (a successful keychain write removes the file copy). It is returned, moved into the
// keychain and removed from the file; if the keychain refuses it, it stays in the file (and the session switches to
// the file). So no plain-text copy is left once the keychain has it.
class FallbackSecretStore : public SecretStore
{
    Q_OBJECT

public:
    // Takes ownership of both stores (they become children).
    FallbackSecretStore(std::unique_ptr<SecretStore> primary, std::unique_ptr<SecretStore> fallback,
                        QObject *parent = nullptr);

    void read(const QString &key, ReadCallback done) override;
    void write(const QString &key, const QString &value, WriteCallback done) override;
    void remove(const QString &key, WriteCallback done) override;
    [[nodiscard]] Storage storage() const override;

    [[nodiscard]] bool usingFallback() const { return m_usingFallback; }

private:
    // Write and remove calls of one key: a read must not move an older file value over what they store.
    struct Changes
    {
        int running = 0;
        quint64 started = 0;
    };

    // Counts the change as running until the returned callback (which calls `done`) runs.
    [[nodiscard]] WriteCallback trackChange(const QString &key, WriteCallback done);
    void switchToFallback(const Error &cause);
    // Writes the file's value into the keychain and removes it from the file (kept there if the keychain fails).
    void migrateToKeychain(const QString &key, const QString &value, std::function<void()> then);

    SecretStore *m_primary;  // child
    SecretStore *m_fallback; // child
    bool m_usingFallback = false;
    QHash<QString, Changes> m_changes;
};
