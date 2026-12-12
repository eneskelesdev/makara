// SPDX-License-Identifier: GPL-3.0-or-later
// AppPaths (ADR-003): MAKARA_DATA_DIR / MAKARA_CONFIG_DIR override the XDG locations; data subdirectories.
#include "TempDataDir.h"
#include "platform/AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtTest>

namespace {
// Temporarily removes an environment variable.
class UnsetVariable
{
public:
    explicit UnsetVariable(const char *name)
        : m_name(name)
        , m_wasSet(qEnvironmentVariableIsSet(name))
        , m_value(qgetenv(name))
    {
        qunsetenv(name);
    }
    ~UnsetVariable()
    {
        if (m_wasSet) {
            qputenv(m_name, m_value);
        }
    }
    UnsetVariable(const UnsetVariable &) = delete;
    UnsetVariable &operator=(const UnsetVariable &) = delete;

private:
    const char *m_name;
    bool m_wasSet;
    QByteArray m_value;
};
} // namespace

class TestAppPaths : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Same as main.cpp (AppInfo): no organization, application "makara".
        QCoreApplication::setApplicationName(QStringLiteral("makara"));
        QCoreApplication::setOrganizationName(QString());
    }

    void environmentOverridesDataDir()
    {
        const TempDataDir dir;
        QVERIFY(dir.isValid());
        QCOMPARE(AppPaths::dataDir(), QDir::cleanPath(dir.dataPath()));
        QCOMPARE(AppPaths::databaseFile(), QDir(dir.dataPath()).filePath(QStringLiteral("library.sqlite")));
        QCOMPARE(AppPaths::imagesDir(), QDir(dir.dataPath()).filePath(QStringLiteral("images")));
        QCOMPARE(AppPaths::subtitlesDir(), QDir(dir.dataPath()).filePath(QStringLiteral("subtitles")));
        QCOMPARE(AppPaths::configDir(), QDir::cleanPath(dir.configPath()));
        QCOMPARE(AppPaths::settingsFile(), QDir(dir.configPath()).filePath(QStringLiteral("makara.conf")));
    }

    void configDirectoryIsPrivateOnlyOnCreation()
    {
        const TempDataDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.configFilePath(QStringLiteral("new/makara"));
        qputenv("MAKARA_CONFIG_DIR", QFile::encodeName(path));
        QVERIFY(AppPaths::ensureConfigDir());
        const auto owner = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
        const auto user = QFileDevice::ReadUser | QFileDevice::WriteUser | QFileDevice::ExeUser;
        QCOMPARE(QFile::permissions(path) & ~user, owner);
        QVERIFY(QFile::setPermissions(path, owner | QFileDevice::ExeGroup));
        QVERIFY(AppPaths::ensureConfigDir());
        QCOMPARE(QFile::permissions(path) & ~user, owner | QFileDevice::ExeGroup);
    }

    void overrideIsCleaned()
    {
        const TempDataDir dir;
        qputenv("MAKARA_DATA_DIR", QFile::encodeName(dir.dataPath() + QStringLiteral("//sub/../")));
        QCOMPARE(AppPaths::dataDir(), QDir::cleanPath(dir.dataPath()));
    }

    void defaultsToAppDataLocation()
    {
        const UnsetVariable data("MAKARA_DATA_DIR");
        const UnsetVariable config("MAKARA_CONFIG_DIR");
        const QString expected = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QCOMPARE(AppPaths::dataDir(), expected);
        // ~/.local/share/makara (XDG_DATA_HOME is redirected into the test sandbox).
        QVERIFY2(expected.endsWith(QStringLiteral("/makara")), qPrintable(expected));
        QVERIFY2(!qEnvironmentVariable("MAKARA_TEST_ROOT").isEmpty() &&
                     expected.startsWith(qEnvironmentVariable("MAKARA_TEST_ROOT")),
                 qPrintable(expected));
        QCOMPARE(AppPaths::configDir(), QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    }

    void ensureDataDirsCreatesSubdirectories()
    {
        const TempDataDir dir;
        const QString nested = dir.dataFilePath(QStringLiteral("profile/a"));
        qputenv("MAKARA_DATA_DIR", QFile::encodeName(nested));
        QVERIFY(!QFileInfo::exists(nested));
        const auto created = AppPaths::ensureDataDirs();
        QVERIFY2(created.has_value(), created ? "" : qPrintable(created.error().detail));
        QVERIFY(QFileInfo(nested).isDir());
        QVERIFY(QFileInfo(QDir(nested).filePath(QStringLiteral("images"))).isDir());
        QVERIFY(QFileInfo(QDir(nested).filePath(QStringLiteral("subtitles"))).isDir());
        // Idempotent.
        QVERIFY(AppPaths::ensureDataDirs().has_value());
    }

    void ensureDataDirsReportsFailure()
    {
        const TempDataDir dir;
        // A regular file where the data directory should be.
        const QString blocker = dir.dataFilePath(QStringLiteral("blocker"));
        QFile file(blocker);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        qputenv("MAKARA_DATA_DIR", QFile::encodeName(blocker));
        const auto created = AppPaths::ensureDataDirs();
        QVERIFY(!created.has_value());
        QCOMPARE(created.error().code, ErrorCode::IoError);
        QVERIFY(created.error().detail.contains(blocker));
    }
};

QTEST_GUILESS_MAIN(TestAppPaths)
#include "tst_app_paths.moc"
