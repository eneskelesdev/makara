// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QObject>
#include <QString>

#include <expected>
#include <functional>
#include <optional>

// Storage of secrets (ADR-007, NFR-07): the TMDB API key and the OpenSubtitles account. Keys are fixed names
// such as "tmdb/api_key" (kTmdbApiKey); values are never logged or put into an Error's detail.
//
// Asynchronous (QtKeychain's jobs are): every call returns at once and its callback runs later on the store's thread
// (the main thread), never inside the call. A callback is dropped if the store is destroyed first.
//   read:   a value, nullopt when nothing is stored under the key, or an Error (store unusable).
//   write / remove: success or an Error. Removing a key that is not stored succeeds.
//
// Implementations: KeychainSecretStore (Secret Service), FileSecretStore (0600 file), FallbackSecretStore (keychain,
// file when the keychain fails), InMemorySecretStore (tests/support).
class SecretStore : public QObject
{
    Q_OBJECT

public:
    // Where the values actually end up; File means "only protected by file permissions" (shown in Settings > TMDB).
    enum class Storage { Keychain, File, Memory };
    Q_ENUM(Storage)

    using ReadResult = std::expected<std::optional<QString>, Error>;
    using WriteResult = std::expected<void, Error>;
    using ReadCallback = std::function<void(ReadResult)>;
    using WriteCallback = std::function<void(WriteResult)>;

    static constexpr QStringView kTmdbApiKey = u"tmdb/api_key";
    static constexpr QStringView kOpenSubtitlesApiKey = u"opensubtitles/api_key";
    static constexpr QStringView kOpenSubtitlesUsername = u"opensubtitles/username";
    static constexpr QStringView kOpenSubtitlesPassword = u"opensubtitles/password";

    using QObject::QObject;
    ~SecretStore() override = default;

    SecretStore(const SecretStore &) = delete;
    SecretStore &operator=(const SecretStore &) = delete;
    SecretStore(SecretStore &&) = delete;
    SecretStore &operator=(SecretStore &&) = delete;

    virtual void read(const QString &key, ReadCallback done) = 0;
    virtual void write(const QString &key, const QString &value, WriteCallback done) = 0;
    virtual void remove(const QString &key, WriteCallback done) = 0;

    [[nodiscard]] virtual Storage storage() const = 0;

signals:
    // storage() changed (FallbackSecretStore after the keychain failed).
    void storageChanged();
};
