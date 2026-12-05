// SPDX-License-Identifier: GPL-3.0-or-later
#include "TempDataDir.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtTest>

#include <optional>

namespace {
const char *const kData = "MAKARA_DATA_DIR";
const char *const kConfig = "MAKARA_CONFIG_DIR";
} // namespace

class TestTempDataDir : public QObject
{
    Q_OBJECT

private slots:
    void createsDataAndConfigDirectories()
    {
        const TempDataDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QFileInfo(dir.dataPath()).isDir());
        QVERIFY(QFileInfo(dir.configPath()).isDir());
        QVERIFY(dir.dataPath() != dir.configPath());
        QVERIFY(dir.dataPath().startsWith(dir.path()));
        QVERIFY(dir.configPath().startsWith(dir.path()));
        QCOMPARE(dir.dataFilePath(QStringLiteral("library.sqlite")),
                 QDir(dir.dataPath()).filePath(QStringLiteral("library.sqlite")));
        QCOMPARE(dir.configFilePath(QStringLiteral("makara.conf")),
                 QDir(dir.configPath()).filePath(QStringLiteral("makara.conf")));
    }

    void pointsEnvironmentAtItself()
    {
        const TempDataDir dir;
        QCOMPARE(qEnvironmentVariable(kData), dir.dataPath());
        QCOMPARE(qEnvironmentVariable(kConfig), dir.configPath());
    }

    void deletesEverythingOnDestruction()
    {
        QString root;
        {
            const TempDataDir dir;
            root = dir.path();
            QFile file(dir.dataFilePath(QStringLiteral("sub/x.db")));
            QVERIFY(QDir().mkpath(QFileInfo(file).path()));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("data"), 4);
            file.close();
            QVERIFY(QFile::exists(file.fileName()));
        }
        QVERIFY(!root.isEmpty());
        QVERIFY(!QFileInfo::exists(root));
    }

    void restoresPreviouslySetVariables()
    {
        const QByteArray oldData = qgetenv(kData);
        const bool hadData = qEnvironmentVariableIsSet(kData);
        qputenv(kData, "/previous/data");
        qputenv(kConfig, "/previous/config");
        {
            const TempDataDir dir;
            QCOMPARE(qEnvironmentVariable(kData), dir.dataPath());
        }
        QCOMPARE(qgetenv(kData), QByteArray("/previous/data"));
        QCOMPARE(qgetenv(kConfig), QByteArray("/previous/config"));
        if (hadData) {
            qputenv(kData, oldData);
        }
    }

    void unsetsVariablesThatWereNotSet()
    {
        const std::optional<QByteArray> oldData =
            qEnvironmentVariableIsSet(kData) ? std::optional(qgetenv(kData)) : std::nullopt;
        const std::optional<QByteArray> oldConfig =
            qEnvironmentVariableIsSet(kConfig) ? std::optional(qgetenv(kConfig)) : std::nullopt;
        qunsetenv(kData);
        qunsetenv(kConfig);
        {
            const TempDataDir dir;
            QVERIFY(qEnvironmentVariableIsSet(kData));
            QVERIFY(qEnvironmentVariableIsSet(kConfig));
        }
        QVERIFY(!qEnvironmentVariableIsSet(kData));
        QVERIFY(!qEnvironmentVariableIsSet(kConfig));
        if (oldData) {
            qputenv(kData, *oldData);
        }
        if (oldConfig) {
            qputenv(kConfig, *oldConfig);
        }
    }

    void nestsAndRestoresInOrder()
    {
        const TempDataDir outer;
        {
            const TempDataDir inner;
            QVERIFY(inner.path() != outer.path());
            QCOMPARE(qEnvironmentVariable(kData), inner.dataPath());
        }
        QCOMPARE(qEnvironmentVariable(kData), outer.dataPath());
        QCOMPARE(qEnvironmentVariable(kConfig), outer.configPath());
    }
};

QTEST_GUILESS_MAIN(TestTempDataDir)
#include "tst_temp_data_dir.moc"
