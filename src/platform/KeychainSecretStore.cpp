// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeychainSecretStore.h"

#include "SecretLog.h"

#include <qt6keychain/keychain.h>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The job's error as an Error; the message names the key, never the value (QtKeychain's errorString() does not
// contain the secret either).
Error jobError(const QKeychain::Job &job, const QString &key, QStringView operation)
{
    return Error{.code = ErrorCode::IoError,
                 .detail = u"keychain %1 of %2 failed (%3): %4"_s.arg(operation, key, QString::number(job.error()),
                                                                      job.errorString())};
}

template <typename Job>
Job *makeJob(QObject *parent, const QString &key)
{
    auto *job = new Job(KeychainSecretStore::kService.toString(), parent);
    job->setAutoDelete(true);
    job->setInsecureFallback(false);
    job->setKey(key);
    return job;
}

} // namespace

KeychainSecretStore::KeychainSecretStore(QObject *parent)
    : SecretStore(parent)
{}

void KeychainSecretStore::read(const QString &key, ReadCallback done)
{
    auto *job = makeJob<QKeychain::ReadPasswordJob>(this, key);
    connect(job, &QKeychain::Job::finished, this, [key, done = std::move(done)](QKeychain::Job *finished) {
        auto *readJob = static_cast<QKeychain::ReadPasswordJob *>(finished);
        switch (readJob->error()) {
        case QKeychain::NoError:
            done(std::optional<QString>(readJob->textData()));
            return;
        case QKeychain::EntryNotFound:
            done(std::optional<QString>());
            return;
        default: {
            Error error = jobError(*readJob, key, u"read");
            qCWarning(lcSecrets).noquote() << error.detail;
            done(std::unexpected(std::move(error)));
        }
        }
    });
    job->start();
}

void KeychainSecretStore::write(const QString &key, const QString &value, WriteCallback done)
{
    auto *job = makeJob<QKeychain::WritePasswordJob>(this, key);
    job->setTextData(value);
    connect(job, &QKeychain::Job::finished, this, [key, done = std::move(done)](QKeychain::Job *finished) {
        if (finished->error() == QKeychain::NoError) {
            qCInfo(lcSecrets).noquote() << "stored" << key << "in the keychain";
            done({});
            return;
        }
        Error error = jobError(*finished, key, u"write");
        qCWarning(lcSecrets).noquote() << error.detail;
        done(std::unexpected(std::move(error)));
    });
    job->start();
}

void KeychainSecretStore::remove(const QString &key, WriteCallback done)
{
    auto *job = makeJob<QKeychain::DeletePasswordJob>(this, key);
    connect(job, &QKeychain::Job::finished, this, [key, done = std::move(done)](QKeychain::Job *finished) {
        if (finished->error() == QKeychain::NoError || finished->error() == QKeychain::EntryNotFound) {
            done({});
            return;
        }
        Error error = jobError(*finished, key, u"remove");
        qCWarning(lcSecrets).noquote() << error.detail;
        done(std::unexpected(std::move(error)));
    });
    job->start();
}
