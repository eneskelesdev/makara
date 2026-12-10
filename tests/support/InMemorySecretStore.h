// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/SecretStore.h"

#include <QHash>
#include <QString>

// SecretStore for tests (ADR-007): values in a hash, callbacks queued like the real stores'. Scriptable: setFailing()
// makes every operation fail with IoError (a keychain without Secret Service), setStorage() what storage() reports
// (File: Settings shows the "keychain unavailable" notice).
class InMemorySecretStore : public SecretStore
{
    Q_OBJECT

public:
    explicit InMemorySecretStore(QObject *parent = nullptr);

    void read(const QString &key, ReadCallback done) override;
    void write(const QString &key, const QString &value, WriteCallback done) override;
    void remove(const QString &key, WriteCallback done) override;
    [[nodiscard]] Storage storage() const override { return m_storage; }

    void setFailing(bool failing) { m_failing = failing; }
    [[nodiscard]] bool isFailing() const { return m_failing; }
    // Only writes fail (reads still answer): a keychain that can be read but refuses to store.
    void setWritesFailing(bool failing) { m_writesFailing = failing; }
    void setStorage(Storage storage);

    // Direct access to the contents (no callbacks).
    [[nodiscard]] QHash<QString, QString> values() const { return m_values; }
    void setValues(const QHash<QString, QString> &values) { m_values = values; }
    [[nodiscard]] int readCount() const { return m_reads; }
    [[nodiscard]] int writeCount() const { return m_writes; }

private:
    QHash<QString, QString> m_values;
    Storage m_storage = Storage::Memory;
    bool m_failing = false;
    bool m_writesFailing = false;
    int m_reads = 0;
    int m_writes = 0;
};
