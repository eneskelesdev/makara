// SPDX-License-Identifier: GPL-3.0-or-later
// T-014 (US-001): "Save and test" against the fake TMDB server: a valid key is verified within 10 s, stored and still
// there after a restart (owner-only file store); an invalid key is not stored and the previous one stays; without a
// network the key is stored anyway; a store failure keeps the previous key; the keychain fallback; log hygiene.
#include "FakeTmdbServer.h"
#include "FutureWait.h"
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "TempDataDir.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/TmdbClient.h"
#include "platform/FallbackSecretStore.h"
#include "platform/FileSecretStore.h"
#include "ui/TmdbSettingsViewModel.h"

#include <QElapsedTimer>
#include <QFile>
#include <QMetaProperty>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kKey = u"test-key-0000"_s;
const QString kOtherKey = u"test-key-other-5555"_s;
const QString kWrongKey = u"wrong-key-test-1234"_s;
const QString kEnvironmentKey = u"env-key-test-9876"_s;

// One "application run": network, client, store, key provider and view-model, as AppContext wires them.
struct Run
{
    std::unique_ptr<QNetworkAccessManager> network;
    std::unique_ptr<HttpClient> http;
    std::unique_ptr<TmdbClient> tmdb;
    std::unique_ptr<SecretStore> store;
    std::unique_ptr<TmdbKeyProvider> keys;
    std::unique_ptr<TmdbSettingsViewModel> settings;

    Run(const QUrl &apiBase, std::unique_ptr<SecretStore> secretStore, const QString &environmentKey = {})
        : network(std::make_unique<QNetworkAccessManager>())
        , store(std::move(secretStore))
    {
        HttpClient::Options options;
        options.timeout = 3s;
        http = std::make_unique<HttpClient>(*network, options);
        tmdb = std::make_unique<TmdbClient>(*http, TmdbClient::Endpoints{.apiBase = apiBase, .imageBase = QUrl()});
        keys = std::make_unique<TmdbKeyProvider>(*store, *tmdb, environmentKey);
        settings = std::make_unique<TmdbSettingsViewModel>(*keys);
    }

    ~Run()
    {
        settings.reset();
        keys.reset();
        tmdb.reset();
        http.reset();
        network.reset();
    }

    Run(const Run &) = delete;
    Run &operator=(const Run &) = delete;

    bool load() const
    {
        QSignalSpy loaded(keys.get(), &TmdbKeyProvider::loadedChanged);
        keys->load();
        return loaded.wait(3000);
    }

    std::optional<TmdbKeyProvider::SaveOutcome> save(const QString &key) const
    {
        return awaitResult(keys->saveAndTest(key), 10'000);
    }
};

} // namespace

class TestTmdbKeySettings : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_profile;
    std::unique_ptr<FakeTmdbServer> m_server;

    [[nodiscard]] QString secretsFile() const { return m_profile->configFilePath(u"secrets.ini"_s); }

    std::unique_ptr<Run> fileRun(const QString &environmentKey = {}) const
    {
        return std::make_unique<Run>(m_server->apiBaseUrl(), std::make_unique<FileSecretStore>(secretsFile()),
                                     environmentKey);
    }

private slots:
    void removalRestoresEnvironmentAcrossRestarts()
    {
        auto run = fileRun(kEnvironmentKey);
        QVERIFY(run->load());
        QCOMPARE(run->save(kKey), TmdbKeyProvider::SaveOutcome::Verified);
        QCOMPARE(run->settings->keySource(), u"settings"_s);
        run->settings->removeStoredKey();
        QVERIFY(run->settings->busy());
        run->settings->saveAndTest(kOtherKey);
        QTRY_VERIFY(!run->settings->busy());
        QCOMPARE(run->settings->keySource(), u"env"_s);
        QVERIFY(run->settings->maskedKey().isEmpty());
        QCOMPARE(run->keys->maskedKey(), TmdbKeyProvider::maskKey(kEnvironmentKey));
        run.reset();
        auto restarted = fileRun();
        QVERIFY(restarted->load());
        QVERIFY(!restarted->tmdb->hasApiKey());
    }

    void failedRemovalPreservesVerifiedKey()
    {
        auto store = std::make_unique<InMemorySecretStore>();
        auto *memory = store.get();
        Run run(m_server->apiBaseUrl(), std::move(store), kEnvironmentKey);
        QVERIFY(run.load());
        run.settings->saveAndTest(kKey);
        QTRY_COMPARE(run.settings->state(), u"verified"_s);
        memory->setFailing(true);
        run.settings->removeStoredKey();
        QTRY_VERIFY(run.settings->removeFailed());
        QCOMPARE(run.settings->state(), u"verified"_s);
        QCOMPARE(run.settings->keySource(), u"settings"_s);
        QVERIFY(memory->values().value(SecretStore::kTmdbApiKey.toString()) == kKey);
        memory->setFailing(false);
        run.settings->removeStoredKey();
        QTRY_VERIFY(!run.settings->busy());
        QVERIFY(!run.settings->removeFailed());
        QCOMPARE(run.settings->state(), u"idle"_s);
        QCOMPARE(run.settings->keySource(), u"env"_s);
    }

    void init()
    {
        m_profile = std::make_unique<TempDataDir>();
        QVERIFY(m_profile->isValid());
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        m_server->setExpectedKey(kKey);
    }

    void cleanup()
    {
        m_server.reset();
        m_profile.reset();
    }

    void validKeyIsVerifiedStoredAndSurvivesARestart()
    {
        {
            auto run = fileRun();
            QVERIFY(run->load());
            QVERIFY(!run->keys->hasKey());
            QSignalSpy becameValid(run->keys.get(), &TmdbKeyProvider::keyBecameValid);
            QSignalSpy keySaved(run->settings.get(), &TmdbSettingsViewModel::keySaved);
            QSignalSpy state(run->settings.get(), &TmdbSettingsViewModel::stateChanged);

            QElapsedTimer clock;
            clock.start();
            run->settings->saveAndTest(u"  %1 "_s.arg(kKey));
            QCOMPARE(run->settings->state(), u"testing"_s);
            QVERIFY(run->settings->busy());
            QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
            QVERIFY2(clock.elapsed() <= 10'000, "US-001: verified within 10 s");
            QVERIFY(!run->settings->busy());
            QCOMPARE(becameValid.count(), 1);
            QCOMPARE(keySaved.count(), 1);
            QCOMPARE(run->settings->keySource(), u"settings"_s);
            QCOMPARE(run->settings->maskedKey(), u"••••0000"_s);
            QCOMPARE(run->tmdb->apiKey(), kKey);
            QCOMPARE(m_server->requestCount(u"/authentication"_s), 1);
            QCOMPARE(m_server->requests().last().query.queryItemValue(u"api_key"_s), kKey);
        }
        // "Restart": a new graph on the same profile reads the key back.
        auto restarted = fileRun();
        QVERIFY(restarted->load());
        QCOMPARE(restarted->keys->source(), TmdbKeyProvider::Source::Settings);
        QCOMPARE(restarted->tmdb->apiKey(), kKey);
        QCOMPARE(restarted->settings->maskedKey(), u"••••0000"_s);
        QCOMPARE(QFile::permissions(secretsFile()) & ~(QFile::ReadUser | QFile::WriteUser),
                 QFile::ReadOwner | QFile::WriteOwner);
    }

    void invalidKeyIsNotStoredAndThePreviousKeyStays()
    {
        auto run = fileRun();
        QVERIFY(run->load());
        QCOMPARE(run->save(kKey), TmdbKeyProvider::SaveOutcome::Verified);
        QSignalSpy becameValid(run->keys.get(), &TmdbKeyProvider::keyBecameValid);
        QSignalSpy keyChanged(run->keys.get(), &TmdbKeyProvider::keyChanged);

        run->settings->saveAndTest(kWrongKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"invalid"_s, 10'000);
        QCOMPARE(becameValid.count(), 0);
        QCOMPARE(keyChanged.count(), 0);
        QCOMPARE(run->tmdb->apiKey(), kKey);
        QCOMPARE(run->settings->maskedKey(), u"••••0000"_s);
        QCOMPARE(*FileSecretStore(secretsFile()).readNow(SecretStore::kTmdbApiKey.toString()), kKey);

        // The candidate was checked with its own request; the key in use was never replaced meanwhile.
        QCOMPARE(m_server->requests().last().query.queryItemValue(u"api_key"_s), kWrongKey);
        run->settings->resetState();
        QCOMPARE(run->settings->state(), u"idle"_s);
    }

    void invalidKeyWithoutAPreviousOneLeavesNoKey()
    {
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        auto run = fileRun();
        QVERIFY(run->load());
        QCOMPARE(run->save(kWrongKey), TmdbKeyProvider::SaveOutcome::Invalid);
        QVERIFY(!run->keys->hasKey());
        QVERIFY(!QFile::exists(secretsFile()));
    }

    void emptyKeyIsInvalidWithoutARequest()
    {
        auto run = fileRun();
        QVERIFY(run->load());
        QCOMPARE(run->save(u"   "_s), TmdbKeyProvider::SaveOutcome::Invalid);
        QCOMPARE(m_server->requestCount(), 0);
    }

    void withoutNetworkTheKeyIsStoredAnyway()
    {
        const QUrl apiBase = m_server->apiBaseUrl();
        m_server.reset(); // connection refused: no network
        Run run(apiBase, std::make_unique<FileSecretStore>(secretsFile()));
        QVERIFY(run.load());
        QSignalSpy becameValid(run.keys.get(), &TmdbKeyProvider::keyBecameValid);
        QSignalSpy keySaved(run.settings.get(), &TmdbSettingsViewModel::keySaved);

        QElapsedTimer clock;
        clock.start();
        run.settings->saveAndTest(kKey);
        QTRY_COMPARE_WITH_TIMEOUT(run.settings->state(), u"offline"_s, 10'000);
        QVERIFY(clock.elapsed() <= 10'000);
        QCOMPARE(becameValid.count(), 0);
        QCOMPARE(keySaved.count(), 1);
        QCOMPARE(run.keys->source(), TmdbKeyProvider::Source::Settings);
        QCOMPARE(run.tmdb->apiKey(), kKey);
        QCOMPARE(*FileSecretStore(secretsFile()).readNow(SecretStore::kTmdbApiKey.toString()), kKey);
    }

    void storeFailureKeepsThePreviousKey()
    {
        auto memory = std::make_unique<InMemorySecretStore>();
        memory->setValues({{SecretStore::kTmdbApiKey.toString(), kKey}});
        InMemorySecretStore *store = memory.get();
        Run run(m_server->apiBaseUrl(), std::move(memory));
        QVERIFY(run.load());
        m_server->setExpectedKey(QString());
        store->setFailing(true);
        QSignalSpy becameValid(run.keys.get(), &TmdbKeyProvider::keyBecameValid);

        run.settings->saveAndTest(kOtherKey);
        QTRY_COMPARE_WITH_TIMEOUT(run.settings->state(), u"failed"_s, 10'000);
        QCOMPARE(becameValid.count(), 0);
        QCOMPARE(run.tmdb->apiKey(), kKey);
        QCOMPARE(store->values().value(SecretStore::kTmdbApiKey.toString()), kKey);
    }

    void savedKeyWinsOverTheEnvironment()
    {
        auto run = fileRun(kEnvironmentKey);
        QVERIFY(run->load());
        QCOMPARE(run->settings->keySource(), u"env"_s);
        QCOMPARE(run->tmdb->apiKey(), kEnvironmentKey);
        QCOMPARE(run->settings->maskedKey(), QString());
        QCOMPARE(run->save(kKey), TmdbKeyProvider::SaveOutcome::Verified);
        QCOMPARE(run->settings->keySource(), u"settings"_s);
        QCOMPARE(run->tmdb->apiKey(), kKey);

        // Next start with both: the stored key is used.
        auto restarted = fileRun(kEnvironmentKey);
        QVERIFY(restarted->load());
        QCOMPARE(restarted->keys->source(), TmdbKeyProvider::Source::Settings);
        QCOMPARE(restarted->tmdb->apiKey(), kKey);
    }

    void oneSaveAtATime()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(300ms);
        auto run = fileRun();
        QVERIFY(run->load());
        const QFuture<TmdbKeyProvider::SaveOutcome> first = run->keys->saveAndTest(kKey);
        QVERIFY(run->keys->isSaving());
        QCOMPARE(awaitResult(run->keys->saveAndTest(kOtherKey)), TmdbKeyProvider::SaveOutcome::StoreFailed);
        QCOMPARE(awaitResult(first, 10'000), TmdbKeyProvider::SaveOutcome::Verified);
        QVERIFY(!run->keys->isSaving());
        QCOMPARE(m_server->requestCount(u"/authentication"_s), 1);
    }

    void viewModelIgnoresASecondSaveWhileTesting()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(300ms);
        auto run = fileRun();
        QVERIFY(run->load());
        run->settings->saveAndTest(kKey);
        run->settings->saveAndTest(kOtherKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
        QCOMPARE(run->tmdb->apiKey(), kKey);
        QCOMPARE(m_server->requestCount(u"/authentication"_s), 1);
    }

    void keychainFailureFallsBackToTheFile()
    {
        auto keychain = std::make_unique<InMemorySecretStore>();
        keychain->setStorage(SecretStore::Storage::Keychain);
        keychain->setFailing(true);
        Run run(m_server->apiBaseUrl(), std::make_unique<FallbackSecretStore>(
                                            std::move(keychain), std::make_unique<FileSecretStore>(secretsFile())));
        QVERIFY(run.load());
        QVERIFY(!run.settings->keychainAvailable());
        QCOMPARE(run.save(kKey), TmdbKeyProvider::SaveOutcome::Verified);
        QCOMPARE(*FileSecretStore(secretsFile()).readNow(SecretStore::kTmdbApiKey.toString()), kKey);
    }

    void noFullKeyInAnyLogLine()
    {
        QLoggingCategory::setFilterRules(u"makara.*.debug=true"_s);
        LogCapture logs;
        {
            auto run = fileRun(kEnvironmentKey);
            QVERIFY(run->load());
            QCOMPARE(run->save(kWrongKey), TmdbKeyProvider::SaveOutcome::Invalid);
            QCOMPARE(run->save(kKey), TmdbKeyProvider::SaveOutcome::Verified);
        }
        {
            auto restarted = fileRun(kEnvironmentKey);
            QVERIFY(restarted->load());
        }
        m_server.reset();
        {
            Run offline(QUrl(u"http://127.0.0.1:9/tmdb/3"_s), std::make_unique<FileSecretStore>(secretsFile()));
            QVERIFY(offline.load());
            QCOMPARE(offline.save(kOtherKey), TmdbKeyProvider::SaveOutcome::SavedUnverified);
        }
        QLoggingCategory::setFilterRules(QString());
        QVERIFY(logs.size() > 0);
        for (const auto &message : logs.messages()) {
            for (const QString &secret : {kKey, kOtherKey, kWrongKey, kEnvironmentKey}) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.category + u": "_s + message.text));
            }
        }
        QVERIFY(logs.contains(u"…0000"_s));
    }
};

QTEST_GUILESS_MAIN(TestTmdbKeySettings)

#include "tst_tmdb_key_settings.moc"
