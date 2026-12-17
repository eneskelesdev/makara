// SPDX-License-Identifier: GPL-3.0-or-later
// T-014 (ADR-007, NFR-07): FileSecretStore (0600 on creation and on every read / write, a wider mode is narrowed with
// a warning, nothing is created by a read), FallbackSecretStore (keychain first, the file once the keychain fails;
// file copy removed after a keychain write), the asynchronous callback contract, and InMemorySecretStore. The real
// keychain is never used here (no D-Bus session in the tests).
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

#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

const QString kKeyName = SecretStore::kTmdbApiKey.toString();
const QString kSecret = u"test-key-0000"_s;

constexpr QFileDevice::Permissions kOwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QFileDevice::Permissions modeOf(const QString &path)
{
    // ReadUser / WriteUser mirror the owner bits for the current user; compare the owner/group/other bits only.
    return QFile::permissions(path) & ~(QFileDevice::ReadUser | QFileDevice::WriteUser | QFileDevice::ExeUser);
}

std::optional<SecretStore::ReadResult> readSync(SecretStore &store, const QString &key)
{
    std::optional<SecretStore::ReadResult> result;
    store.read(key, [&result](SecretStore::ReadResult value) { result = std::move(value); });
    if (result) {
        qWarning("read answered inside the call");
        return std::nullopt;
    }
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 2000)) {
        return std::nullopt;
    }
    return result;
}

std::optional<SecretStore::WriteResult> writeSync(SecretStore &store, const QString &key, const QString &value)
{
    std::optional<SecretStore::WriteResult> result;
    store.write(key, value, [&result](SecretStore::WriteResult done) { result = std::move(done); });
    if (result) {
        qWarning("write answered inside the call");
        return std::nullopt;
    }
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 2000)) {
        return std::nullopt;
    }
    return result;
}

std::optional<SecretStore::WriteResult> removeSync(SecretStore &store, const QString &key)
{
    std::optional<SecretStore::WriteResult> result;
    store.remove(key, [&result](SecretStore::WriteResult done) { result = std::move(done); });
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 2000)) {
        return std::nullopt;
    }
    return result;
}

} // namespace

class TestSecretStore : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_profile;

    [[nodiscard]] QString secretsFile() const { return m_profile->configFilePath(u"secrets.ini"_s); }

private slots:
    void init()
    {
        m_profile = std::make_unique<TempDataDir>();
        QVERIFY(m_profile->isValid());
    }

    void cleanup() { m_profile.reset(); }

    void secretsFileIsInTheConfigDirectory() { QCOMPARE(AppPaths::secretsFile(), secretsFile()); }

    // ------------------------------------------------------------------------------------------------ file store
    void fileStoreRoundTrip()
    {
        FileSecretStore store(m_profile->configFilePath(u"sub/dir/secrets.ini"_s));
        QCOMPARE(store.storage(), SecretStore::Storage::File);
        const auto empty = readSync(store, kKeyName);
        QVERIFY(empty && empty->has_value());
        QVERIFY(!empty->value().has_value());
        QVERIFY2(!QFile::exists(store.filePath()), "a read never creates the file");

        const auto written = writeSync(store, kKeyName, kSecret);
        QVERIFY(written && written->has_value());
        QVERIFY(QFile::exists(store.filePath()));
        const auto read = readSync(store, kKeyName);
        QVERIFY(read && read->has_value());
        QCOMPARE(read->value(), std::optional<QString>(kSecret));

        const auto other = readSync(store, u"opensubtitles/password"_s);
        QVERIFY(other && other->has_value() && !other->value().has_value());

        QVERIFY(writeSync(store, kKeyName, u"test-key-1111"_s).value().has_value());
        QCOMPARE(store.readNow(kKeyName).value(), std::optional<QString>(u"test-key-1111"_s));

        const auto removed = removeSync(store, kKeyName);
        QVERIFY(removed && removed->has_value());
        QVERIFY(!store.readNow(kKeyName).value().has_value());
        QVERIFY(store.removeNow(kKeyName).has_value()); // removing again succeeds
    }

    void fileIsCreatedOwnerOnly()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(modeOf(secretsFile()), kOwnerOnly);
        // Rewriting keeps the mode (QSaveFile replaces the file).
        QVERIFY(store.writeNow(u"opensubtitles/username"_s, u"user"_s).has_value());
        QCOMPARE(modeOf(secretsFile()), kOwnerOnly);
    }

    void widerModeIsNarrowedOnReadWithAWarning()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QVERIFY(QFile::setPermissions(secretsFile(), kOwnerOnly | QFileDevice::ReadGroup | QFileDevice::ReadOther));
        LogCapture logs;
        const auto read = readSync(store, kKeyName);
        QVERIFY(read && read->has_value());
        QCOMPARE(read->value(), std::optional<QString>(kSecret));
        QCOMPARE(modeOf(secretsFile()), kOwnerOnly);
        QVERIFY(logs.contains(u"narrowed to 0600"_s, QtWarningMsg));
        QVERIFY(logs.contains(u"0644"_s, QtWarningMsg));
        for (const auto &message : logs.messages()) {
            QVERIFY(!message.text.contains(kSecret));
        }
    }

    void widerModeIsNarrowedBeforeAWrite()
    {
        QFile file(secretsFile());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QVERIFY(QFile::setPermissions(secretsFile(), kOwnerOnly | QFileDevice::ReadOther | QFileDevice::WriteOther));
        FileSecretStore store(secretsFile());
        LogCapture logs;
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(modeOf(secretsFile()), kOwnerOnly);
        QVERIFY(logs.contains(u"narrowed to 0600"_s, QtWarningMsg));
    }

    void ownerOnlyFileGivesNoWarning()
    {
        FileSecretStore store(secretsFile());
        QVERIFY(store.writeNow(kKeyName, kSecret).has_value());
        LogCapture logs;
        QVERIFY(store.readNow(kKeyName).has_value());
        QVERIFY(!logs.contains(u"narrowed"_s));
    }

    void unwritableDirectoryIsAnError()
    {
        if (::geteuid() == 0) {
            QSKIP("root ignores directory permissions");
        }
        const QString dir = m_profile->configFilePath(u"locked"_s);
        QVERIFY(QDir().mkpath(dir));
        QVERIFY(QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        FileSecretStore store(dir + u"/secrets.ini"_s);
        LogCapture logs;
        const auto written = store.writeNow(kKeyName, kSecret);
        QVERIFY(!written);
        QCOMPARE(written.error().code, ErrorCode::IoError);
        QVERIFY(!written.error().detail.contains(kSecret));
        QVERIFY(QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    }

    void callbacksAreDroppedWithTheStore()
    {
        bool called = false;
        {
            FileSecretStore store(secretsFile());
            store.read(kKeyName, [&called](const SecretStore::ReadResult &) { called = true; });
        }
        QTest::qWait(50);
        QVERIFY(!called);
    }

    // ------------------------------------------------------------------------------------------------ fallback
    void fallbackUsesTheKeychainWhileItWorks()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QSignalSpy storageChanged(&store, &SecretStore::storageChanged);

        QVERIFY(writeSync(store, kKeyName, kSecret).value().has_value());
        QCOMPARE(primary->values().value(kKeyName), kSecret);
        QVERIFY2(!QFile::exists(secretsFile()), "no plain-text copy while the keychain works");
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QCOMPARE(store.storage(), SecretStore::Storage::Keychain);
        QVERIFY(!store.usingFallback());
        QCOMPARE(storageChanged.count(), 0);

        QVERIFY(removeSync(store, kKeyName).value().has_value());
        QVERIFY(!primary->values().contains(kKeyName));
    }

    void fallbackSwitchesToTheFileWhenTheKeychainFails()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        keychain->setFailing(true);
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QSignalSpy storageChanged(&store, &SecretStore::storageChanged);
        LogCapture logs;

        const auto written = writeSync(store, kKeyName, kSecret);
        QVERIFY(written && written->has_value());
        QVERIFY(store.usingFallback());
        QCOMPARE(store.storage(), SecretStore::Storage::File);
        QCOMPARE(storageChanged.count(), 1);
        QVERIFY(logs.contains(u"keychain unavailable"_s, QtWarningMsg));
        QCOMPARE(FileSecretStore(secretsFile()).readNow(kKeyName).value(), std::optional<QString>(kSecret));
        QCOMPARE(modeOf(secretsFile()), kOwnerOnly);

        // The session stays on the file, even if the keychain would answer again.
        primary->setFailing(false);
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QVERIFY(primary->values().isEmpty());
        QCOMPARE(storageChanged.count(), 1);
        for (const auto &message : logs.messages()) {
            QVERIFY(!message.text.contains(kSecret));
        }
    }

    void fallbackReadFailureReadsTheFile()
    {
        QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, kSecret).has_value());
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setFailing(true);
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QVERIFY(store.usingFallback());
    }

    void fallbackFindsAFileValueTheKeychainDoesNotHave()
    {
        QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, kSecret).has_value());
        FallbackSecretStore store(std::make_unique<InMemorySecretStore>(),
                                  std::make_unique<FileSecretStore>(secretsFile()));
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QVERIFY(!store.usingFallback());
    }

    void fileValueNewerThanTheKeychainsIsPreferredAndMoved()
    {
        // The keychain held A; in a session where it failed, B was saved to the file. Now it works again: B wins, is
        // moved into the keychain and no plain-text copy is left.
        QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, kSecret).has_value());
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        keychain->setValues({{kKeyName, u"test-key-old-1111"_s}});
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        LogCapture logs;
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QCOMPARE(primary->values().value(kKeyName), kSecret);
        QVERIFY(!FileSecretStore(secretsFile()).readNow(kKeyName).value().has_value());
        QVERIFY(!store.usingFallback());
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        for (const auto &message : logs.messages()) {
            QVERIFY(!message.text.contains(kSecret));
        }
    }

    // T-037: the old file value is not moved over a value (or a removal) that was asked for while it was read.
    void writeDuringAReadWins()
    {
        for (const bool remove : {false, true}) {
            QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, u"test-key-old-1111"_s).has_value());
            auto keychain = std::make_unique<InMemorySecretStore>();
            InMemorySecretStore *primary = keychain.get();
            FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
            bool readDone = false;
            bool changeDone = false;
            store.read(kKeyName, [&readDone](const SecretStore::ReadResult &) { readDone = true; });
            const auto changed = [&changeDone](const SecretStore::WriteResult &) { changeDone = true; };
            if (remove) {
                store.remove(kKeyName, changed);
            } else {
                store.write(kKeyName, kSecret, changed);
            }
            QTRY_VERIFY(readDone && changeDone);
            QCOMPARE(primary->values().value(kKeyName), remove ? QString() : kSecret);
            QVERIFY(!FileSecretStore(secretsFile()).readNow(kKeyName).value().has_value());
        }
    }

    void fileValueStaysWhenTheKeychainRefusesIt()
    {
        QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, kSecret).has_value());
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        keychain->setValues({{kKeyName, u"test-key-old-1111"_s}});
        keychain->setWritesFailing(true);
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QSignalSpy storageChanged(&store, &SecretStore::storageChanged);
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        QCOMPARE(primary->values().value(kKeyName), u"test-key-old-1111"_s);
        QCOMPARE(FileSecretStore(secretsFile()).readNow(kKeyName).value(), std::optional<QString>(kSecret));
        QVERIFY(store.usingFallback());
        QCOMPARE(storageChanged.count(), 1);
    }

    void removeClearsBothCopiesAndReportsFailures()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        auto file = std::make_unique<InMemorySecretStore>();
        auto *primary = keychain.get();
        auto *backup = file.get();
        primary->setValues({{kKeyName, kSecret}});
        backup->setValues(primary->values());
        FallbackSecretStore store(std::move(keychain), std::move(file));

        backup->setFailing(true);
        QVERIFY(!removeSync(store, kKeyName).value().has_value());
        QVERIFY(primary->values().contains(kKeyName));
        backup->setFailing(false);
        primary->setFailing(true);
        QVERIFY(!removeSync(store, kKeyName).value().has_value());
        QVERIFY(primary->values().contains(kKeyName));
        primary->setFailing(false);
        backup->setValues(primary->values());
        QVERIFY(removeSync(store, kKeyName).value().has_value());
        QVERIFY(primary->values().isEmpty());
        QVERIFY(backup->values().isEmpty());
    }

    void removalInFileModeCannotLeaveAnOlderKeychainKey()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        auto *primary = keychain.get();
        primary->setValues({{kKeyName, u"test-key-old-1111"_s}});
        primary->setFailing(true);
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QVERIFY(writeSync(store, kKeyName, kSecret).value().has_value());
        QVERIFY(store.usingFallback());
        QVERIFY(!removeSync(store, kKeyName).value().has_value());
        QVERIFY(readSync(store, kKeyName).value().value() == kSecret);
        primary->setFailing(false);
        QVERIFY(removeSync(store, kKeyName).value().has_value());
        QVERIFY(primary->values().isEmpty());
        QVERIFY(!FileSecretStore(secretsFile()).readNow(kKeyName).value().has_value());
    }

    void standaloneFileStoreCreatesPrivateDirectory()
    {
        const QString dir = m_profile->configFilePath(u"new"_s);
        const QString path = dir + u"/secrets.ini"_s;
        QVERIFY(FileSecretStore(path).writeNow(kKeyName, kSecret).has_value());
        QCOMPARE(modeOf(dir), kOwnerOnly | QFileDevice::ExeOwner);
        QCOMPARE(modeOf(path), kOwnerOnly);
    }

    void keychainWriteRemovesTheFileCopy()
    {
        QVERIFY(FileSecretStore(secretsFile()).writeNow(kKeyName, u"test-key-old-1111"_s).has_value());
        auto keychain = std::make_unique<InMemorySecretStore>();
        InMemorySecretStore *primary = keychain.get();
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(secretsFile()));
        QVERIFY(writeSync(store, kKeyName, kSecret).value().has_value());
        QCOMPARE(primary->values().value(kKeyName), kSecret);
        QVERIFY(!FileSecretStore(secretsFile()).readNow(kKeyName).value().has_value());
    }

    void bothStoresFailing()
    {
        if (::geteuid() == 0) {
            QSKIP("root ignores directory permissions");
        }
        const QString dir = m_profile->configFilePath(u"locked"_s);
        QVERIFY(QDir().mkpath(dir));
        QVERIFY(QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setFailing(true);
        FallbackSecretStore store(std::move(keychain), std::make_unique<FileSecretStore>(dir + u"/secrets.ini"_s));
        const auto written = writeSync(store, kKeyName, kSecret);
        QVERIFY(written && !written->has_value());
        QCOMPARE(written->error().code, ErrorCode::IoError);
        QVERIFY(QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    }

    // ------------------------------------------------------------------------------------------------ in-memory
    void inMemoryStoreIsAsynchronousAndScriptable()
    {
        InMemorySecretStore store;
        QCOMPARE(store.storage(), SecretStore::Storage::Memory);
        QVERIFY(writeSync(store, kKeyName, kSecret).value().has_value());
        QCOMPARE(readSync(store, kKeyName).value().value(), std::optional<QString>(kSecret));
        store.setFailing(true);
        const auto failed = readSync(store, kKeyName);
        QVERIFY(failed && !failed->has_value());
        QCOMPARE(failed->error().code, ErrorCode::IoError);
        QSignalSpy storageChanged(&store, &SecretStore::storageChanged);
        store.setStorage(SecretStore::Storage::File);
        QCOMPARE(storageChanged.count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestSecretStore)

#include "tst_secret_store.moc"
