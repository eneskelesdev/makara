// SPDX-License-Identifier: GPL-3.0-or-later
// T-047: start-up error window. A profile that cannot be opened (damaged database file, data directory that cannot be
// created, database newer than this build) gives a translated window (title, reason, affected path, "Close") instead
// of a silent exit (a video given on the command line plays in a player-only window instead, T-052); it needs no
// AppContext; closing it ends the process with exit code 1; stderr keeps the technical makara.db line. Also the real
// executable: with and without a video argument and --diag-run (no window, exit code 1). Every profile is a temporary
// one (MAKARA_DATA_DIR / MAKARA_CONFIG_DIR).
#include "AppContext.h"
#include "Database.h"
#include "LogCapture.h"
#include "StandalonePlayer.h"
#include "StartupError.h"
#include "TempDataDir.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"
#include "player/PlayerController.h"
#include "ui/LaunchContext.h"

#include <QAccessible>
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
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

using namespace Qt::Literals::StringLiterals;

namespace {

enum class Profile { CorruptDatabase, UncreatableDataDir, SchemaTooNew };

QByteArray garbage()
{
    return QByteArray(4096, 'x');
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray fileHash(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
}

// Every item below `root` (QObject children; Popup content is not a child item of the window's content item).
QQuickItem *findItem(QObject *root, const QString &name)
{
    return root ? root->findChild<QQuickItem *>(name) : nullptr;
}

} // namespace

class TestStartupError : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Closing a window between the tests must not post a quit to the application (runStartupErrorWindow turns it
        // back on for its own event loop).
        QGuiApplication::setQuitOnLastWindowClosed(false);
    }

    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = m_dir->configFilePath(u"makara.conf"_s)});
        LanguageManager::setCurrent(m_languages.get());
    }

    void cleanup()
    {
        LanguageManager::setCurrent(nullptr);
        m_languages.reset();
        if (m_dataOverridden) {
            qputenv("MAKARA_DATA_DIR", m_dir->dataPath().toLocal8Bit());
            m_dataOverridden = false;
        }
        m_dir.reset();
    }

    // ------------------------------------------------------------------ the three profile failures, in both languages
    void profileErrorGivesTheRightText_data()
    {
        QTest::addColumn<int>("profile");
        QTest::addColumn<QString>("language");
        QTest::addColumn<ErrorCode>("code");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("message");
        QTest::addColumn<QString>("pathLabel");

        QTest::newRow("corrupt tr") << int(Profile::CorruptDatabase) << u"tr"_s << ErrorCode::DatabaseOpenFailed
                                    << u"Makara açılamadı"_s << u"Veritabanı bozuk ya da okunamıyor."_s
                                    << u"Veritabanı dosyası"_s;
        QTest::newRow("corrupt en") << int(Profile::CorruptDatabase) << u"en"_s << ErrorCode::DatabaseOpenFailed
                                    << u"Makara couldn’t start"_s << u"The database is damaged or can’t be read."_s
                                    << u"Database file"_s;
        QTest::newRow("data dir tr")
            << int(Profile::UncreatableDataDir) << u"tr"_s << ErrorCode::IoError << u"Makara açılamadı"_s
            << u"Bir klasör ya da dosya oluşturulamadı veya okunamadı. İzinleri ve boş disk alanını kontrol et."_s
            << u"Profil klasörü"_s;
        QTest::newRow("data dir en")
            << int(Profile::UncreatableDataDir) << u"en"_s << ErrorCode::IoError << u"Makara couldn’t start"_s
            << u"A folder or file couldn’t be created or read. Check the permissions and the free disk space."_s
            << u"Profile folder"_s;
        QTest::newRow("too new tr")
            << int(Profile::SchemaTooNew) << u"tr"_s << ErrorCode::DatabaseSchemaTooNew << u"Makara açılamadı"_s
            << u"Veritabanı Makara’nın daha yeni bir sürümüyle oluşturulmuş. Açmak için Makara’yı güncelle."_s
            << u"Veritabanı dosyası"_s;
        QTest::newRow("too new en")
            << int(Profile::SchemaTooNew) << u"en"_s << ErrorCode::DatabaseSchemaTooNew << u"Makara couldn’t start"_s
            << u"The database was created by a newer version of Makara. Update Makara to open it."_s
            << u"Database file"_s;
    }

    void profileErrorGivesTheRightText()
    {
        QFETCH(int, profile);
        QFETCH(QString, language);
        QFETCH(ErrorCode, code);
        QFETCH(QString, title);
        QFETCH(QString, message);
        QFETCH(QString, pathLabel);

        const QString expectedPath = prepareProfile(static_cast<Profile>(profile));
        QVERIFY(!expectedPath.isEmpty());
        const QByteArray before = fileHash(AppPaths::databaseFile());

        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(context.error().code, code);

        m_languages->setSessionOverride(language);
        const StartupErrorText text = startupErrorText(context.error());
        QCOMPARE(text.title, title);
        QCOMPARE(text.message, message);
        QCOMPARE(text.pathLabel, pathLabel);
        QCOMPARE(text.path, expectedPath);

        // The failed open changed nothing in the profile (and there is no library folder to write to, NFR-08).
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        if (static_cast<Profile>(profile) == Profile::UncreatableDataDir) {
            QVERIFY(QFileInfo(m_dir->path() + u"/blocker"_s).isFile());
        }

        // The window shows exactly these texts.
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, text);
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QObject *dialog = window->property("dialog").value<QObject *>();
        QVERIFY(dialog != nullptr);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(findItem(dialog, u"dialogTitle"_s)->property("text").toString(), title);
        QCOMPARE(findItem(dialog, u"startupErrorMessage"_s)->property("text").toString(), message);
        QCOMPARE(findItem(dialog, u"startupErrorPathLabel"_s)->property("text").toString(), pathLabel);
        QCOMPARE(findItem(dialog, u"startupErrorPath"_s)->property("text").toString(), expectedPath);
        const auto *close = dialog->property("acceptButton").value<QQuickItem *>();
        QVERIFY(close != nullptr);
        QCOMPARE(close->property("text").toString(), language == u"tr" ? u"Kapat"_s : u"Close"_s);
    }

    // A newer database written in rollback-journal mode (another tool, a backup): the failed open leaves the file
    // byte-identical (the version is checked before journal_mode = WAL) and adds no file to the profile.
    void newerRollbackJournalDatabaseStaysByteIdentical()
    {
        QVERIFY(AppPaths::ensureDataDirs());
        const QString connection = u"rollback_writer"_s;
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
            db.setDatabaseName(AppPaths::databaseFile());
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec(u"CREATE TABLE later (x INTEGER)"_s));
            QVERIFY(query.exec(u"PRAGMA user_version = 999"_s));
            QVERIFY(query.exec(u"PRAGMA journal_mode"_s) && query.next());
            QCOMPARE(query.value(0).toString(), u"delete"_s);
            query.finish();
            db.close();
        }
        QSqlDatabase::removeDatabase(connection);
        const QByteArray before = fileHash(AppPaths::databaseFile());
        const QStringList entries = QDir(AppPaths::dataDir()).entryList(QDir::Files | QDir::Hidden);

        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(context.error().code, ErrorCode::DatabaseSchemaTooNew);
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        QCOMPARE(QDir(AppPaths::dataDir()).entryList(QDir::Files | QDir::Hidden), entries);
    }

    // ------------------------------------------------------------------ the window itself
    void windowNeedsNoAppContext()
    {
        QCOMPARE(AppContext::current(), nullptr);
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, sampleText());
        QVERIFY(window != nullptr);
        QVERIFY(window->isVisible());
        QCOMPARE(window->title(), u"Makara"_s);
        QVERIFY(engine.rootObjects().size() == 1);
    }

    void focusStartsOnCloseAndIsAccessible()
    {
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, sampleText());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowActive(window));
        QObject *dialog = window->property("dialog").value<QObject *>();
        auto *close = dialog->property("acceptButton").value<QQuickItem *>();
        QTRY_VERIFY(close->hasActiveFocus());
        QVERIFY(!dialog->property("rejectButton").value<QQuickItem *>()->isVisible());
        // The path is selectable text outside the Tab chain; it names itself for screen readers.
        QQuickItem *path = findItem(dialog, u"startupErrorPath"_s);
        QVERIFY(path->property("selectByMouse").toBool());
        QVERIFY(path->property("readOnly").toBool());
        QVERIFY(!path->activeFocusOnTab());
        QCOMPARE(path->property("font").value<QFont>().family(), u"Ubuntu Sans Mono"_s);
        // Tab stays on the only button.
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(close->hasActiveFocus());
    }

    void accessibleNamesAreFilled()
    {
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, sampleText());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QObject *dialog = window->property("dialog").value<QObject *>();
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(dialog->property("alert").toBool()); // announced as an alert
        QCOMPARE(accessibleName(dialog->property("contentItem").value<QQuickItem *>()), sampleText().title);
        QCOMPARE(accessibleName(dialog->property("acceptButton").value<QQuickItem *>()), u"Close"_s);
        QCOMPARE(accessibleName(findItem(dialog, u"startupErrorPath"_s)), sampleText().pathLabel);
    }

    // A long path wraps inside the dialog instead of widening it.
    void longPathWraps()
    {
        StartupErrorText text = sampleText();
        text.path = u"/media/someone/"_s + QString(300, u'a') + u"/library.sqlite"_s;
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, text);
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QObject *dialog = window->property("dialog").value<QObject *>();
        QTRY_VERIFY(dialog->property("opened").toBool());
        QQuickItem *path = findItem(dialog, u"startupErrorPath"_s);
        QTRY_VERIFY(path->property("lineCount").toInt() > 1);
        QVERIFY(path->width() <= window->width());
        QCOMPARE(path->property("text").toString(), text.path);
    }

    void keysAndButtonCloseTheWindow_data()
    {
        QTest::addColumn<int>("key"); // 0: mouse click on "Close"
        QTest::newRow("Esc") << int(Qt::Key_Escape);
        QTest::newRow("Enter") << int(Qt::Key_Return);
        QTest::newRow("keypad Enter") << int(Qt::Key_Enter);
        QTest::newRow("click") << 0;
    }

    void keysAndButtonCloseTheWindow()
    {
        QFETCH(int, key);
        QQmlApplicationEngine engine;
        QQuickWindow *window = showStartupErrorWindow(engine, sampleText());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowActive(window));
        QObject *dialog = window->property("dialog").value<QObject *>();
        auto *close = dialog->property("acceptButton").value<QQuickItem *>();
        QTRY_VERIFY(close->hasActiveFocus());
        if (key == 0) {
            QTest::mouseClick(window, Qt::LeftButton, {},
                              close->mapToScene(QPointF(close->width() / 2, close->height() / 2)).toPoint());
        } else {
            QTest::keyClick(window, static_cast<Qt::Key>(key));
        }
        QTRY_VERIFY(!window->isVisible());
    }

    // main.cpp's path: log line on stderr (makara.db), window, exit code 1 once "Close" is clicked.
    void runReturnsExitCodeOneAfterClose()
    {
        prepareProfile(Profile::CorruptDatabase);
        auto context = AppContext::createDefault();
        QVERIFY(!context);

        bool clicked = false;
        QTimer poll;
        poll.setInterval(20);
        connect(&poll, &QTimer::timeout, this, [&] {
            for (QWindow *candidate : QGuiApplication::topLevelWindows()) {
                auto *window = qobject_cast<QQuickWindow *>(candidate);
                if (window == nullptr || !window->isVisible()) {
                    continue;
                }
                QObject *dialog = window->property("dialog").value<QObject *>();
                if (dialog == nullptr || !dialog->property("opened").toBool()) {
                    continue;
                }
                auto *close = dialog->property("acceptButton").value<QQuickItem *>();
                QTest::mouseClick(window, Qt::LeftButton, {},
                                  close->mapToScene(QPointF(close->width() / 2, close->height() / 2)).toPoint());
                clicked = true;
                poll.stop();
                return;
            }
        });
        poll.start();
        // Never hang the test: a window that does not close ends the loop with another code.
        QTimer::singleShot(20000, qApp, [] { QCoreApplication::exit(99); });

        LogCapture log;
        QGuiApplication::setQuitOnLastWindowClosed(true);
        const int exitCode = runStartupErrorWindow(context.error());
        QGuiApplication::setQuitOnLastWindowClosed(false);

        QVERIFY(clicked);
        QCOMPARE(exitCode, kStartupErrorExitCode);
        QCOMPARE(exitCode, 1);
        bool logged = false;
        for (const LogCapture::Message &line : log.messages()) {
            logged = logged || (line.category == u"makara.db" && line.type == QtCriticalMsg &&
                                line.text.startsWith(u"cannot open the profile in "_s + AppPaths::dataDir()) &&
                                line.text.contains(u"DatabaseOpenFailed"));
        }
        QVERIFY(logged);
    }

    // ------------------------------------------------------------------ the real executable
    // makara with a damaged profile: the error window, or with a video argument only the player (T-052). The technical
    // line is on stderr and the process waits for the user.
    void executableShowsTheWindow_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<QByteArray>("shown");
        QTest::newRow("no file") << QStringList{u"--lang=tr"_s} << QByteArray("start-up error window shown");
        QTest::newRow("video file") << QStringList{u"--lang=tr"_s, u"/nonexistent/movie.mkv"_s}
                                    << QByteArray("player opens \"/nonexistent/movie.mkv\"");
    }

    void executableShowsTheWindow()
    {
        QFETCH(QStringList, arguments);
        QFETCH(QByteArray, shown);
        const bool player = arguments.size() > 1;
        prepareProfile(Profile::CorruptDatabase);
        const QByteArray before = fileHash(AppPaths::databaseFile());

        QProcess process;
        process.setProcessEnvironment(executableEnvironment());
        process.start(QStringLiteral(MAKARA_EXECUTABLE), arguments);
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QByteArray stderrText;
        QElapsedTimer timer;
        timer.start();
        while (!stderrText.contains(shown) && timer.elapsed() < 20000 && process.state() == QProcess::Running) {
            process.waitForReadyRead(200);
            stderrText += process.readAllStandardError();
        }
        const bool stillRunning = process.state() == QProcess::Running;
        process.kill();
        process.waitForFinished(5000);
        stderrText += process.readAllStandardError();

        QVERIFY2(stderrText.contains(shown), stderrText.constData());
        QCOMPARE(stderrText.contains("start-up error window shown"), !player);
        QCOMPARE(stderrText.contains("playing without a profile"), player);
        QVERIFY2(!stderrText.contains("qml:") && !stderrText.contains(".qml:"), stderrText.constData());
        QVERIFY2(stillRunning, stderrText.constData()); // waits for "Close", does not exit on its own
        QVERIFY2(stderrText.contains("makara.db: cannot open the profile in " + AppPaths::dataDir().toLocal8Bit() +
                                     ": DatabaseOpenFailed"),
                 stderrText.constData());
        QCOMPARE(stderrText.contains("makara.player"), player);
        QVERIFY2(!stderrText.contains("makara.secrets"), stderrText.constData()); // the keychain is never read
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
    }

    // T-052 without an AppContext: the window loads, "Details" names the reason, Esc closes the dialog first and then
    // the window, the exit code stays 1 and the profile is untouched.
    void standalonePlayerRunsWithoutAProfile()
    {
        prepareProfile(Profile::CorruptDatabase);
        const QByteArray before = fileHash(AppPaths::databaseFile());
        const QStringList entries = QDir(AppPaths::dataDir()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
        auto context = AppContext::createDefault();
        QVERIFY(!context);
        QCOMPARE(AppContext::current(), nullptr);
        LaunchContext launch(u"/nonexistent/movie.mkv"_s);
        LaunchContext::setCurrent(&launch);

        QString message;
        bool persistent = true;
        int step = 0;
        QTimer poll;
        poll.setInterval(20);
        connect(&poll, &QTimer::timeout, this, [&] {
            for (QWindow *candidate : QGuiApplication::topLevelWindows()) {
                auto *window = qobject_cast<QQuickWindow *>(candidate);
                auto *page = window ? window->property("page").value<QQuickItem *>() : nullptr;
                if (page == nullptr || !window->isActive()) {
                    continue;
                }
                auto *dialog = window->property("dialog").value<QObject *>();
                const bool opened = dialog->property("opened").toBool();
                if (step == 0) {
                    persistent = PlayerController::current()->persistent();
                    QMetaObject::invokeMethod(page, "noticeActionTriggered");
                    step = 1;
                } else if (step == 1 && opened) {
                    message = findItem(dialog, u"startupErrorMessage"_s)->property("text").toString();
                    QTest::keyClick(window, Qt::Key_Escape);
                    step = 2;
                } else if (step == 2 && !dialog->property("visible").toBool()) {
                    QTest::keyClick(window, Qt::Key_Escape);
                    step = 3;
                    poll.stop();
                }
                return;
            }
        });
        poll.start();
        QTimer::singleShot(20000, &poll, [] { QCoreApplication::exit(99); });

        QGuiApplication::setQuitOnLastWindowClosed(true);
        const int exitCode = runStandalonePlayer(context.error(), launch.initialFile());
        QGuiApplication::setQuitOnLastWindowClosed(false);
        LaunchContext::setCurrent(nullptr);

        QCOMPARE(step, 3);
        QCOMPARE(exitCode, 1);
        QVERIFY(!persistent);
        QCOMPARE(message, startupErrorText(context.error()).message);
        QCOMPARE(PlayerController::current(), nullptr);
        QCOMPARE(fileHash(AppPaths::databaseFile()), before);
        QCOMPARE(QDir(AppPaths::dataDir()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), entries);
    }

    // --diag-run is unattended: no window, the log line and exit code 1.
    void executableDiagRunExitsWithoutWindow()
    {
        prepareProfile(Profile::SchemaTooNew);
        QProcess process;
        process.setProcessEnvironment(executableEnvironment());
        process.start(QStringLiteral(MAKARA_EXECUTABLE), {u"--diag-run=5"_s, u"/nonexistent/movie.mkv"_s});
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QVERIFY(process.waitForFinished(20000));
        const QByteArray stderrText = process.readAllStandardError();
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 1);
        QVERIFY2(stderrText.contains("makara.db: cannot open the profile in"), stderrText.constData());
        QVERIFY2(stderrText.contains("DatabaseSchemaTooNew"), stderrText.constData());
        QVERIFY2(!stderrText.contains("start-up error window shown"), stderrText.constData());
    }

private:
    static QString accessibleName(QObject *item)
    {
        QAccessibleInterface *interface = item ? QAccessible::queryAccessibleInterface(item) : nullptr;
        return interface ? interface->text(QAccessible::Name) : QString();
    }

    static StartupErrorText sampleText()
    {
        return StartupErrorText{.title = u"Makara couldn’t start"_s,
                                .message = u"The database is damaged or can’t be read."_s,
                                .pathLabel = u"Database file"_s,
                                .path = u"/tmp/profile/library.sqlite"_s};
    }

    // Makes the temporary profile fail the given way; returns the path the window should name.
    QString prepareProfile(Profile profile)
    {
        switch (profile) {
        case Profile::CorruptDatabase:
            if (!AppPaths::ensureDataDirs() || !writeFile(AppPaths::databaseFile(), garbage())) {
                return {};
            }
            return AppPaths::databaseFile();
        case Profile::UncreatableDataDir: {
            // A regular file where a directory of the path should be: mkpath fails.
            const QString blocker = m_dir->path() + u"/blocker"_s;
            if (!writeFile(blocker, "not a directory")) {
                return {};
            }
            qputenv("MAKARA_DATA_DIR", (blocker + u"/data"_s).toLocal8Bit());
            m_dataOverridden = true;
            return blocker + u"/data"_s;
        }
        case Profile::SchemaTooNew: {
            if (!AppPaths::ensureDataDirs()) {
                return {};
            }
            auto db = Database::open(AppPaths::databaseFile());
            if (!db || !(*db)->execute(u"PRAGMA user_version = 999"_s)) {
                return {};
            }
            (*db)->close();
            return AppPaths::databaseFile();
        }
        }
        return {};
    }

    QProcessEnvironment executableEnvironment() const
    {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"MAKARA_DATA_DIR"_s, AppPaths::dataDir());
        env.insert(u"MAKARA_CONFIG_DIR"_s, AppPaths::configDir());
        env.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
        env.insert(u"QT_QUICK_BACKEND"_s, u"software"_s);
        env.remove(u"QT_LOGGING_RULES"_s);
        env.remove(u"QT_MESSAGE_PATTERN"_s);
        return env;
    }

    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
    bool m_dataOverridden = false;
};

QTEST_MAIN(TestStartupError)
#include "tst_startup_error.moc"
