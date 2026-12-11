// SPDX-License-Identifier: GPL-3.0-or-later
// T-047 QA: start-up error window, edge cases beyond tst_startup_error.
// - The window language honours the saved ui/language preference (config dir), not only --lang / the system locale.
// - Other "cannot open" shapes: unreadable database file, database path that is a directory, truncated database,
//   an images/ sub directory that cannot be created (the path names that directory).
// - Data safety: a failed open leaves the database bytes as they were (also for a newer database written by a
//   SQLite client in the default rollback-journal mode), and leaves no stray file in the profile.
// - The real executable: the saved preference reaches the start-up path; no secret (TMDB env key) on stderr.
// Every profile is temporary (TempDataDir: MAKARA_DATA_DIR / MAKARA_CONFIG_DIR under $TMPDIR).
#include "AppContext.h"
#include "StartupError.h"
#include "TempDataDir.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest>

#include <unistd.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

using namespace Qt::Literals::StringLiterals;

namespace {

QByteArray fileHash(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

void saveLanguage(const QString &settingsFile, const QString &language)
{
    QSettings settings(settingsFile, QSettings::IniFormat);
    settings.setValue(u"ui/language"_s, language);
    settings.sync();
}

// A database written by a plain SQLite client (rollback journal, not WAL) with a schema version from the future.
bool writeRollbackJournalDatabase(const QString &path, int userVersion)
{
    const QString connection = u"qa_writer"_s;
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            ok = query.exec(u"CREATE TABLE future_table (x INTEGER)"_s) &&
                 query.exec(u"INSERT INTO future_table VALUES (42)"_s) &&
                 query.exec(QStringLiteral("PRAGMA user_version = %1").arg(userVersion));
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return ok;
}

QStringList profileEntries()
{
    return QDir(AppPaths::dataDir()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
}

} // namespace

class TestStartupErrorQa : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QGuiApplication::setQuitOnLastWindowClosed(false); }

    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
    }

    void cleanup()
    {
        LanguageManager::setCurrent(nullptr);
        m_languages.reset();
        m_dir.reset();
    }

    // ------------------------------------------------------------------ language: the saved preference wins
    void savedPreferenceSelectsTheLanguage_data()
    {
        QTest::addColumn<QString>("saved");
        QTest::addColumn<QString>("systemLocale");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("close");
        QTest::newRow("saved en, system tr") << u"en"_s << u"tr_TR"_s << u"Makara couldn’t start"_s << u"Close"_s;
        QTest::newRow("saved tr, system en") << u"tr"_s << u"en_US"_s << u"Makara açılamadı"_s << u"Kapat"_s;
        QTest::newRow("system tr") << u"system"_s << u"tr_TR"_s << u"Makara açılamadı"_s << u"Kapat"_s;
        QTest::newRow("system de -> en") << u"system"_s << u"de_DE"_s << u"Makara couldn’t start"_s << u"Close"_s;
    }

    void savedPreferenceSelectsTheLanguage()
    {
        QFETCH(QString, saved);
        QFETCH(QString, systemLocale);
        QFETCH(QString, title);
        QFETCH(QString, close);

        saveLanguage(AppPaths::settingsFile(), saved);
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = AppPaths::settingsFile(), .systemLocale = QLocale(systemLocale)});
        LanguageManager::setCurrent(m_languages.get());

        QVERIFY(AppPaths::ensureDataDirs());
        QVERIFY(writeFile(AppPaths::databaseFile(), QByteArray(4096, 'x')));
        auto context = AppContext::createDefault();
        QVERIFY(!context);
        const StartupErrorText text = startupErrorText(context.error());
        QCOMPARE(text.title, title);

        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, text);
        QVERIFY(window != nullptr);
        QObject *dialog = window->property("dialog").value<QObject *>();
        QVERIFY(dialog != nullptr);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(dialog->property("acceptButton").value<QQuickItem *>()->property("text").toString(), close);
        window->close();
    }

    // ------------------------------------------------------------------ other "cannot open" shapes
    void unreadableDatabaseFile()
    {
        if (::geteuid() == 0) {
            QSKIP("root ignores file permissions");
        }
        useEnglish();
        QVERIFY(AppPaths::ensureDataDirs());
        QVERIFY(writeFile(AppPaths::databaseFile(), QByteArray(4096, 'x')));
        QVERIFY(QFile::setPermissions(AppPaths::databaseFile(), QFileDevice::Permissions{}));
        auto context = AppContext::createDefault();
        QFile::setPermissions(AppPaths::databaseFile(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QVERIFY(!context);
        QCOMPARE(context.error().code, ErrorCode::DatabaseOpenFailed);
        const StartupErrorText text = startupErrorText(context.error());
        QCOMPARE(text.message, u"The database is damaged or can’t be read."_s);
        QCOMPARE(text.pathLabel, u"Database file"_s);
        QCOMPARE(text.path, AppPaths::databaseFile());
    }

    void databasePathIsADirectory()
    {
        useEnglish();
        QVERIFY(AppPaths::ensureDataDirs());
        QVERIFY(QDir().mkpath(AppPaths::databaseFile()));
        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(context.error().code, ErrorCode::DatabaseOpenFailed);
        QCOMPARE(startupErrorText(context.error()).path, AppPaths::databaseFile());
        QVERIFY(QFileInfo(AppPaths::databaseFile()).isDir()); // left alone
    }

    // A real Makara database cut in the middle (e.g. a full disk during a copy): damaged, bytes untouched.
    void truncatedDatabaseIsLeftAlone()
    {
        useEnglish();
        QVERIFY(AppPaths::ensureDataDirs());
        {
            auto context = AppContext::createDefault();
            QVERIFY(context);
        }
        QFile file(AppPaths::databaseFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray head = file.read(2000);
        file.close();
        for (const QString &suffix : {u"-wal"_s, u"-shm"_s}) {
            QFile::remove(AppPaths::databaseFile() + suffix);
        }
        QVERIFY(writeFile(AppPaths::databaseFile(), head));
        const QByteArray before = fileHash(AppPaths::databaseFile());
        const QStringList entriesBefore = profileEntries();

        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(context.error().code, ErrorCode::DatabaseOpenFailed);
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        QCOMPARE(profileEntries(), entriesBefore);
    }

    // images/ cannot be created (a file is in the way): the window names that directory, not the data dir.
    void uncreatableSubDirectoryIsNamed()
    {
        useEnglish();
        QVERIFY(QDir().mkpath(AppPaths::dataDir()));
        QVERIFY(writeFile(AppPaths::imagesDir(), "not a directory"));
        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(context.error().code, ErrorCode::IoError);
        const StartupErrorText text = startupErrorText(context.error());
        QCOMPARE(text.pathLabel, u"Profile folder"_s);
        QCOMPARE(text.path, AppPaths::imagesDir());
        QVERIFY(QFileInfo(AppPaths::imagesDir()).isFile()); // left alone
    }

    // ------------------------------------------------------------------ data safety: newer database untouched
    // A newer database must not be migrated, rewritten or converted: Database::open() checks user_version before it
    // switches the file to WAL (PRAGMA journal_mode = WAL writes the header, bytes 18-19: 1,1 -> 2,2).
    void newerRollbackJournalDatabaseIsNotModified()
    {
        useEnglish();
        QVERIFY(AppPaths::ensureDataDirs());
        QVERIFY(writeRollbackJournalDatabase(AppPaths::databaseFile(), 999));
        const QByteArray before = fileHash(AppPaths::databaseFile());
        const QStringList entriesBefore = profileEntries();

        {
            auto context = AppContext::createDefault();
            QVERIFY(!context);
            QCOMPARE(context.error().code, ErrorCode::DatabaseSchemaTooNew);
        }

        // Nothing migrated: the foreign table and the version are still there.
        {
            const QString connection = u"qa_reader"_s;
            {
                QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
                db.setDatabaseName(AppPaths::databaseFile());
                db.setConnectOptions(u"QSQLITE_OPEN_READONLY"_s);
                QVERIFY(db.open());
                QSqlQuery query(db);
                QVERIFY(query.exec(u"PRAGMA user_version"_s) && query.next());
                QCOMPARE(query.value(0).toInt(), 999);
                QVERIFY(query.exec(u"SELECT x FROM future_table"_s) && query.next());
                QCOMPARE(query.value(0).toInt(), 42);
                QVERIFY(query.exec(u"SELECT count(*) FROM sqlite_master WHERE name = 'folders'"_s) && query.next());
                QCOMPARE(query.value(0).toInt(), 0);
                db.close();
            }
            QSqlDatabase::removeDatabase(connection);
        }

        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        QCOMPARE(profileEntries(), entriesBefore); // no -wal / -shm / -journal left behind
    }

    // ------------------------------------------------------------------ the real executable
    // The saved preference (config dir) reaches the start-up path; the TMDB key from the environment never appears.
    void executableUsesSavedPreferenceAndLeaksNoSecret()
    {
        saveLanguage(AppPaths::settingsFile(), u"en"_s);
        QVERIFY(AppPaths::ensureDataDirs());
        QVERIFY(writeFile(AppPaths::databaseFile(), QByteArray(4096, 'x')));
        const QByteArray before = fileHash(AppPaths::databaseFile());

        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"MAKARA_DATA_DIR"_s, AppPaths::dataDir());
        env.insert(u"MAKARA_CONFIG_DIR"_s, AppPaths::configDir());
        env.insert(u"MAKARA_TMDB_API_KEY"_s, u"test-key-0000"_s);
        env.insert(u"LANG"_s, u"tr_TR.UTF-8"_s);
        env.insert(u"LC_ALL"_s, u"tr_TR.UTF-8"_s);
        env.insert(u"LANGUAGE"_s, u"tr"_s);
        env.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
        env.insert(u"QT_QUICK_BACKEND"_s, u"software"_s);
        env.remove(u"QT_LOGGING_RULES"_s);
        env.remove(u"QT_MESSAGE_PATTERN"_s);

        QProcess process;
        process.setProcessEnvironment(env);
        process.start(QStringLiteral(MAKARA_EXECUTABLE), {});
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QByteArray stderrText;
        QElapsedTimer timer;
        timer.start();
        while (!stderrText.contains("start-up error window shown") && timer.elapsed() < 20000 &&
               process.state() == QProcess::Running) {
            process.waitForReadyRead(200);
            stderrText += process.readAllStandardError();
        }
        const bool stillRunning = process.state() == QProcess::Running;
        process.kill();
        process.waitForFinished(5000);
        stderrText += process.readAllStandardError();

        QVERIFY2(stillRunning, stderrText.constData());
        QVERIFY2(stderrText.contains("interface language en (setting: en)"), stderrText.constData());
        QVERIFY2(stderrText.contains("makara.db: cannot open the profile in"), stderrText.constData());
        QVERIFY2(!stderrText.contains("test-key-0000"), stderrText.constData());
        QVERIFY2(!stderrText.contains("0000"), stderrText.constData());
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        QVERIFY(!QFileInfo::exists(AppPaths::secretsFile()));
    }

private:
    void useEnglish()
    {
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = AppPaths::settingsFile(), .systemLocale = QLocale(u"en_US"_s)});
        LanguageManager::setCurrent(m_languages.get());
    }

    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
};

QTEST_MAIN(TestStartupErrorQa)
#include "tst_startup_error_qa.moc"
