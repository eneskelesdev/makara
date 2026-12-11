// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>

#include <expected>
#include <functional>
#include <memory>

class QThread;

// The application's single SQLite connection (ADR-003, ADR-010). Owned by the main thread and used only there; worker
// threads hand value types back instead of touching the database. Repositories borrow a Database& and never see the
// QSqlDatabase outside their own methods.
//
// open() creates the file if needed, sets journal_mode=WAL, synchronous=NORMAL and foreign_keys=ON, then applies the
// migration scripts NNNN_<name>.sql (Qt resource :/migrations/ by default) whose number is above PRAGMA user_version,
// in order, each in its own transaction together with the user_version bump. A failing migration is rolled back: the
// database stays at the previous version and open() returns ErrorCode::DatabaseMigrationFailed.
class Database
{
public:
    struct Options
    {
        // Directory with the NNNN_<name>.sql scripts. Tests point it at a copy with extra migrations.
        QString migrationsDir = QStringLiteral(":/migrations");
    };

    [[nodiscard]] static std::expected<std::unique_ptr<Database>, Error> open(const QString &path);
    [[nodiscard]] static std::expected<std::unique_ptr<Database>, Error> open(const QString &path,
                                                                              const Options &options);

    // Newest version among the migration scripts in `migrationsDir` (0 if there are none), or an error if the
    // directory's file names are malformed or not numbered 1..N without gaps.
    [[nodiscard]] static std::expected<int, Error> latestVersion(const QString &migrationsDir);

    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;
    Database(Database &&) = delete;
    Database &operator=(Database &&) = delete;

    [[nodiscard]] QString path() const { return m_path; }
    [[nodiscard]] int schemaVersion() const { return m_schemaVersion; }
    [[nodiscard]] bool isOpen() const;

    // Closes the connection (idempotent). Repositories that still hold this Database then fail with
    // DatabaseQueryFailed instead of crashing.
    void close();

    // Prepared statement on this connection (forward-only). Values are always bound, never concatenated into SQL.
    [[nodiscard]] std::expected<QSqlQuery, Error> prepare(const QString &sql) const;
    // Executes a prepared statement; maps SQLite constraint errors to ErrorCode::ConstraintViolation.
    [[nodiscard]] static std::expected<void, Error> exec(QSqlQuery &query);
    // prepare() + exec() for statements without bound values.
    [[nodiscard]] std::expected<QSqlQuery, Error> execute(const QString &sql) const;

    // Runs `work` in a transaction: committed if it returns a value, rolled back if it returns an error (which is then
    // returned). Nested calls use savepoints, so an inner failure only undoes the inner work.
    [[nodiscard]] std::expected<void, Error> transaction(const std::function<std::expected<void, Error>()> &work);

private:
    Database(QString path, QString connectionName);

    [[nodiscard]] QSqlDatabase connection() const;
    // Opening steps, in this order (open()): nothing is written to the file before the version check, so a database
    // newer than this build is left byte-identical (T-047).
    [[nodiscard]] std::expected<void, Error> enableForeignKeys();
    [[nodiscard]] std::expected<void, Error> checkSchemaVersion(const QString &migrationsDir);
    [[nodiscard]] std::expected<void, Error> configureJournal();
    [[nodiscard]] std::expected<void, Error> migrate(const QString &migrationsDir);

    QString m_path;
    QString m_connectionName;
    QThread *m_thread = nullptr;
    int m_schemaVersion = 0;
    int m_transactionDepth = 0;
};
