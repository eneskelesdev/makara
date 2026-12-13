// SPDX-License-Identifier: GPL-3.0-or-later
#include "Database.h"

#include "DbLog.h"
#include "SqlScript.h"

#include <QAtomicInteger>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlError>
#include <QThread>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr int kSqliteConstraint = 19; // SQLITE_CONSTRAINT (primary result code)

struct MigrationScript
{
    int version = 0;
    QString filePath;
    QString fileName;
};

QString sqlErrorText(const QSqlError &error)
{
    return error.text().trimmed();
}

Error queryError(const QSqlQuery &query)
{
    const QSqlError error = query.lastError();
    bool ok = false;
    const int native = error.nativeErrorCode().toInt(&ok);
    const ErrorCode code =
        ok && (native & 0xFF) == kSqliteConstraint ? ErrorCode::ConstraintViolation : ErrorCode::DatabaseQueryFailed;
    return Error{.code = code, .detail = sqlErrorText(error) + QStringLiteral(" [") + query.lastQuery() + u']'};
}

std::expected<QList<MigrationScript>, Error> listMigrations(const QString &directory)
{
    static const QRegularExpression namePattern(QStringLiteral(R"(^(\d{4})_[A-Za-z0-9_]+\.sql$)"));
    const QDir dir(directory);
    if (!dir.exists()) {
        return std::unexpected(
            Error{.code = ErrorCode::NotFound, .detail = u"no migrations directory: "_s + directory});
    }
    QList<MigrationScript> scripts;
    const QStringList names = dir.entryList({QStringLiteral("*.sql")}, QDir::Files, QDir::Name);
    for (const QString &name : names) {
        const QRegularExpressionMatch match = namePattern.match(name);
        if (!match.hasMatch()) {
            return std::unexpected(Error{.code = ErrorCode::InvalidArgument,
                                         .detail = u"migration file name is not NNNN_<name>.sql: "_s + name});
        }
        const int expected = static_cast<int>(scripts.size()) + 1;
        const int version = match.captured(1).toInt();
        if (version != expected) {
            return std::unexpected(Error{
                .code = ErrorCode::InvalidArgument,
                .detail = QStringLiteral("migration %1: expected version %2 (versions must be 1..N without gaps)")
                              .arg(name)
                              .arg(expected),
            });
        }
        scripts.append(MigrationScript{.version = version, .filePath = dir.filePath(name), .fileName = name});
    }
    return scripts;
}

QString nextConnectionName()
{
    static QAtomicInteger<int> counter;
    return QStringLiteral("makara-db-%1").arg(counter.fetchAndAddRelaxed(1));
}

} // namespace

Database::Database(QString path, QString connectionName)
    : m_path(std::move(path))
    , m_connectionName(std::move(connectionName))
    , m_thread(QThread::currentThread())
{}

Database::~Database()
{
    close();
}

std::expected<std::unique_ptr<Database>, Error> Database::open(const QString &path)
{
    return open(path, Options{});
}

std::expected<std::unique_ptr<Database>, Error> Database::open(const QString &path, const Options &options)
{
    if (path.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty database path"_s});
    }
    if (path != u":memory:"_s) {
        const QString parent = QFileInfo(path).absolutePath();
        if (!QDir().mkpath(parent)) {
            return std::unexpected(Error{.code = ErrorCode::IoError, .detail = u"cannot create directory "_s + parent});
        }
    }

    // Not std::make_unique: the constructor is private.
    std::unique_ptr<Database> database(new Database(path, nextConnectionName()));
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), database->m_connectionName);
        db.setDatabaseName(path);
        if (!db.open()) {
            const Error error{.code = ErrorCode::DatabaseOpenFailed, .detail = sqlErrorText(db.lastError())};
            qCWarning(lcDb) << "cannot open database" << path << error.detail;
            return std::unexpected(error);
        }
    }
    // Read-only steps first: a newer or unreadable database is refused before WAL (which rewrites the header).
    if (auto configured = database->enableForeignKeys(); !configured) {
        qCWarning(lcDb) << "cannot configure database" << path << configured.error().detail;
        return std::unexpected(configured.error());
    }
    if (auto checked = database->checkSchemaVersion(options.migrationsDir); !checked) {
        qCWarning(lcDb) << "database version check failed" << path << checked.error().detail;
        return std::unexpected(checked.error());
    }
    if (auto configured = database->configureJournal(); !configured) {
        qCWarning(lcDb) << "cannot configure database" << path << configured.error().detail;
        return std::unexpected(configured.error());
    }
    if (auto migrated = database->migrate(options.migrationsDir); !migrated) {
        qCWarning(lcDb) << "database migration failed" << path << migrated.error().detail;
        return std::unexpected(migrated.error());
    }
    qCInfo(lcDb) << "database open" << path << "schema version" << database->m_schemaVersion;
    return database;
}

std::expected<int, Error> Database::latestVersion(const QString &migrationsDir)
{
    auto scripts = listMigrations(migrationsDir);
    if (!scripts) {
        return std::unexpected(scripts.error());
    }
    return static_cast<int>(scripts->size());
}

bool Database::isOpen() const
{
    return QSqlDatabase::contains(m_connectionName) && connection().isOpen();
}

void Database::close()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return;
    }
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        db.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

QSqlDatabase Database::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

std::expected<QSqlQuery, Error> Database::prepare(const QString &sql) const
{
    if (QThread::currentThread() != m_thread) {
        qCWarning(lcDb) << "database used from a thread other than its owner; refused";
        return std::unexpected(
            Error{.code = ErrorCode::DatabaseQueryFailed, .detail = u"database used from a foreign thread"_s});
    }
    if (!isOpen()) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseQueryFailed, .detail = u"database is closed"_s});
    }
    QSqlQuery query(connection());
    query.setForwardOnly(true);
    if (!query.prepare(sql)) {
        Error error = queryError(query);
        error.code = ErrorCode::DatabaseQueryFailed;
        error.detail += u" while preparing: "_s + sql;
        qCWarning(lcDb) << "prepare failed:" << error.detail;
        return std::unexpected(error);
    }
    return query;
}

std::expected<void, Error> Database::exec(QSqlQuery &query)
{
    if (!query.exec()) {
        const Error error = queryError(query);
        if (error.code != ErrorCode::ConstraintViolation) {
            qCWarning(lcDb) << "query failed:" << error.detail;
        }
        return std::unexpected(error);
    }
    return {};
}

std::expected<QSqlQuery, Error> Database::execute(const QString &sql) const
{
    auto query = prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    if (auto done = exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return std::move(*query);
}

std::expected<void, Error> Database::transaction(const std::function<std::expected<void, Error>()> &work)
{
    const bool outermost = m_transactionDepth == 0;
    // Savepoint names are generated here from the nesting depth, never from input.
    const QString savepoint = QStringLiteral("makara_sp%1").arg(m_transactionDepth);
    if (auto begun = execute(outermost ? u"BEGIN IMMEDIATE"_s : u"SAVEPOINT "_s + savepoint); !begun) {
        return std::unexpected(begun.error());
    }
    ++m_transactionDepth;
    std::expected<void, Error> result = work();
    --m_transactionDepth;

    if (result) {
        if (auto committed = execute(outermost ? u"COMMIT"_s : u"RELEASE "_s + savepoint); committed) {
            return {};
        } else {
            result = std::unexpected(committed.error());
        }
    }
    if (outermost) {
        (void)execute(u"ROLLBACK"_s);
    } else {
        (void)execute(u"ROLLBACK TO "_s + savepoint);
        (void)execute(u"RELEASE "_s + savepoint);
    }
    return result;
}

namespace {
std::unexpected<Error> openFailed(const Error &error)
{
    return std::unexpected(Error{.code = ErrorCode::DatabaseOpenFailed, .detail = error.detail});
}
} // namespace

std::expected<void, Error> Database::enableForeignKeys()
{
    const auto fail = openFailed;
    // foreign_keys cannot change inside a transaction; set it first and read it back (it is silently ignored by
    // SQLite builds without foreign key support).
    if (auto done = execute(u"PRAGMA foreign_keys = ON"_s); !done) {
        return fail(done.error());
    }
    auto foreignKeys = execute(u"PRAGMA foreign_keys"_s);
    if (!foreignKeys) {
        return fail(foreignKeys.error());
    }
    if (!foreignKeys->next() || foreignKeys->value(0).toInt() != 1) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseOpenFailed, .detail = u"foreign_keys not enabled"_s});
    }
    return {};
}

std::expected<void, Error> Database::checkSchemaVersion(const QString &migrationsDir)
{
    auto latest = latestVersion(migrationsDir);
    if (!latest) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseMigrationFailed, .detail = latest.error().detail});
    }
    // Reading user_version only reads the header; a file that is not a database fails here.
    auto versionQuery = execute(u"PRAGMA user_version"_s);
    if (!versionQuery || !versionQuery->next()) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseOpenFailed,
                                     .detail = versionQuery ? u"no user_version"_s : versionQuery.error().detail});
    }
    const int version = versionQuery->value(0).toInt();
    versionQuery->finish();
    if (version > *latest) {
        return std::unexpected(Error{
            .code = ErrorCode::DatabaseSchemaTooNew,
            .detail =
                QStringLiteral("database schema version %1 is newer than this build (%2)").arg(version).arg(*latest),
        });
    }
    return {};
}

std::expected<void, Error> Database::configureJournal()
{
    const auto fail = openFailed;
    auto journal = execute(u"PRAGMA journal_mode = WAL"_s);
    if (!journal) {
        return fail(journal.error());
    }
    const QString mode = journal->next() ? journal->value(0).toString().toLower() : QString();
    const bool inMemory = m_path == u":memory:"_s;
    if (mode != u"wal"_s && !(inMemory && mode == u"memory"_s)) {
        return std::unexpected(
            Error{.code = ErrorCode::DatabaseOpenFailed, .detail = u"journal_mode WAL refused, got "_s + mode});
    }

    if (auto done = execute(u"PRAGMA synchronous = NORMAL"_s); !done) {
        return fail(done.error());
    }
    return {};
}

std::expected<void, Error> Database::migrate(const QString &migrationsDir)
{
    auto scripts = listMigrations(migrationsDir);
    if (!scripts) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseMigrationFailed, .detail = scripts.error().detail});
    }
    auto versionQuery = execute(u"PRAGMA user_version"_s);
    if (!versionQuery || !versionQuery->next()) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseOpenFailed,
                                     .detail = versionQuery ? u"no user_version"_s : versionQuery.error().detail});
    }
    m_schemaVersion = versionQuery->value(0).toInt();
    versionQuery->finish();

    const int latest = static_cast<int>(scripts->size());
    if (m_schemaVersion > latest) {
        return std::unexpected(Error{
            .code = ErrorCode::DatabaseSchemaTooNew,
            .detail = QStringLiteral("database schema version %1 is newer than this build (%2)")
                          .arg(m_schemaVersion)
                          .arg(latest),
        });
    }

    for (const MigrationScript &script : std::as_const(*scripts)) {
        if (script.version <= m_schemaVersion) {
            continue;
        }
        QFile file(script.filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return std::unexpected(Error{.code = ErrorCode::DatabaseMigrationFailed,
                                         .detail = script.fileName + u": "_s + file.errorString()});
        }
        const QStringList statements = SqlScript::splitStatements(QString::fromUtf8(file.readAll()));

        auto applied = transaction([&]() -> std::expected<void, Error> {
            for (const QString &statement : statements) {
                if (auto done = execute(statement); !done) {
                    return std::unexpected(done.error());
                }
            }
            // PRAGMA takes no bound parameters; the version is an integer parsed from the file name.
            if (auto done = execute(QStringLiteral("PRAGMA user_version = %1").arg(script.version)); !done) {
                return std::unexpected(done.error());
            }
            return {};
        });
        if (!applied) {
            return std::unexpected(Error{.code = ErrorCode::DatabaseMigrationFailed,
                                         .detail = script.fileName + u": "_s + applied.error().detail});
        }
        m_schemaVersion = script.version;
        qCInfo(lcDb) << "applied migration" << script.fileName;
    }
    return {};
}
