// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-014, ADR-007, NFR-07): FileSecretStore and FallbackSecretStore edge cases beyond the developer's tests:
// umask 000, special values, modes with execute / group bits, unreadable / corrupt / symlinked / dangling-symlink
// secrets.ini, concurrent writers, an interrupted (impossible) write keeps the previous value, no temporary files left,
// fallback switches once and stops asking the keychain, and no secret value in any log line or error detail.
// The real keychain is never used.
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "TempDataDir.h"
#include "platform/AppPaths.h"
#include "platform/FallbackSecretStore.h"
#include "platform/FileSecretStore.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

#include <memory>
#include <optional>
#include <vector>

#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

const QString kKeyName = SecretStore::kTmdbApiKey.toString();
const QString kSecret = u"qa-secret-value-7777"_s;
const QString kOtherSecret = u"qa-other-secret-3141"_s;

mode_t rawMode(const QString &path)
{
    struct stat info{};
    if (::stat(QFile::encodeName(path).constData(), &info) != 0) {
        return 07777;
    }
    return info.st_mode & 07777;
}

std::optional<SecretStore::ReadResult> readSync(SecretStore &store, const QString &key)
{
    std::optional<SecretStore::ReadResult> result;
    store.read(key, [&result](SecretStore::ReadResult value) { result = std::move(value); });
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 2000)) {
        return std::nullopt;
    }
    return result;
}

std::optional<SecretStore::WriteResult> writeSync(SecretStore &store, const QString &key, const QString &value)
{
    std::optional<SecretStore::WriteResult> result;
    store.write(key, value, [&result](SecretStore::WriteResult done) { result = std::move(done); });
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 2000)) {
        return std::nullopt;
    }
    return result;
}

QByteArray rawContents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Forks `children` processes; child i writes "child<i>/key" = "value-<i>-<round>" `rounds` times with its own
// FileSecretStore on secretsFile (AppPaths). All start together (a pipe is the start signal). Returns the number of
// failed writes over all children.
int forkWriters(int children, int rounds)
{
    const QString path = AppPaths::secretsFile();
    int start[2];
    if (::pipe(start) != 0) {
        return -1;
    }
    std::vector<pid_t> pids;
    for (int child = 0; child < children; ++child) {
        const pid_t pid = ::fork();
        if (pid == 0) {
            ::close(start[1]);
            char go = 0;
            (void)::read(start[0], &go, 1);
            FileSecretStore store(path);
            int failed = 0;
            for (int round = 0; round < rounds; ++round) {
                if (!store.writeNow(u"child%1/key"_s.arg(child), u"value-%1-%2"_s.arg(child).arg(round))) {
                    ++failed;
                }
            }
            ::_exit(failed);
        }
        pids.push_back(pid);
    }
    ::close(start[0]);
    ::close(start[1]); // EOF: every child starts now
    int failures = 0;
    for (const pid_t pid : pids) {
        int status = 0;
        ::waitpid(pid, &status, 0);
        failures += WIFEXITED(status) ? WEXITSTATUS(status) : 1000;
    }
    return failures;
}

class UmaskGuard
{
public:
    explicit UmaskGuard(mode_t mask)
        : m_previous(::umask(mask))
    {}
    ~UmaskGuard() { ::umask(m_previous); }
    UmaskGuard(const UmaskGuard &) = delete;
    UmaskGuard &operator=(const UmaskGuard &) = delete;

private:
    mode_t m_previous;
};

} // namespace

class TestSecretStoreQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_profile;

    [[nodiscard]] QString secretsFile() const { return m_profile->configFilePath(u"secrets.ini"_s); }

    void verifyNoSecretIn(const LogCapture &logs) const
    {
        for (const auto &message : logs.messages()) {
            for (const QString &secret : {kSecret, kOtherSecret}) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.category + u": "_s + message.text));
            }
        }
    }

private slots:
    void init()
    {
        m_profile = std::make_unique<TempDataDir>();
        QVERIFY(m_profile->isValid());
    }

    void cleanup()
    {
        // Restore permissions changed by a test so the temporary tree can be removed.
        QFile::setPermissions(m_profile->configPath(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        if (QFileInfo::exists(secretsFile())) {
            QFile::setPermissions(secretsFile(), QFile::ReadOwner | QFile::WriteOwner);
        }
        m_profile.reset();
    }

    // ------------------------------------------------------------------------------------------------ modes
    void createdOwnerOnlyEvenWithUmaskZero()
    {
        UmaskGuard guard(0);
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        // A rewrite goes through QSaveFile (a new inode): still 0600.
        QVERIFY(store.writeNow(kKeyName, kOtherSecret).has_value());
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        QCOMPARE(**store.readNow(kKeyName), kOtherSecret);
    }

    void widerModesAreNarrowed_data()
    {
        QTest::addColumn<int>("mode");
        QTest::newRow("0640") << 0640;
        QTest::newRow("0604") << 0604;
        QTest::newRow("0660") << 0660;
        QTest::newRow("0700 (owner exec)") << 0700;
        QTest::newRow("0777") << 0777;
    }

    void widerModesAreNarrowed()
    {
        QFETCH(int, mode);
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(::chmod(QFile::encodeName(secretsFile()).constData(), mode_t(mode)), 0);
        LogCapture logs;
        const auto value = store.readNow(kKeyName);
        QVERIFY(value.has_value());
        QCOMPARE(**value, kSecret);
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        QVERIFY(logs.contains(u"narrowed to 0600"_s, QtWarningMsg));
        verifyNoSecretIn(logs);
    }

    void ownerReadOnlyFileIsAcceptedAndStillWritable()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(::chmod(QFile::encodeName(secretsFile()).constData(), 0400), 0);
        LogCapture logs;
        QCOMPARE(**store.readNow(kKeyName), kSecret);
        QVERIFY(!logs.contains(u"narrowed"_s));
        // Not wider than owner-only: no group/other bits whatever happens on a write.
        (void)store.writeNow(kKeyName, kOtherSecret);
        QCOMPARE(rawMode(secretsFile()) & 0077, mode_t(0));
    }

    // ------------------------------------------------------------------------------------------------ values
    void specialValuesRoundTrip_data()
    {
        QTest::addColumn<QString>("value");
        QTest::newRow("bearer token")
            << u"eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiJxYSIsInN1YiI6InFhIn0.qa-signature_value-0000"_s;
        QTest::newRow("ini syntax") << u"a=b;c\"d\\e[f]#g"_s;
        QTest::newRow("unicode") << u"anahtar-ğüşiöç-ß-✓"_s;
        QTest::newRow("comma") << u"one,two,three"_s;
        QTest::newRow("long") << QString(1024, u'k');
    }

    void specialValuesRoundTrip()
    {
        QFETCH(QString, value);
        {
            FileSecretStore store(secretsFile());
            QVERIFY(store.writeNow(kKeyName, value).has_value());
        }
        FileSecretStore reopened(secretsFile());
        const auto read = reopened.readNow(kKeyName);
        QVERIFY(read.has_value());
        QVERIFY(read->has_value());
        QCOMPARE(**read, value);
    }

    void otherKeysAreKept()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(u"opensubtitles/password"_s, kOtherSecret).has_value());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QVERIFY(store.removeNow(kKeyName).has_value());
        QCOMPARE(**store.readNow(u"opensubtitles/password"_s), kOtherSecret);
        QVERIFY(!store.readNow(kKeyName)->has_value());
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
    }

    // ------------------------------------------------------------------------------------------------ bad files
    void unreadableFileIsAnErrorNotACrash()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(::chmod(QFile::encodeName(secretsFile()).constData(), 0000), 0);
        if (::access(QFile::encodeName(secretsFile()).constData(), R_OK) == 0) {
            QSKIP("running as root: mode 0000 is still readable");
        }
        LogCapture logs;
        const auto read = store.readNow(kKeyName);
        QVERIFY2(!read.has_value(), "an unreadable secrets file is an error, not 'no key'");
        QCOMPARE(read.error().code, ErrorCode::IoError);
        QVERIFY(!read.error().detail.contains(kSecret));
        verifyNoSecretIn(logs);
    }

    void corruptFileIsReported()
    {
        QDir().mkpath(m_profile->configPath());
        {
            QFile file(secretsFile());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFile::ReadOwner | QFile::WriteOwner));
            QByteArray garbage;
            for (int i = 0; i < 512; ++i) {
                garbage.append(char((i * 37) % 256));
            }
            file.write(garbage);
        }
        FileSecretStore store(secretsFile());
        LogCapture logs;
        // Either an error or "nothing stored"; never a crash or a bogus value.
        const auto read = store.readNow(kKeyName);
        if (read.has_value()) {
            QVERIFY(!read->has_value());
        }
        // A new value can be stored (or the write is refused) and the file stays owner-only.
        const auto written = store.writeNow(kKeyName, kSecret);
        QCOMPARE(rawMode(secretsFile()) & 0077, mode_t(0));
        if (written) {
            QCOMPARE(**store.readNow(kKeyName), kSecret);
        }
        verifyNoSecretIn(logs);
    }

    void danglingSymlinkIsNotFollowedOnCreate()
    {
        // secrets.ini -> a file that does not exist (somewhere else). Creating it through the link would put the secret
        // outside the config directory with whatever mode the target gets.
        QDir().mkpath(m_profile->configPath());
        const QString target = m_profile->path() + u"/elsewhere/target.ini"_s;
        QDir().mkpath(QFileInfo(target).absolutePath());
        QVERIFY(QFile::link(target, secretsFile()));
        FileSecretStore store(secretsFile());
        LogCapture logs;
        const auto written = store.writeNow(kKeyName, kSecret);
        if (QFileInfo::exists(target)) {
            // Followed: at least it must be owner-only.
            QCOMPARE(rawMode(target) & 0077, mode_t(0));
        } else {
            QVERIFY2(!written.has_value(), "nothing was created, so the write must report a failure");
        }
        verifyNoSecretIn(logs);
    }

    void symlinkToAWideFileIsNarrowed()
    {
        QDir().mkpath(m_profile->configPath());
        const QString target = m_profile->path() + u"/elsewhere/target.ini"_s;
        QDir().mkpath(QFileInfo(target).absolutePath());
        {
            QFile file(target);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("[tmdb]\napi_key=" + kSecret.toUtf8() + "\n");
        }
        QCOMPARE(::chmod(QFile::encodeName(target).constData(), 0644), 0);
        QVERIFY(QFile::link(target, secretsFile()));
        FileSecretStore store(secretsFile());
        QCOMPARE(**store.readNow(kKeyName), kSecret);
        QCOMPARE(rawMode(target), mode_t(0600));
        QVERIFY(store.writeNow(kKeyName, kOtherSecret).has_value());
        // Wherever the value ended up, no copy readable by others exists.
        QCOMPARE(rawMode(secretsFile()) & 0077, mode_t(0));
        QCOMPARE(rawMode(target) & 0077, mode_t(0));
        QCOMPARE(**store.readNow(kKeyName), kOtherSecret);
    }

    // ------------------------------------------------------------------------------------------------ atomicity
    void failedWriteKeepsThePreviousValueOnDisk()
    {
        if (::geteuid() == 0) {
            QSKIP("root ignores directory permissions");
        }
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        // The directory is read-only: the atomic replace (temporary file + rename) cannot happen, as when the disk is
        // full or the process dies before the rename.
        QVERIFY(QFile::setPermissions(m_profile->configPath(), QFile::ReadOwner | QFile::ExeOwner));
        LogCapture logs;
        const auto written = store.writeNow(kKeyName, kOtherSecret);
        QVERIFY(QFile::setPermissions(m_profile->configPath(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY2(!written.has_value(), "a write that could not happen must not report success");
        QVERIFY(!written.error().detail.contains(kOtherSecret));
        QByteArray onDisk = rawContents(secretsFile());
        QVERIFY2(onDisk.contains(kSecret.toUtf8()), onDisk.constData());
        QVERIFY2(!onDisk.contains(kOtherSecret.toUtf8()), onDisk.constData());
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        verifyNoSecretIn(logs);
    }

    void failedWriteIsNotReadBackOrPersistedLater()
    {
        // QA T-014 #1 (fixed): a write reported as failed must change nothing; neither a later read in this session nor
        // the next successful write of another key may see / persist its value. The provider meanwhile says
        // "Couldn't save the key; the previous one stays".
        if (::geteuid() == 0) {
            QSKIP("root ignores directory permissions");
        }
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QVERIFY(QFile::setPermissions(m_profile->configPath(), QFile::ReadOwner | QFile::ExeOwner));
        const auto written = store.writeNow(kKeyName, kOtherSecret);
        QVERIFY(QFile::setPermissions(m_profile->configPath(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(!written.has_value());

        const auto readBack = store.readNow(kKeyName);
        QVERIFY(readBack.has_value());
        QCOMPARE(**readBack, kSecret);

        // Another key is stored later (e.g. OpenSubtitles credentials, T-037): only that key may change on disk.
        QVERIFY(store.writeNow(u"opensubtitles/username"_s, u"someone"_s).has_value());
        const QByteArray onDisk = rawContents(secretsFile());
        QVERIFY2(!onDisk.contains(kOtherSecret.toUtf8()), onDisk.constData());
    }

    void noTemporaryFilesAreLeft()
    {
        FileSecretStore store(secretsFile());
        for (int i = 0; i < 5; ++i) {
            QVERIFY(store.writeNow(kKeyName, kSecret + QString::number(i)).has_value());
        }
        QVERIFY(store.removeNow(kKeyName).has_value());
        const QStringList entries = QDir(m_profile->configPath()).entryList(QDir::Files | QDir::Hidden);
        for (const QString &entry : entries) {
            QVERIFY2(entry == u"secrets.ini"_s, qPrintable(u"left behind: "_s + entry));
        }
    }

    void concurrentProcessesDoNotLoseKeys()
    {
        // Several processes (two app instances, or the app and a later tool) write different keys to the same,
        // already existing file at the same time. The store locks the file (QLockFile) and merges: at the end every key
        // holds its last value and the file is owner-only. fork() children write with their own store object.
        FileSecretStore seed(secretsFile());
        QVERIFY(seed.writeNow(u"seed/key"_s, u"seed"_s).has_value());
        constexpr int kChildren = 4;
        constexpr int kRounds = 15;
        const int failures = forkWriters(kChildren, kRounds);
        QCOMPARE(failures, 0);
        FileSecretStore store(secretsFile());
        for (int child = 0; child < kChildren; ++child) {
            const auto value = store.readNow(u"child%1/key"_s.arg(child));
            QVERIFY(value.has_value());
            QVERIFY2(value->has_value(), qPrintable(u"child %1 lost its key"_s.arg(child)));
            QCOMPARE(**value, u"value-%1-%2"_s.arg(child).arg(kRounds - 1));
        }
        QCOMPARE(**store.readNow(u"seed/key"_s), u"seed"_s);
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
    }

    void concurrentFirstCreationDoesNotFail()
    {
        // QA T-014 #2 (fixed): writers that find no secrets.ini all create it; the ones losing the race (EEXIST) go on
        // with the file the winner created. Every write succeeds in every attempt.
        QDir().mkpath(m_profile->configPath());
        constexpr int kAttempts = 30;
        int failures = 0;
        for (int attempt = 0; attempt < kAttempts; ++attempt) {
            QVERIFY(!QFileInfo::exists(secretsFile()) || QFile::remove(secretsFile()));
            failures += forkWriters(4, 1);
            QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        }
        QCOMPARE(failures, 0);
    }

    // ------------------------------------------------------------------------------------------------ fallback
    void fallbackSwitchesOnceAndStopsAskingTheKeychain()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        keychain->setFailing(true);
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QCOMPARE(store.storage(), SecretStore::Storage::Keychain);
        QSignalSpy changed(&store, &SecretStore::storageChanged);
        LogCapture logs;

        const auto first = readSync(store, kKeyName);
        QVERIFY(first.has_value());
        QVERIFY(first->has_value());
        QVERIFY(!(*first)->has_value());
        QCOMPARE(store.storage(), SecretStore::Storage::File);
        QCOMPARE(changed.count(), 1);
        QVERIFY(logs.contains(u"keychain unavailable"_s, QtWarningMsg));
        const int keychainReads = primary->readCount();

        QVERIFY(writeSync(store, kKeyName, kSecret)->has_value());
        QCOMPARE(*readSync(store, kKeyName)->value(), kSecret);
        QCOMPARE(primary->readCount(), keychainReads);
        QCOMPARE(primary->writeCount(), 0);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(rawMode(secretsFile()), mode_t(0600));
        verifyNoSecretIn(logs);
    }

    void fallbackKeychainWriteLeavesNoPlainTextCopy()
    {
        // The keychain was unavailable in an earlier session (value in the file); now it works.
        {
            FileSecretStore file(secretsFile());
            QVERIFY(file.writeNow(kKeyName, kSecret).has_value());
        }
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QCOMPARE(*readSync(store, kKeyName)->value(), kSecret);
        QVERIFY(writeSync(store, kKeyName, kOtherSecret)->has_value());
        QCOMPARE(primary->values().value(kKeyName), kOtherSecret);
        QFile file(secretsFile());
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray contents = file.readAll();
            QVERIFY2(!contents.contains(kSecret.toUtf8()), "old plain-text copy left");
            QVERIFY2(!contents.contains(kOtherSecret.toUtf8()), "new value written to the file too");
        }
        QCOMPARE(*readSync(store, kKeyName)->value(), kOtherSecret);
    }
};

QTEST_GUILESS_MAIN(TestSecretStoreQa)

#include "tst_secret_store_qa.moc"
