// SPDX-License-Identifier: GPL-3.0-or-later
#include "OpenSubtitlesAccountService.h"

#include "Redact.h"
#include "TmdbKeyProvider.h"
#include "platform/SecretLog.h"

#include <QPointer>
#include <QPromise>

#include <memory>

using SaveOutcome = OpenSubtitlesAccountService::SaveOutcome;
using SaveResult = OpenSubtitlesAccountService::SaveResult;

namespace {

template <typename T>
void finish(QPromise<T> &promise, const T &result)
{
    promise.addResult(result);
    promise.finish();
}

SaveOutcome outcomeOf(const OpenSubtitlesError &error)
{
    switch (error.kind) {
    case OpenSubtitlesError::Kind::InvalidCredentials:
        return SaveOutcome::InvalidCredentials;
    case OpenSubtitlesError::Kind::InvalidApiKey:
        return SaveOutcome::InvalidApiKey;
    default:
        break;
    }
    return error.error.code == ErrorCode::Offline || error.error.code == ErrorCode::Timeout ? SaveOutcome::Offline
                                                                                            : SaveOutcome::ServiceError;
}

} // namespace

OpenSubtitlesAccountService::OpenSubtitlesAccountService(SecretStore &store, OpenSubtitlesClient &client,
                                                         QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_client(client)
{
    connect(&m_store, &SecretStore::storageChanged, this, &OpenSubtitlesAccountService::storageChanged);
}

OpenSubtitlesAccountService::~OpenSubtitlesAccountService() = default;

bool OpenSubtitlesAccountService::hasAccount() const
{
    return !m_stored.apiKey.isEmpty() && !m_stored.username.isEmpty() && !m_stored.password.isEmpty();
}

bool OpenSubtitlesAccountService::hasStoredDetails() const
{
    return !m_stored.apiKey.isEmpty() || !m_stored.username.isEmpty() || !m_stored.password.isEmpty();
}

QString OpenSubtitlesAccountService::maskedApiKey() const
{
    return TmdbKeyProvider::maskKey(m_stored.apiKey);
}

void OpenSubtitlesAccountService::load()
{
    struct Pending
    {
        OpenSubtitlesCredentials details;
        int left = 3;
    };
    auto pending = std::make_shared<Pending>();
    const int generation = m_generation;
    QPointer<OpenSubtitlesAccountService> self(this);
    const auto read = [&](QStringView key, QString OpenSubtitlesCredentials::*field) {
        m_store.read(key.toString(), [self, pending, generation, field](const SecretStore::ReadResult &result) {
            if (!self) {
                return;
            }
            if (!result) {
                // The detail names the store and the key, never a value.
                qCWarning(lcSecrets).noquote() << "cannot read the OpenSubtitles account:" << result.error().detail;
            } else {
                pending->details.*field = result->value_or(QString());
            }
            if (--pending->left > 0) {
                return;
            }
            if (generation == self->m_generation) {
                if (pending->details != self->m_stored) {
                    self->endSession(); // it belongs to other details
                }
                self->setStored(pending->details);
            }
            self->setLoaded();
        });
    };
    read(SecretStore::kOpenSubtitlesApiKey, &OpenSubtitlesCredentials::apiKey);
    read(SecretStore::kOpenSubtitlesUsername, &OpenSubtitlesCredentials::username);
    read(SecretStore::kOpenSubtitlesPassword, &OpenSubtitlesCredentials::password);
}

void OpenSubtitlesAccountService::setLoaded()
{
    if (!m_loaded) {
        m_loaded = true;
        emit loadedChanged();
    }
}

void OpenSubtitlesAccountService::setStored(const OpenSubtitlesCredentials &details)
{
    m_stored = details;
    emit accountChanged();
}

QList<OpenSubtitlesAccountService::Entry> OpenSubtitlesAccountService::entries(const OpenSubtitlesCredentials &details)
{
    return {{SecretStore::kOpenSubtitlesApiKey, details.apiKey},
            {SecretStore::kOpenSubtitlesUsername, details.username},
            {SecretStore::kOpenSubtitlesPassword, details.password}};
}

void OpenSubtitlesAccountService::store(const QList<Entry> &entries, std::function<void(bool)> done)
{
    struct Pending
    {
        qsizetype left = 0;
        bool ok = true;
        std::function<void(bool)> done;
    };
    auto pending = std::make_shared<Pending>(Pending{.left = entries.size(), .ok = true, .done = std::move(done)});
    QPointer<OpenSubtitlesAccountService> self(this);
    const auto written = [self, pending](const SecretStore::WriteResult &result) {
        if (!self) {
            return;
        }
        if (!result) {
            qCWarning(lcSecrets).noquote() << "cannot change the OpenSubtitles account:" << result.error().detail;
            pending->ok = false;
        }
        if (--pending->left == 0) {
            pending->done(pending->ok);
        }
    };
    for (const auto &[key, value] : entries) {
        if (value.isEmpty()) {
            m_store.remove(key.toString(), written);
        } else {
            m_store.write(key.toString(), value, written);
        }
    }
}

void OpenSubtitlesAccountService::storeVerified(const OpenSubtitlesCredentials &details, std::function<void(bool)> done)
{
    store(entries(details), [this, details, done = std::move(done)](bool ok) {
        if (ok) {
            ++m_generation;
            setStored(details);
            setLoaded();
            qCInfo(lcSecrets).noquote() << "OpenSubtitles account stored, API key" << redactSecret(details.apiKey);
            done(true);
            return;
        }
        // Not a mixture of old and new details; the session belongs to the ones that were not kept.
        endSession();
        store(entries(m_stored), [done](bool) { done(false); });
    });
}

QFuture<SaveResult> OpenSubtitlesAccountService::saveAndTest(const OpenSubtitlesCredentials &details)
{
    auto promise = std::make_shared<QPromise<SaveResult>>();
    promise->start();
    QFuture<SaveResult> future = promise->future();
    if (m_busy) {
        finish(*promise, SaveResult{.outcome = SaveOutcome::StoreFailed, .remainingDownloads = {}});
        return future;
    }
    const auto orStored = [](const QString &value, const QString &stored) { return value.isEmpty() ? stored : value; };
    const OpenSubtitlesCredentials candidate{.apiKey = orStored(details.apiKey.trimmed(), m_stored.apiKey),
                                             .username = orStored(details.username.trimmed(), m_stored.username),
                                             .password = orStored(details.password, m_stored.password)};
    m_busy = true;
    m_client.login(candidate).then(
        this, [this, candidate, promise](const OpenSubtitlesClient::Result<OpenSubtitlesAccount> &account) {
            if (!account) {
                m_busy = false;
                finish(*promise, SaveResult{.outcome = outcomeOf(account.error()), .remainingDownloads = {}});
                return;
            }
            m_quota = *account;
            storeVerified(candidate, [this, promise, remaining = account->remainingDownloads](bool ok) {
                m_busy = false;
                finish(*promise, ok ? SaveResult{.outcome = SaveOutcome::SignedIn, .remainingDownloads = remaining}
                                    : SaveResult{.outcome = SaveOutcome::StoreFailed, .remainingDownloads = {}});
            });
        });
    return future;
}

QFuture<OpenSubtitlesClient::Result<OpenSubtitlesAccount>> OpenSubtitlesAccountService::signIn()
{
    return m_client.login(m_stored).then(this,
                                         [this](const OpenSubtitlesClient::Result<OpenSubtitlesAccount> &account) {
                                             if (account) {
                                                 m_quota = *account;
                                             }
                                             return account;
                                         });
}

void OpenSubtitlesAccountService::setRemainingDownloads(std::optional<int> remaining)
{
    if (m_quota && remaining) {
        m_quota->remainingDownloads = qMax(0, *remaining);
    }
}

void OpenSubtitlesAccountService::endSession()
{
    m_client.signOut();
    m_quota.reset();
}

QFuture<bool> OpenSubtitlesAccountService::remove()
{
    if (m_busy) {
        return QtFuture::makeReadyValueFuture(false);
    }
    auto promise = std::make_shared<QPromise<bool>>();
    promise->start();
    QFuture<bool> future = promise->future();
    m_busy = true;
    store(entries({}), [this, promise](bool ok) {
        m_busy = false;
        if (ok) {
            ++m_generation;
            endSession();
            setStored({});
            setLoaded();
            qCInfo(lcSecrets) << "OpenSubtitles account removed";
        }
        finish(*promise, ok);
    });
    return future;
}
