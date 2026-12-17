// SPDX-License-Identifier: GPL-3.0-or-later
#include "FallbackSecretStore.h"

#include "SecretLog.h"

#include <QPointer>

#include <utility>

using namespace Qt::StringLiterals;

FallbackSecretStore::FallbackSecretStore(std::unique_ptr<SecretStore> primary, std::unique_ptr<SecretStore> fallback,
                                         QObject *parent)
    : SecretStore(parent)
    , m_primary(primary.release())
    , m_fallback(fallback.release())
{
    Q_ASSERT(m_primary && m_fallback);
    m_primary->setParent(this);
    m_fallback->setParent(this);
}

SecretStore::Storage FallbackSecretStore::storage() const
{
    return m_usingFallback ? m_fallback->storage() : m_primary->storage();
}

void FallbackSecretStore::switchToFallback(const Error &cause)
{
    if (m_usingFallback) {
        return;
    }
    m_usingFallback = true;
    qCWarning(lcSecrets).noquote()
        << u"keychain unavailable (%1); secrets are kept in the owner-only file from now on"_s.arg(cause.detail);
    emit storageChanged();
}

SecretStore::WriteCallback FallbackSecretStore::trackChange(const QString &key, WriteCallback done)
{
    Changes &changes = m_changes[key];
    ++changes.running;
    ++changes.started;
    return [self = QPointer<FallbackSecretStore>(this), key, done = std::move(done)](WriteResult result) {
        if (self) {
            --self->m_changes[key].running;
        }
        done(std::move(result));
    };
}

void FallbackSecretStore::read(const QString &key, ReadCallback done)
{
    if (m_usingFallback) {
        m_fallback->read(key, std::move(done));
        return;
    }
    QPointer<FallbackSecretStore> self(this);
    const Changes before = m_changes.value(key);
    m_primary->read(key, [self, key, before, done = std::move(done)](ReadResult result) mutable {
        if (!self) {
            return;
        }
        if (!result) {
            self->switchToFallback(result.error());
            self->m_fallback->read(key, std::move(done));
            return;
        }
        // A value in the file is newer than the keychain's: it is only written there while the keychain fails, and a
        // successful keychain write removes it. Prefer it and move it into the keychain.
        self->m_fallback->read(key, [self, key, before, keychainResult = std::move(result),
                                     done = std::move(done)](ReadResult fileResult) mutable {
            if (!self) {
                return;
            }
            if (!fileResult || !fileResult->has_value()) {
                done(std::move(keychainResult));
                return;
            }
            // A write or remove of this key is running or was started meanwhile: it decides what both stores hold.
            if (before.running > 0 || self->m_changes.value(key).started != before.started) {
                done(std::move(fileResult));
                return;
            }
            self->migrateToKeychain(key, **fileResult,
                                    [done = std::move(done), fileResult]() mutable { done(std::move(fileResult)); });
        });
    });
}

void FallbackSecretStore::migrateToKeychain(const QString &key, const QString &value, std::function<void()> then)
{
    QPointer<FallbackSecretStore> self(this);
    m_primary->write(key, value, [self, key, then = std::move(then)](const WriteResult &written) mutable {
        if (!self) {
            return;
        }
        if (!written) {
            // The value stays in the file; like any failed keychain operation, the session goes on with the file.
            self->switchToFallback(written.error());
            then();
            return;
        }
        qCInfo(lcSecrets).noquote() << "moved" << key << "from the file into the keychain";
        self->m_fallback->remove(key, [then = std::move(then)](const WriteResult &) { then(); });
    });
}

void FallbackSecretStore::write(const QString &key, const QString &value, WriteCallback done)
{
    done = trackChange(key, std::move(done));
    if (m_usingFallback) {
        m_fallback->write(key, value, std::move(done));
        return;
    }
    QPointer<FallbackSecretStore> self(this);
    m_primary->write(key, value, [self, key, value, done = std::move(done)](WriteResult result) mutable {
        if (!self) {
            return;
        }
        if (!result) {
            self->switchToFallback(result.error());
            self->m_fallback->write(key, value, std::move(done));
            return;
        }
        // Stored in the keychain: drop an older plain-text copy. Its failure does not fail the write.
        self->m_fallback->remove(key, [done = std::move(done)](const WriteResult &) { done({}); });
    });
}

void FallbackSecretStore::remove(const QString &key, WriteCallback done)
{
    done = trackChange(key, std::move(done));
    // A copy in either store could become active on restart. Delete the inactive copy first so
    // a failure in either store leaves the current key available for a retry.
    SecretStore *active = m_usingFallback ? m_fallback : m_primary;
    SecretStore *inactive = m_usingFallback ? m_primary : m_fallback;
    inactive->remove(key,
                     [active = QPointer<SecretStore>(active), key, done = std::move(done)](WriteResult result) mutable {
                         if (!active) {
                             return;
                         }
                         if (!result) {
                             done(std::move(result));
                             return;
                         }
                         active->remove(key, std::move(done));
                     });
}
