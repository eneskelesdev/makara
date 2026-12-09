// SPDX-License-Identifier: GPL-3.0-or-later
// Review T-002: a test executable started directly (not through CTest / run_isolated.sh) must not use the real profile.
// Runs tst_smoke as a user would (./build/dev/tests/tst_smoke) with a fake HOME and no MAKARA_* / XDG_* variables,
// and checks that it sandboxed itself below TMPDIR, wrote nothing into HOME and cleaned up afterwards.
#include <QDir>
#include <QDirIterator>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

class TestDirectRunIsolation : public QObject
{
    Q_OBJECT

private:
    struct Run
    {
        int exitCode = -1;
        QString output;
    };

    static QStringList filesBelow(const QString &dir)
    {
        QStringList files;
        QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            files.append(it.next());
        }
        return files;
    }

    static Run runDirectly(const QString &home, const QString &tmp, const QStringList &extraEnv = {})
    {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (const QString &name : env.keys()) {
            if (name.startsWith(QStringLiteral("MAKARA_")) || name.startsWith(QStringLiteral("XDG_"))) {
                env.remove(name);
            }
        }
        env.insert(QStringLiteral("HOME"), home);
        env.insert(QStringLiteral("TMPDIR"), tmp);
        for (const QString &entry : extraEnv) {
            env.insert(entry.section(u'=', 0, 0), entry.section(u'=', 1));
        }
        QProcess process;
        process.setProcessEnvironment(env);
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(QStringLiteral(MAKARA_SMOKE_EXECUTABLE), {QStringLiteral("-v1")});
        if (!process.waitForFinished(60000)) {
            process.kill();
            process.waitForFinished();
        }
        return Run{.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1,
                   .output = QString::fromLocal8Bit(process.readAll())};
    }

private slots:
    void directRunIsSandboxedAndCleanedUp()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString home = root.filePath(QStringLiteral("home"));
        const QString tmp = root.filePath(QStringLiteral("tmp"));
        QVERIFY(QDir().mkpath(home));
        QVERIFY(QDir().mkpath(tmp));

        const Run run = runDirectly(home, tmp);
        QVERIFY2(run.exitCode == 0, qPrintable(run.output));
        // The data/config test really ran (it is skipped only when there is no sandbox) and wrote its probe file.
        QVERIFY2(run.output.contains(QStringLiteral("PASS   : TestSmoke::hasPrivateWritableDataAndConfigDirs()")),
                 qPrintable(run.output));
        QVERIFY2(filesBelow(home).isEmpty(), qPrintable(filesBelow(home).join(u'\n')));
        QVERIFY2(filesBelow(tmp).isEmpty(), qPrintable(filesBelow(tmp).join(u'\n')));
    }

    void keepFlagKeepsTheSandbox()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString home = root.filePath(QStringLiteral("home"));
        const QString tmp = root.filePath(QStringLiteral("tmp"));
        QVERIFY(QDir().mkpath(home));
        QVERIFY(QDir().mkpath(tmp));

        const Run run = runDirectly(home, tmp, {QStringLiteral("MAKARA_KEEP_TEST_DIRS=1")});
        QVERIFY2(run.exitCode == 0, qPrintable(run.output));
        const QStringList kept = QDir(tmp).entryList({QStringLiteral("makara-tst_smoke.*")}, QDir::Dirs);
        QCOMPARE(kept.size(), 1);
        QVERIFY(run.output.contains(QStringLiteral("kept test directory: ")));
        QVERIFY(QFileInfo::exists(QDir(tmp).filePath(kept.first() + QStringLiteral("/data/probe.txt"))));
        QVERIFY(filesBelow(home).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDirectRunIsolation)
#include "tst_direct_run_isolation.moc"
