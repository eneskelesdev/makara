// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "net/OpenSubtitlesClient.h"
#include "platform/SecretStore.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>
#include <utility>

// Owner of the user's OpenSubtitles account (US-026, ADR-007): API key, user name and password, kept in the SecretStore
// (opensubtitles/*). Settings > Subtitles saves and removes it; the subtitle search (T-039) signs in with it.
//
// The password never leaves this object except to OpenSubtitlesClient and the store; logs show at most redactSecret()
// of the API key.
class OpenSubtitlesAccountService : public QObject
{
    Q_OBJECT

public:
    // Only SignedIn stores anything; after every other outcome the previous details stay.
    enum class SaveOutcome {
        SignedIn,
        InvalidCredentials, // user name or password refused
        InvalidApiKey,
        Offline,      // no connection or no answer in time
        ServiceError, // the service answered, but not with a login
        StoreFailed,  // valid, but the store could not keep them
    };
    Q_ENUM(SaveOutcome)

    struct SaveResult
    {
        SaveOutcome outcome = SaveOutcome::ServiceError;
        std::optional<int> remainingDownloads; // SignedIn, if the service told
    };

    OpenSubtitlesAccountService(SecretStore &store, OpenSubtitlesClient &client, QObject *parent = nullptr);
    ~OpenSubtitlesAccountService() override;

    OpenSubtitlesAccountService(const OpenSubtitlesAccountService &) = delete;
    OpenSubtitlesAccountService &operator=(const OpenSubtitlesAccountService &) = delete;
    OpenSubtitlesAccountService(OpenSubtitlesAccountService &&) = delete;
    OpenSubtitlesAccountService &operator=(OpenSubtitlesAccountService &&) = delete;

    // Reads the stored details (asynchronous); loaded() turns true when done, also if the store failed.
    void load();

    [[nodiscard]] bool isLoaded() const { return m_loaded; }
    // Key, user name and password are all stored.
    [[nodiscard]] bool hasAccount() const;
    // At least one of them is (a removal that failed halfway).
    [[nodiscard]] bool hasStoredDetails() const;
    // "••••abcd" (TmdbKeyProvider::maskKey); empty without a stored key.
    [[nodiscard]] QString maskedApiKey() const;
    [[nodiscard]] QString username() const { return m_stored.username; }
    [[nodiscard]] bool hasPassword() const { return !m_stored.password.isEmpty(); }
    [[nodiscard]] SecretStore::Storage storage() const { return m_store.storage(); }
    [[nodiscard]] bool isBusy() const { return m_busy; }

    // Signs in with `details` (an empty field stands for the stored value) and stores them if that worked. One call at
    // a time: a save or removal while another is running finishes at once with StoreFailed / false.
    [[nodiscard]] QFuture<SaveResult> saveAndTest(const OpenSubtitlesCredentials &details);

    // Starts a session with the stored details (the client forgets it when the application ends, T-039).
    [[nodiscard]] QFuture<OpenSubtitlesClient::Result<OpenSubtitlesAccount>> signIn();
    // Today's downloads as last told by the service in this session; nullopt: not signed in yet.
    [[nodiscard]] std::optional<OpenSubtitlesAccount> quota() const { return m_quota; }
    // What the answer to a download said.
    void setRemainingDownloads(std::optional<int> remaining);

    // Deletes all three details and ends the session. False if the store could not delete every one; they can then be
    // removed again.
    [[nodiscard]] QFuture<bool> remove();

signals:
    void loadedChanged();
    // The stored details changed.
    void accountChanged();
    void storageChanged();

private:
    using Entry = std::pair<QStringView, QString>; // SecretStore key and value; an empty value deletes the key

    [[nodiscard]] static QList<Entry> entries(const OpenSubtitlesCredentials &details);
    // Writes every entry; `done` gets whether all of them succeeded.
    void store(const QList<Entry> &entries, std::function<void(bool)> done);
    void storeVerified(const OpenSubtitlesCredentials &details, std::function<void(bool)> done);
    void setStored(const OpenSubtitlesCredentials &details);
    void setLoaded();
    void endSession();

    SecretStore &m_store;
    OpenSubtitlesClient &m_client;
    OpenSubtitlesCredentials m_stored;
    std::optional<OpenSubtitlesAccount> m_quota;
    bool m_loaded = false;
    bool m_busy = false;
    // Incremented by every change; a load() that started earlier does not overwrite it.
    int m_generation = 0;
};
