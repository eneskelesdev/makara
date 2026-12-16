// SPDX-License-Identifier: GPL-3.0-or-later
// T-038 (US-026, ADR-007): "Save and test" of the OpenSubtitles account against the fake server: valid details are
// stored and still there after a restart; refused or untested ones are not and the previous ones stay; a store failure
// leaves no mixture; "Remove account" empties the store; nothing secret in the log. The subtitle language order
// (US-013).
#include "FakeOpenSubtitlesServer.h"
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "TempDataDir.h"
#include "library/OpenSubtitlesAccountService.h"
#include "net/HttpClient.h"
#include "net/OpenSubtitlesClient.h"
#include "platform/FileSecretStore.h"
#include "player/SubtitleLanguages.h"
#include "ui/SubtitleSettingsViewModel.h"

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QMetaProperty>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kKey = u"test-key-0000"_s;
const QString kUser = u"test-user-arsivci"_s;
const QString kPassword = u" test-password-1 "_s; // spaces belong to it
const QString kOtherKey = u"test-key-other-5555"_s;

const QString kKeyEntry = SecretStore::kOpenSubtitlesApiKey.toString();
const QString kUserEntry = SecretStore::kOpenSubtitlesUsername.toString();
const QString kPasswordEntry = SecretStore::kOpenSubtitlesPassword.toString();

// One "application run", as AppContext wires it.
struct Run
{
    QNetworkAccessManager network;
    HttpClient http;
    OpenSubtitlesClient client;
    std::unique_ptr<SecretStore> store;
    OpenSubtitlesAccountService account;
    SubtitleSettingsViewModel settings;

    Run(const QUrl &base, std::unique_ptr<SecretStore> secrets, const QString &settingsFile)
        : http(network, options())
        , client(http, base, nullptr, 1ms)
        , store(std::move(secrets))
        , account(*store, client)
        , settings(account, settingsFile)
    {}

    static HttpClient::Options options()
    {
        HttpClient::Options options;
        options.timeout = 1s;
        return options;
    }

    [[nodiscard]] bool load()
    {
        account.load();
        return QTest::qWaitFor([this] { return account.isLoaded(); });
    }

    // The state after the test.
    [[nodiscard]] QString save(const QString &key, const QString &user, const QString &password)
    {
        settings.saveAndTest(key, user, password);
        return QTest::qWaitFor([this] { return !settings.busy(); }, 10'000) ? settings.state() : u"still busy"_s;
    }
};

} // namespace

class TestOpenSubtitlesAccount : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_profile;
    std::unique_ptr<FakeOpenSubtitlesServer> m_server;

    [[nodiscard]] QString settingsFile() const { return m_profile->configFilePath(u"makara.conf"_s); }

    [[nodiscard]] std::unique_ptr<Run> fileRun() const
    {
        return std::make_unique<Run>(m_server->apiBaseUrl(),
                                     std::make_unique<FileSecretStore>(m_profile->configFilePath(u"secrets.ini"_s)),
                                     settingsFile());
    }

    // `memory`: the run's store.
    [[nodiscard]] std::unique_ptr<Run> memoryRun(InMemorySecretStore *&memory,
                                                 const QHash<QString, QString> &values = {}) const
    {
        auto store = std::make_unique<InMemorySecretStore>();
        store->setValues(values);
        memory = store.get();
        return std::make_unique<Run>(m_server->apiBaseUrl(), std::move(store), settingsFile());
    }

    [[nodiscard]] static QHash<QString, QString> stored()
    {
        return {{kKeyEntry, kKey}, {kUserEntry, kUser}, {kPasswordEntry, kPassword}};
    }

private slots:
    void init()
    {
        m_profile = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeOpenSubtitlesServer>();
        QVERIFY(m_server->listen());
    }

    void cleanup()
    {
        m_server.reset();
        m_profile.reset();
    }

    void validAccountIsStoredAndSurvivesRestart()
    {
        auto run = fileRun();
        QVERIFY(run->load());
        QVERIFY(!run->settings.hasAccount());
        QSignalSpy saved(&run->settings, &SubtitleSettingsViewModel::accountSaved);
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(run->save(u" test-key-0000 "_s, u" test-user-arsivci "_s, kPassword), u"signedIn"_s);
        QVERIFY(timer.elapsed() < 10'000);
        QCOMPARE(run->settings.remainingDownloads(), 17);
        QCOMPARE(saved.count(), 1);
        QVERIFY(run->client.isSignedIn());

        run.reset();
        auto restarted = fileRun();
        QVERIFY(restarted->load());
        QVERIFY(restarted->settings.hasAccount());
        QCOMPARE(restarted->settings.maskedKey(), u"••••0000"_s);
        QCOMPARE(restarted->settings.username(), kUser);
        // Empty fields stand for the stored values: exactly what was typed is sent again.
        m_server->clearRequests();
        QCOMPARE(restarted->save({}, {}, {}), u"signedIn"_s);
        const auto login = m_server->requests().value(0);
        QCOMPARE(login.headers.value("api-key"), kKey.toLatin1());
        const QJsonObject body = QJsonDocument::fromJson(login.body).object();
        QCOMPARE(body.value(u"username"_s).toString(), kUser);
        QCOMPARE(body.value(u"password"_s).toString(), kPassword);
    }

    void refusedDetailsAreNotStored_data()
    {
        QTest::addColumn<FakeOpenSubtitlesServer::Mode>("mode");
        QTest::addColumn<QString>("state");
        using Mode = FakeOpenSubtitlesServer::Mode;
        QTest::newRow("user name or password") << Mode::BadCredentials << u"badCredentials"_s;
        QTest::newRow("API key") << Mode::BadApiKey << u"badKey"_s;
        QTest::newRow("no answer") << Mode::Timeout << u"offline"_s;
    }

    void refusedDetailsAreNotStored()
    {
        QFETCH(FakeOpenSubtitlesServer::Mode, mode);
        QFETCH(QString, state);
        for (const auto &before : {QHash<QString, QString>{}, stored()}) {
            InMemorySecretStore *store = nullptr;
            auto run = memoryRun(store, before);
            QVERIFY(run->load());
            m_server->setMode(mode);
            QCOMPARE(run->save(kOtherKey, u"other-user"_s, u"other-password"_s), state);
            QCOMPARE(store->values(), before);
            QCOMPARE(store->writeCount(), 0);
            QCOMPARE(run->settings.hasAccount(), !before.isEmpty());
            QCOMPARE(run->settings.remainingDownloads(), -1);
        }
    }

    void offline()
    {
        InMemorySecretStore *store = nullptr;
        auto run = memoryRun(store);
        QVERIFY(run->load());
        m_server.reset();
        QCOMPARE(run->save(kKey, kUser, kPassword), u"offline"_s);
        QVERIFY(store->values().isEmpty());
    }

    void storeFailureKeepsThePreviousAccount()
    {
        InMemorySecretStore *store = nullptr;
        auto run = memoryRun(store, stored());
        QVERIFY(run->load());
        store->setWritesFailing(true);
        QCOMPARE(run->save(kOtherKey, {}, {}), u"failed"_s);
        QCOMPARE(store->values(), stored());
        QCOMPARE(run->settings.maskedKey(), u"••••0000"_s);
        QVERIFY(!run->client.isSignedIn());
    }

    void removeAccount()
    {
        InMemorySecretStore *store = nullptr;
        auto run = memoryRun(store);
        QVERIFY(run->load());
        QCOMPARE(run->save(kKey, kUser, kPassword), u"signedIn"_s);
        QCOMPARE(store->values(), stored());

        store->setFailing(true);
        run->settings.removeAccount();
        QVERIFY(run->settings.removing());
        QTRY_VERIFY(!run->settings.busy());
        QVERIFY(run->settings.removeFailed());
        QVERIFY(run->settings.hasAccount());

        store->setFailing(false);
        run->settings.removeAccount();
        QTRY_VERIFY(!run->settings.busy());
        QVERIFY(!run->settings.removeFailed());
        QVERIFY(store->values().isEmpty());
        QVERIFY(!run->settings.hasStoredDetails());
        QVERIFY(run->settings.maskedKey().isEmpty() && run->settings.username().isEmpty());
        QCOMPARE(run->settings.state(), u"idle"_s);
        QVERIFY(!run->client.isSignedIn());
    }

    // What a failed removal left behind can still be removed.
    void incompleteAccount()
    {
        InMemorySecretStore *store = nullptr;
        auto run = memoryRun(store, {{kPasswordEntry, kPassword}});
        QVERIFY(run->load());
        QVERIFY(!run->settings.hasAccount());
        QVERIFY(run->settings.hasStoredDetails());
        run->settings.removeAccount();
        QTRY_VERIFY(store->values().isEmpty());
    }

    void nothingSecretIsLoggedOrExposed()
    {
        QLoggingCategory::setFilterRules(u"makara.*=true"_s);
        LogCapture log;
        InMemorySecretStore *store = nullptr;
        auto run = memoryRun(store);
        QVERIFY(run->load());
        QCOMPARE(run->save(kKey, kUser, kPassword), u"signedIn"_s);
        m_server->setMode(FakeOpenSubtitlesServer::Mode::BadCredentials);
        QCOMPARE(run->save({}, {}, {}), u"badCredentials"_s);
        store->setWritesFailing(true);
        m_server->setMode(FakeOpenSubtitlesServer::Mode::Normal);
        QCOMPARE(run->save({}, {}, {}), u"failed"_s);
        QVERIFY(log.size() > 0);
        for (const QString &secret : {kKey, kUser, kPassword.trimmed()}) {
            QVERIFY(!log.contains(secret));
        }
        const QMetaObject *meta = run->settings.metaObject();
        for (int i = 0; i < meta->propertyCount(); ++i) {
            const QString value = meta->property(i).read(&run->settings).toString();
            QVERIFY2(!value.contains(kKey) && !value.contains(kPassword.trimmed()), meta->property(i).name());
        }
        QLoggingCategory::setFilterRules(QString());
    }

    void languageOrder()
    {
        InMemorySecretStore *store = nullptr;
        {
            auto run = memoryRun(store);
            SubtitleSettingsViewModel &settings = run->settings;
            QCOMPARE(settings.languages(), (QStringList{u"tr"_s, u"en"_s}));
            settings.addLanguage(u"de"_s);
            settings.addLanguage(u"de"_s); // once
            settings.addLanguage(u"qqz"_s);
            QCOMPARE(settings.languages(), (QStringList{u"tr"_s, u"en"_s, u"de"_s}));
            settings.moveLanguage(2, 0);
            settings.moveLanguage(0, -1);
            settings.moveLanguage(2, 3);
            QCOMPARE(settings.languages(), (QStringList{u"de"_s, u"tr"_s, u"en"_s}));
            settings.removeLanguage(1);
            for (const QVariant &entry : settings.addableLanguages()) {
                const QString code = entry.toMap().value(u"code"_s).toString();
                QVERIFY(code != u"de" && code != u"en");
            }
        }
        auto restarted = memoryRun(store);
        QCOMPARE(restarted->settings.languages(), (QStringList{u"de"_s, u"en"_s}));
        restarted->settings.removeLanguage(0);
        restarted->settings.removeLanguage(0); // the last one stays
        QCOMPARE(restarted->settings.languages(), QStringList{u"en"_s});
        QCOMPARE(SubtitleLanguages::load(QSettings(settingsFile(), QSettings::IniFormat)), QStringList{u"en"_s});
    }
};

QTEST_GUILESS_MAIN(TestOpenSubtitlesAccount)

#include "tst_opensubtitles_account.moc"
