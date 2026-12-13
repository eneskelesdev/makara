// SPDX-License-Identifier: GPL-3.0-or-later
#include "InMemorySecretStore.h"

#include <QMetaObject>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

Error failure(const QString &key)
{
    return Error{.code = ErrorCode::IoError, .detail = u"in-memory store set to fail (%1)"_s.arg(key)};
}

} // namespace

InMemorySecretStore::InMemorySecretStore(QObject *parent)
    : SecretStore(parent)
{}

void InMemorySecretStore::setStorage(Storage storage)
{
    if (m_storage != storage) {
        m_storage = storage;
        emit storageChanged();
    }
}

void InMemorySecretStore::read(const QString &key, ReadCallback done)
{
    ++m_reads;
    ReadResult result = m_failing ? ReadResult(std::unexpected(failure(key)))
                                  : ReadResult(m_values.contains(key) ? std::optional<QString>(m_values.value(key))
                                                                      : std::optional<QString>());
    QMetaObject::invokeMethod(
        this, [result = std::move(result), done = std::move(done)] { done(result); }, Qt::QueuedConnection);
}

void InMemorySecretStore::write(const QString &key, const QString &value, WriteCallback done)
{
    ++m_writes;
    WriteResult result;
    if (m_failing || m_writesFailing) {
        result = std::unexpected(failure(key));
    } else {
        m_values.insert(key, value);
    }
    QMetaObject::invokeMethod(
        this, [result = std::move(result), done = std::move(done)] { done(result); }, Qt::QueuedConnection);
}

void InMemorySecretStore::remove(const QString &key, WriteCallback done)
{
    WriteResult result;
    if (m_failing) {
        result = std::unexpected(failure(key));
    } else {
        m_values.remove(key);
    }
    QMetaObject::invokeMethod(
        this, [result = std::move(result), done = std::move(done)] { done(result); }, Qt::QueuedConnection);
}
