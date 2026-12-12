// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbKeyProvider.h"

#include "Redact.h"
#include "net/TmdbClient.h"
#include "platform/SecretLog.h"

#include <QPointer>
#include <QPromise>

#include <memory>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

QString sourceName(TmdbKeyProvider::Source source)
{
    switch (source) {
    case TmdbKeyProvider::Source::Settings:
        return u"settings"_s;
    case TmdbKeyProvider::Source::Environment:
        return QString::fromLatin1(TmdbKeyProvider::kEnvironmentVariable);
    case TmdbKeyProvider::Source::None:
        break;
    }
    return u"none"_s;
}

void finish(QPromise<TmdbKeyProvider::SaveOutcome> &promise, TmdbKeyProvider::SaveOutcome outcome)
{
    promise.addResult(outcome);
    promise.finish();
}

} // namespace

TmdbKeyProvider::TmdbKeyProvider(SecretStore &store, TmdbClient &tmdb, QString environmentKey, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_tmdb(tmdb)
    , m_environmentKey(environmentKey.trimmed())
{
    connect(&m_store, &SecretStore::storageChanged, this, &TmdbKeyProvider::storageChanged);
}

TmdbKeyProvider::~TmdbKeyProvider() = default;

TmdbKeyProvider::Resolved TmdbKeyProvider::resolve(const QString &stored, const QString &environment)
{
    if (const QString key = stored.trimmed(); !key.isEmpty()) {
        return Resolved{.source = Source::Settings, .key = key};
    }
    if (const QString key = environment.trimmed(); !key.isEmpty()) {
        return Resolved{.source = Source::Environment, .key = key};
    }
    return {};
}

QString TmdbKeyProvider::environmentKey()
{
    return qEnvironmentVariable(kEnvironmentVariable).trimmed();
}

QString TmdbKeyProvider::maskKey(QStringView key)
{
    if (key.isEmpty()) {
        return {};
    }
    constexpr qsizetype kShown = 4;
    const QString dots = u"••••"_s;
    return key.size() <= kShown ? dots : dots + key.right(kShown).toString();
}

SecretStore::Storage TmdbKeyProvider::storage() const
{
    return m_store.storage();
}

void TmdbKeyProvider::load()
{
    const int generation = m_generation;
    QPointer<TmdbKeyProvider> self(this);
    m_store.read(SecretStore::kTmdbApiKey.toString(), [self, generation](const SecretStore::ReadResult &result) {
        if (!self) {
            return;
        }
        if (!result) {
            // The detail names the store and the key, never a value.
            qCWarning(lcSecrets).noquote() << "cannot read the stored TMDB key:" << result.error().detail;
        }
        if (generation == self->m_generation) {
            self->m_storedKey = result && result->has_value() ? (*result)->trimmed() : QString();
        }
        self->apply();
        if (!self->m_loaded) {
            self->m_loaded = true;
            emit self->loadedChanged();
        }
    });
}

void TmdbKeyProvider::setEnvironmentKey(const QString &key)
{
    m_environmentKey = key.trimmed();
    apply();
}

void TmdbKeyProvider::apply()
{
    const Resolved resolved = resolve(m_storedKey, m_environmentKey);
    if (resolved == m_current) {
        return;
    }
    m_current = resolved;
    qCInfo(lcSecrets).noquote() << "TMDB key source:" << sourceName(m_current.source)
                                << (m_current.key.isEmpty() ? QString() : redactSecret(m_current.key));
    m_tmdb.setApiKey(m_current.key);
    emit keyChanged();
}

void TmdbKeyProvider::setSaving(bool saving)
{
    if (m_saving != saving) {
        m_saving = saving;
        emit savingChanged();
    }
}

QFuture<TmdbKeyProvider::SaveOutcome> TmdbKeyProvider::saveAndTest(const QString &key)
{
    auto promise = std::make_shared<QPromise<SaveOutcome>>();
    promise->start();
    QFuture<SaveOutcome> future = promise->future();
    if (m_saving) {
        finish(*promise, SaveOutcome::StoreFailed);
        return future;
    }
    const QString candidate = key.trimmed();
    if (candidate.isEmpty()) {
        finish(*promise, SaveOutcome::Invalid);
        return future;
    }
    setSaving(true);
    QPointer<TmdbKeyProvider> self(this);
    m_tmdb.validateKey(candidate).then(this, [self, candidate, promise](TmdbKeyStatus status) {
        if (!self) {
            return;
        }
        if (status == TmdbKeyStatus::Invalid) {
            qCInfo(lcSecrets).noquote() << "TMDB rejected the key" << redactSecret(candidate) << "; not stored";
            self->setSaving(false);
            finish(*promise, SaveOutcome::Invalid);
            return;
        }
        const bool verified = status == TmdbKeyStatus::Valid;
        self->m_store.write(SecretStore::kTmdbApiKey.toString(), candidate,
                            [self, candidate, promise, verified](const SecretStore::WriteResult &written) {
                                if (!self) {
                                    return;
                                }
                                self->setSaving(false);
                                if (!written) {
                                    qCWarning(lcSecrets).noquote()
                                        << "cannot store the TMDB key:" << written.error().detail;
                                    finish(*promise, SaveOutcome::StoreFailed);
                                    return;
                                }
                                ++self->m_generation;
                                self->m_storedKey = candidate;
                                self->apply();
                                if (!self->m_loaded) {
                                    self->m_loaded = true;
                                    emit self->loadedChanged();
                                }
                                if (verified) {
                                    qCInfo(lcSecrets).noquote()
                                        << "TMDB key" << redactSecret(candidate) << "verified and stored";
                                    emit self->keyBecameValid();
                                    finish(*promise, SaveOutcome::Verified);
                                } else {
                                    qCInfo(lcSecrets).noquote() << "TMDB key" << redactSecret(candidate)
                                                                << "stored without verification (no network)";
                                    finish(*promise, SaveOutcome::SavedUnverified);
                                }
                            });
    });
    return future;
}

QFuture<bool> TmdbKeyProvider::removeStoredKey()
{
    if (m_saving || source() != Source::Settings) {
        return QtFuture::makeReadyValueFuture(false);
    }
    auto promise = std::make_shared<QPromise<bool>>();
    promise->start();
    auto future = promise->future();
    setSaving(true);
    QPointer<TmdbKeyProvider> self(this);
    m_store.remove(SecretStore::kTmdbApiKey.toString(), [self, promise](const SecretStore::WriteResult &result) {
        if (!self) {
            return;
        }
        if (result) {
            ++self->m_generation;
            self->m_storedKey.clear();
            self->apply();
        }
        self->setSaving(false);
        promise->addResult(result.has_value());
        promise->finish();
    });
    return future;
}
