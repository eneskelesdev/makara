// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-014, US-001, NFR-07): TmdbKeyProvider / TmdbSettingsViewModel against the fake TMDB server, beyond the
// developer's tests: a server that does not answer (timeout) and a 500 are "offline, saved"; keyBecameValid only on a
// verification and exactly once per save (never on load / env / offline / invalid); a slow start-up read does not undo
// a save that finished first; the stored key removed or changed outside the app; the provider destroyed while a save is
// running; a Bearer (v4) key; every QML-visible property and every log line free of the full key, the environment key
// included.
#include "FakeTmdbServer.h"
#include "FutureWait.h"
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "TempDataDir.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/TmdbClient.h"
#include "platform/FileSecretStore.h"
#include "ui/TmdbSettingsViewModel.h"

#include <QElapsedTimer>
#include <QMetaProperty>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QtTest>

#include <functional>
#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kKey = u"qa-valid-key-0000"_s;
const QString kOtherKey = u"qa-other-key-5555"_s;
const QString kEnvironmentKey = u"qa-env-key-9876"_s;
const QString kBearer = u"eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiJxYS10ZXN0In0.qa-bearer-signature-4242"_s;

// A store whose reads answer only when the test says so (a keychain waiting for its unlock prompt).
class HeldReadStore : public InMemorySecretStore
{
public:
    void read(const QString &key, ReadCallback done) override
    {
        const auto values = this->values();
        m_held.append([key, done = std::move(done), values] {
            done(values.contains(key) ? std::optional<QString>(values.value(key)) : std::optional<QString>());
        });
    }
    void releaseReads()
    {
        const auto held = std::exchange(m_held, {});
        for (const auto &answer : held) {
            answer();
        }
    }
    [[nodiscard]] qsizetype heldReads() const { return m_held.size(); }

private:
    QList<std::function<void()>> m_held;
};

struct Run
{
    std::unique_ptr<QNetworkAccessManager> network;
    std::unique_ptr<HttpClient> http;
    std::unique_ptr<TmdbClient> tmdb;
    std::unique_ptr<SecretStore> store;
    std::unique_ptr<TmdbKeyProvider> keys;
    std::unique_ptr<TmdbSettingsViewModel> settings;

    Run(const QUrl &apiBase, std::unique_ptr<SecretStore> secretStore, const QString &environmentKey = {},
        std::chrono::milliseconds timeout = 3s)
        : network(std::make_unique<QNetworkAccessManager>())
        , store(std::move(secretStore))
    {
        HttpClient::Options options;
        options.timeout = timeout;
        options.backoffBase = 50ms;
        options.retryAfterUnit = 10ms;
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
        return keys->isLoaded() || loaded.wait(3000);
    }

    // Every readable property of the view-model, as text (what QML can see).
    [[nodiscard]] QStringList visibleValues() const
    {
        QStringList values;
        const QMetaObject *meta = settings->metaObject();
        for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
            values << meta->property(i).read(settings.get()).toString();
        }
        return values;
    }
};

} // namespace

class TestTmdbKeySettingsQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_profile;
    std::unique_ptr<FakeTmdbServer> m_server;

    [[nodiscard]] QString secretsFile() const { return m_profile->configFilePath(u"secrets.ini"_s); }

    std::unique_ptr<Run> fileRun(const QString &environmentKey = {}, std::chrono::milliseconds timeout = 3s) const
    {
        return std::make_unique<Run>(m_server->apiBaseUrl(), std::make_unique<FileSecretStore>(secretsFile()),
                                     environmentKey, timeout);
    }

    static void verifyNothingVisibleContains(const Run &run, const QStringList &secrets)
    {
        for (const QString &value : run.visibleValues()) {
            for (const QString &secret : secrets) {
                QVERIFY2(!value.contains(secret), qPrintable(value));
            }
        }
    }

private slots:
    void init()
    {
        m_profile = std::make_unique<TempDataDir>();
        QVERIFY(m_profile->isValid());
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
    }

    void cleanup()
    {
        m_server.reset();
        m_profile.reset();
    }

    // ------------------------------------------------------------------------------------------------ outcomes
    void unansweredRequestTimesOutAsOfflineAndSaves()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(5s);
        auto run = fileRun({}, 1s);
        QVERIFY(run->load());
        QSignalSpy becameValid(run->keys.get(), &TmdbKeyProvider::keyBecameValid);
        QElapsedTimer clock;
        clock.start();
        run->settings->saveAndTest(kKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"offline"_s, 10'000);
        QVERIFY(clock.elapsed() < 4'000);
        QCOMPARE(becameValid.count(), 0);
        QCOMPARE(run->keys->source(), TmdbKeyProvider::Source::Settings);
        QCOMPARE(*FileSecretStore(secretsFile()).readNow(SecretStore::kTmdbApiKey.toString()), kKey);
    }

    void serverErrorIsOfflineAndSaves()
    {
        m_server->setMode(FakeTmdbServer::Mode::ServerError);
        auto run = fileRun();
        QVERIFY(run->load());
        run->settings->saveAndTest(kKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"offline"_s, 10'000);
        QCOMPARE(run->keys->source(), TmdbKeyProvider::Source::Settings);
    }

    void rateLimitedValidationIsRetriedAndVerified()
    {
        m_server->setMode(FakeTmdbServer::Mode::RateLimitOnce);
        m_server->setRetryAfter(1);
        auto run = fileRun();
        QVERIFY(run->load());
        run->settings->saveAndTest(kKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
    }

    void bearerKeyIsVerifiedAndNeverLogged()
    {
        m_server->setExpectedKey(kBearer);
        QLoggingCategory::setFilterRules(u"makara.*.debug=true"_s);
        LogCapture logs;
        {
            auto run = fileRun();
            QVERIFY(run->load());
            run->settings->saveAndTest(kBearer);
            QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
            QVERIFY(m_server->requests().last().authorization.contains(kBearer.toUtf8()));
            QCOMPARE(run->settings->maskedKey(), u"••••4242"_s);
            verifyNothingVisibleContains(*run, {kBearer});
        }
        {
            auto restarted = fileRun();
            QVERIFY(restarted->load());
            QCOMPARE(restarted->tmdb->apiKey(), kBearer);
        }
        QLoggingCategory::setFilterRules(QString());
        for (const auto &message : logs.messages()) {
            QVERIFY2(!message.text.contains(kBearer), qPrintable(message.text));
            // Not even the signature part on its own.
            QVERIFY2(!message.text.contains(u"qa-bearer-signature"_s), qPrintable(message.text));
        }
    }

    // ------------------------------------------------------------------------------------------------ keyBecameValid
    void keyBecameValidOnlyOnVerificationAndOncePerSave()
    {
        {
            FileSecretStore seed(secretsFile());
            QVERIFY(seed.writeNow(SecretStore::kTmdbApiKey.toString(), kKey).has_value());
        }
        auto run = fileRun(kEnvironmentKey);
        QSignalSpy becameValid(run->keys.get(), &TmdbKeyProvider::keyBecameValid);
        QVERIFY(run->load());
        QCOMPARE(becameValid.count(), 0); // a stored key at start-up is not "newly validated"
        run->keys->setEnvironmentKey(kOtherKey);
        QCOMPARE(becameValid.count(), 0);

        // Re-saving the same key verifies it again: one emission for this save.
        run->settings->saveAndTest(kKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
        QCOMPARE(becameValid.count(), 1);

        // Invalid: none.
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        run->settings->saveAndTest(kOtherKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"invalid"_s, 10'000);
        QCOMPARE(becameValid.count(), 1);

        // Valid new key: exactly one more, and the key in use changed when it was emitted.
        m_server->setMode(FakeTmdbServer::Mode::Normal);
        QString keyAtEmission;
        connect(run->keys.get(), &TmdbKeyProvider::keyBecameValid, this,
                [&run, &keyAtEmission] { keyAtEmission = run->tmdb->apiKey(); });
        run->settings->saveAndTest(kOtherKey);
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
        QTest::qWait(100);
        QCOMPARE(becameValid.count(), 2);
        QCOMPARE(keyAtEmission, kOtherKey);
        QVERIFY(run->keys->hasKey());

        // Reload: nothing.
        QVERIFY(run->load());
        QTest::qWait(100);
        QCOMPARE(becameValid.count(), 2);
    }

    // ------------------------------------------------------------------------------------------------ races
    void slowStartUpReadDoesNotUndoAFinishedSave()
    {
        auto held = std::make_unique<HeldReadStore>();
        held->setValues({{SecretStore::kTmdbApiKey.toString(), kKey}});
        HeldReadStore *store = held.get();
        Run run(m_server->apiBaseUrl(), std::move(held));
        QSignalSpy loaded(run.keys.get(), &TmdbKeyProvider::loadedChanged);
        run.keys->load();
        QCOMPARE(store->heldReads(), 1);
        QVERIFY(!run.settings->loaded());

        // The user saves a new key before the start-up read answers.
        QCOMPARE(awaitResult(run.keys->saveAndTest(kOtherKey), 10'000), TmdbKeyProvider::SaveOutcome::Verified);
        QVERIFY(run.settings->loaded());
        QCOMPARE(run.tmdb->apiKey(), kOtherKey);

        // The stale answer (old key) arrives afterwards: the saved key stays.
        store->releaseReads();
        QTest::qWait(50);
        QCOMPARE(run.tmdb->apiKey(), kOtherKey);
        QCOMPARE(run.settings->maskedKey(), u"••••5555"_s);
        QCOMPARE(loaded.count(), 1);
    }

    void providerDestroyedWhileSavingDoesNotCrash()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(300ms);
        {
            auto run = fileRun();
            QVERIFY(run->load());
            run->settings->saveAndTest(kKey);
            QCOMPARE(run->settings->state(), u"testing"_s);
        } // quit while testing
        QTest::qWait(600);
        // Whatever happened, a new run starts cleanly and no other-readable file exists.
        auto restarted = fileRun();
        QVERIFY(restarted->load());
        if (QFileInfo::exists(secretsFile())) {
            QCOMPARE(QFile::permissions(secretsFile()) &
                         (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther),
                     QFile::Permissions());
        }
    }

    void stateCanBeResetOnlyWhenNotTesting()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(300ms);
        auto run = fileRun();
        QVERIFY(run->load());
        run->settings->saveAndTest(kKey);
        run->settings->resetState();
        QCOMPARE(run->settings->state(), u"testing"_s);
        QVERIFY(run->settings->busy());
        QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
        run->settings->resetState();
        QCOMPARE(run->settings->state(), u"idle"_s);
    }

    // ------------------------------------------------------------------------------------------------ outside changes
    void storedKeyRemovedOutsideFallsBackToTheEnvironment()
    {
        auto run = fileRun(kEnvironmentKey);
        QVERIFY(run->load());
        QCOMPARE(run->keys->source(), TmdbKeyProvider::Source::Environment);
        QCOMPARE(run->tmdb->apiKey(), kEnvironmentKey);
        QCOMPARE(run->settings->maskedKey(), QString());
        QCOMPARE(awaitResult(run->keys->saveAndTest(kKey), 10'000), TmdbKeyProvider::SaveOutcome::Verified);
        QCOMPARE(run->tmdb->apiKey(), kKey);

        // Changed by hand, then removed by hand: a reload follows the store.
        QVERIFY(FileSecretStore(secretsFile()).writeNow(SecretStore::kTmdbApiKey.toString(), kOtherKey).has_value());
        QVERIFY(run->load());
        QTRY_COMPARE(run->tmdb->apiKey(), kOtherKey);
        QVERIFY(FileSecretStore(secretsFile()).removeNow(SecretStore::kTmdbApiKey.toString()).has_value());
        QVERIFY(run->load());
        QTRY_COMPARE(run->keys->source(), TmdbKeyProvider::Source::Environment);
        QCOMPARE(run->tmdb->apiKey(), kEnvironmentKey);
        QCOMPARE(run->settings->keySource(), u"env"_s);
        QCOMPARE(run->settings->maskedKey(), QString());

        // A blank value in the file counts as none.
        QVERIFY(FileSecretStore(secretsFile()).writeNow(SecretStore::kTmdbApiKey.toString(), u"   "_s).has_value());
        QVERIFY(run->load());
        QTest::qWait(50);
        QCOMPARE(run->keys->source(), TmdbKeyProvider::Source::Environment);
    }

    void blankEnvironmentMeansNoKey()
    {
        auto run = fileRun(u" \t\n "_s);
        QVERIFY(run->load());
        QVERIFY(!run->settings->hasKey());
        QCOMPARE(run->settings->keySource(), u"none"_s);
        QVERIFY(!run->tmdb->hasApiKey());
        auto padded = fileRun(u"  %1 \n"_s.arg(kEnvironmentKey));
        QVERIFY(padded->load());
        QCOMPARE(padded->tmdb->apiKey(), kEnvironmentKey);
    }

    // ------------------------------------------------------------------------------------------------ secrecy
    void noFullKeyAnywhereVisible()
    {
        QLoggingCategory::setFilterRules(u"makara.*.debug=true"_s);
        LogCapture logs;
        const QStringList secrets{kKey, kOtherKey, kEnvironmentKey};
        {
            auto run = fileRun(kEnvironmentKey);
            QSignalSpy keySaved(run->settings.get(), &TmdbSettingsViewModel::keySaved);
            QVERIFY(run->load());
            verifyNothingVisibleContains(*run, secrets);

            m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
            run->settings->saveAndTest(kOtherKey);
            QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"invalid"_s, 10'000);
            verifyNothingVisibleContains(*run, secrets);

            m_server->setMode(FakeTmdbServer::Mode::Normal);
            run->settings->saveAndTest(kKey);
            QTRY_COMPARE_WITH_TIMEOUT(run->settings->state(), u"verified"_s, 10'000);
            verifyNothingVisibleContains(*run, secrets);
            QCOMPARE(keySaved.count(), 1);
            QVERIFY(keySaved.first().isEmpty()); // the signal carries nothing
        }
        {
            // Store failure: error details are logged.
            auto failing = std::make_unique<InMemorySecretStore>();
            failing->setFailing(true);
            Run run(m_server->apiBaseUrl(), std::move(failing), kEnvironmentKey);
            QVERIFY(run.load());
            run.settings->saveAndTest(kOtherKey);
            QTRY_COMPARE_WITH_TIMEOUT(run.settings->state(), u"failed"_s, 10'000);
            verifyNothingVisibleContains(run, secrets);
        }
        QLoggingCategory::setFilterRules(QString());
        QVERIFY(logs.size() > 0);
        for (const auto &message : logs.messages()) {
            for (const QString &secret : secrets) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.category + u": "_s + message.text));
            }
        }
        // The environment key appears only redacted.
        QVERIFY(logs.contains(u"…9876"_s));
    }
};

QTEST_GUILESS_MAIN(TestTmdbKeySettingsQa)

#include "tst_tmdb_key_settings_qa.moc"
