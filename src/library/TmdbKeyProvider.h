// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/SecretStore.h"

#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringView>

class TmdbClient;

// Owner of the TMDB API key (US-001, ADR-007): reads the stored key at start-up, decides which key the app uses and
// hands it to TmdbClient::setApiKey(); Settings > TMDB saves a new key through saveAndTest().
//
// Precedence (resolve()): the key stored in the SecretStore (Settings) > MAKARA_TMDB_API_KEY > none.
// Without a key TmdbClient answers every call with Unauthorized without sending a request; Home shows the "no TMDB key"
// banner (TmdbSettings.hasKey).
//
// Start-up: load() reads the store asynchronously; until loaded() the key is unknown (hasKey() false), so work that
// needs TMDB (matching, T-015) waits for loadedChanged(). The key never leaves this object in full except to
// TmdbClient; logs show at most redactSecret() (last 4 characters), QML at most maskedKey() ("••••abcd").
class TmdbKeyProvider : public QObject
{
    Q_OBJECT

public:
    enum class Source { None, Settings, Environment };
    Q_ENUM(Source)

    // saveAndTest(): Verified (valid, stored), Invalid (TMDB rejected it or empty; nothing stored, the previous key
    // stays), SavedUnverified (no network / no answer: stored anyway), StoreFailed (valid or unverified, but the
    // store could not keep it; the previous key stays).
    enum class SaveOutcome { Verified, Invalid, SavedUnverified, StoreFailed };
    Q_ENUM(SaveOutcome)

    struct Resolved
    {
        Source source = Source::None;
        QString key;

        friend bool operator==(const Resolved &, const Resolved &) = default;
    };

    static constexpr const char *kEnvironmentVariable = "MAKARA_TMDB_API_KEY";

    // `environmentKey`: value of MAKARA_TMDB_API_KEY (environmentKey()); tests pass their own.
    TmdbKeyProvider(SecretStore &store, TmdbClient &tmdb, QString environmentKey, QObject *parent = nullptr);
    ~TmdbKeyProvider() override;

    TmdbKeyProvider(const TmdbKeyProvider &) = delete;
    TmdbKeyProvider &operator=(const TmdbKeyProvider &) = delete;
    TmdbKeyProvider(TmdbKeyProvider &&) = delete;
    TmdbKeyProvider &operator=(TmdbKeyProvider &&) = delete;

    // The precedence rule: a non-empty stored key wins over a non-empty environment key (both trimmed).
    [[nodiscard]] static Resolved resolve(const QString &stored, const QString &environment);
    // MAKARA_TMDB_API_KEY, trimmed (empty if unset).
    [[nodiscard]] static QString environmentKey();
    // "••••" + the last 4 characters ("••••" alone for 4 characters or fewer); empty for an empty key.
    [[nodiscard]] static QString maskKey(QStringView key);

    // Reads the stored key (asynchronous) and applies the precedence rule; loaded() turns true when done (also if
    // the store failed: then only the environment key can be used). Calling it again re-reads the store.
    void load();
    // A new environment value (tests); re-applies the precedence rule at once.
    void setEnvironmentKey(const QString &key);

    [[nodiscard]] bool isLoaded() const { return m_loaded; }
    [[nodiscard]] Source source() const { return m_current.source; }
    [[nodiscard]] bool hasKey() const { return m_current.source != Source::None; }
    // maskKey() of the key in use; empty without a key.
    [[nodiscard]] QString maskedKey() const { return maskKey(m_current.key); }
    // maskKey() of the key stored in Settings; empty if none (an environment key is never shown).
    [[nodiscard]] QString maskedStoredKey() const { return maskKey(m_storedKey); }
    [[nodiscard]] SecretStore::Storage storage() const;
    [[nodiscard]] bool isSaving() const { return m_saving; }

    // Validates `key` (trimmed) against TMDB without touching the key in use, then stores it unless TMDB rejected it
    // (see SaveOutcome). A stored key becomes the key in use (it wins over the environment); Verified also emits
    // keyBecameValid(). One call at a time: a call while one is running finishes at once with StoreFailed.
    [[nodiscard]] QFuture<SaveOutcome> saveAndTest(const QString &key);

    // Shares the save lock. Only a successful deletion changes the active key.
    [[nodiscard]] QFuture<bool> removeStoredKey();

signals:
    void loadedChanged();
    // source(), hasKey() or the key in use changed.
    void keyChanged();
    // A key was just validated against TMDB and is now in use (T-015 starts the pending matches on it).
    void keyBecameValid();
    void storageChanged();
    void savingChanged();

private:
    void apply();
    void setSaving(bool saving);

    SecretStore &m_store;
    TmdbClient &m_tmdb;
    QString m_environmentKey;
    QString m_storedKey;
    Resolved m_current;
    bool m_loaded = false;
    bool m_saving = false;
    // Incremented by every stored change; a load() that started earlier does not overwrite it.
    int m_generation = 0;
};
