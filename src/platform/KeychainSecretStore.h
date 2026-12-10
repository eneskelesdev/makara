// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SecretStore.h"

// Secret Service (GNOME Keyring) through QtKeychain (ADR-007): service "makara", one entry per key. QtKeychain's own
// plain-text fallback is off; FallbackSecretStore decides what happens when the keychain cannot be used. Errors
// (no Secret Service, locked keyring the user did not open, access denied) come back as IoError.
//
// Never used by the automated tests (no D-Bus session there); they use InMemorySecretStore / FileSecretStore.
class KeychainSecretStore : public SecretStore
{
    Q_OBJECT

public:
    static constexpr QStringView kService = u"makara";

    explicit KeychainSecretStore(QObject *parent = nullptr);

    void read(const QString &key, ReadCallback done) override;
    void write(const QString &key, const QString &value, WriteCallback done) override;
    void remove(const QString &key, WriteCallback done) override;
    [[nodiscard]] Storage storage() const override { return Storage::Keychain; }
};
