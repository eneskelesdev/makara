// SPDX-License-Identifier: GPL-3.0-or-later
// T-014: TmdbKeyProvider without network: the precedence rule (Settings > MAKARA_TMDB_API_KEY > none), the mask shown
// to QML, loading the stored key (asynchronous, store failures), what reaches TmdbClient, and TmdbSettingsViewModel's
// properties for each source. saveAndTest() against the fake server: tests/integration/tst_tmdb_key_settings.cpp.
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/TmdbClient.h"
#include "ui/TmdbSettingsViewModel.h"

#include <QMetaProperty>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kStored = u"test-key-0000"_s;
const QString kEnvironment = u"env-key-test-9876"_s;

} // namespace

class TestTmdbKeyProvider : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb;
    std::unique_ptr<InMemorySecretStore> m_store;

    std::unique_ptr<TmdbKeyProvider> makeProvider(const QString &stored, const QString &environment)
    {
        if (!stored.isNull()) {
            m_store->setValues({{SecretStore::kTmdbApiKey.toString(), stored}});
        }
        return std::make_unique<TmdbKeyProvider>(*m_store, *m_tmdb, environment);
    }

    static bool loadAndWait(TmdbKeyProvider &provider)
    {
        QSignalSpy loaded(&provider, &TmdbKeyProvider::loadedChanged);
        provider.load();
        return provider.isLoaded() || loaded.wait(2000);
    }

private slots:
    void init()
    {
        m_network = std::make_unique<QNetworkAccessManager>();
        m_http = std::make_unique<HttpClient>(*m_network, HttpClient::Options{});
        // No server: nothing here sends a request.
        m_tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s), .imageBase = QUrl()});
        m_store = std::make_unique<InMemorySecretStore>();
    }

    void cleanup()
    {
        m_store.reset();
        m_tmdb.reset();
        m_http.reset();
        m_network.reset();
    }

    // ------------------------------------------------------------------------------------------------ precedence
    void resolve_data()
    {
        QTest::addColumn<QString>("stored");
        QTest::addColumn<QString>("environment");
        QTest::addColumn<TmdbKeyProvider::Source>("source");
        QTest::addColumn<QString>("key");

        using S = TmdbKeyProvider::Source;
        QTest::newRow("neither") << QString() << QString() << S::None << QString();
        QTest::newRow("settings only") << kStored << QString() << S::Settings << kStored;
        QTest::newRow("environment only") << QString() << kEnvironment << S::Environment << kEnvironment;
        QTest::newRow("both: settings win") << kStored << kEnvironment << S::Settings << kStored;
        QTest::newRow("blank setting: environment") << u"   "_s << kEnvironment << S::Environment << kEnvironment;
        QTest::newRow("blank environment") << QString() << u" \t"_s << S::None << QString();
        QTest::newRow("trimmed") << u"  %1\n"_s.arg(kStored) << QString() << S::Settings << kStored;
    }

    void resolve()
    {
        QFETCH(QString, stored);
        QFETCH(QString, environment);
        QFETCH(TmdbKeyProvider::Source, source);
        QFETCH(QString, key);
        const auto resolved = TmdbKeyProvider::resolve(stored, environment);
        QCOMPARE(resolved.source, source);
        QCOMPARE(resolved.key, key);
    }

    void environmentKeyReadsTheVariable()
    {
        qputenv(TmdbKeyProvider::kEnvironmentVariable, "  env-key-test-9876 ");
        QCOMPARE(TmdbKeyProvider::environmentKey(), kEnvironment);
        qunsetenv(TmdbKeyProvider::kEnvironmentVariable);
        QCOMPARE(TmdbKeyProvider::environmentKey(), QString());
        QCOMPARE(QString::fromLatin1(TmdbKeyProvider::kEnvironmentVariable), u"MAKARA_TMDB_API_KEY"_s);
    }

    void maskKey()
    {
        QCOMPARE(TmdbKeyProvider::maskKey(u""), QString());
        QCOMPARE(TmdbKeyProvider::maskKey(u"abc"), u"••••"_s);
        QCOMPARE(TmdbKeyProvider::maskKey(u"abcd"), u"••••"_s);
        QCOMPARE(TmdbKeyProvider::maskKey(u"0123456789abcdef3f9a"), u"••••3f9a"_s);
        QVERIFY(!TmdbKeyProvider::maskKey(kStored).contains(u"test-key"));
    }

    // ------------------------------------------------------------------------------------------------ load
    void notLoadedUntilTheStoreAnswers()
    {
        auto provider = makeProvider(kStored, QString());
        QVERIFY(!provider->isLoaded());
        QVERIFY(!provider->hasKey());
        provider->load();
        // The store answers asynchronously, never inside load().
        QVERIFY(!provider->isLoaded());
        QVERIFY(!m_tmdb->hasApiKey());
        QSignalSpy loaded(provider.get(), &TmdbKeyProvider::loadedChanged);
        QVERIFY(loaded.wait(2000));
        QVERIFY(provider->isLoaded());
        QCOMPARE(m_store->readCount(), 1);
    }

    void loadAppliesThePrecedenceRuleToTheClient_data()
    {
        QTest::addColumn<QString>("stored");
        QTest::addColumn<QString>("environment");
        QTest::addColumn<TmdbKeyProvider::Source>("source");
        QTest::addColumn<QString>("clientKey");
        QTest::addColumn<QString>("keySource");
        QTest::addColumn<QString>("maskedKey");

        using S = TmdbKeyProvider::Source;
        QTest::newRow("none") << QString() << QString() << S::None << QString() << u"none"_s << QString();
        QTest::newRow("settings") << kStored << QString() << S::Settings << kStored << u"settings"_s << u"••••0000"_s;
        // The field stays empty for an environment key: its placeholder says so (s08 tmdb-env).
        QTest::newRow("environment") << QString() << kEnvironment << S::Environment << kEnvironment << u"env"_s
                                     << QString();
        QTest::newRow("both") << kStored << kEnvironment << S::Settings << kStored << u"settings"_s << u"••••0000"_s;
    }

    void loadAppliesThePrecedenceRuleToTheClient()
    {
        QFETCH(QString, stored);
        QFETCH(QString, environment);
        QFETCH(TmdbKeyProvider::Source, source);
        QFETCH(QString, clientKey);
        QFETCH(QString, keySource);
        QFETCH(QString, maskedKey);

        auto provider = makeProvider(stored, environment);
        TmdbSettingsViewModel settings(*provider);
        QSignalSpy keyChanged(&settings, &TmdbSettingsViewModel::keyChanged);
        QVERIFY(loadAndWait(*provider));
        QCOMPARE(provider->source(), source);
        QCOMPARE(provider->hasKey(), source != TmdbKeyProvider::Source::None);
        QCOMPARE(m_tmdb->apiKey(), clientKey);
        QVERIFY(settings.loaded());
        QCOMPARE(settings.keySource(), keySource);
        QCOMPARE(settings.hasKey(), source != TmdbKeyProvider::Source::None);
        QCOMPARE(settings.maskedKey(), maskedKey);
        QCOMPARE(settings.state(), u"idle"_s);
        QCOMPARE(settings.environmentVariable(), u"MAKARA_TMDB_API_KEY"_s);
        QCOMPARE(keyChanged.count(), source == TmdbKeyProvider::Source::None ? 0 : 1);
    }

    void storeFailureLeavesTheEnvironmentKey()
    {
        m_store->setFailing(true);
        auto provider = makeProvider(QString(), kEnvironment);
        LogCapture logs;
        QVERIFY(loadAndWait(*provider));
        QCOMPARE(provider->source(), TmdbKeyProvider::Source::Environment);
        QCOMPARE(m_tmdb->apiKey(), kEnvironment);
        QVERIFY(logs.contains(u"cannot read the stored TMDB key"_s, QtWarningMsg));
    }

    void storeFailureWithoutEnvironmentMeansNoKey()
    {
        m_store->setFailing(true);
        auto provider = makeProvider(QString(), QString());
        QVERIFY(loadAndWait(*provider));
        QVERIFY(provider->isLoaded());
        QVERIFY(!provider->hasKey());
        QVERIFY(!m_tmdb->hasApiKey());
    }

    void setEnvironmentKeyReappliesTheRule()
    {
        auto provider = makeProvider(QString(), QString());
        QVERIFY(loadAndWait(*provider));
        QSignalSpy keyChanged(provider.get(), &TmdbKeyProvider::keyChanged);
        provider->setEnvironmentKey(kEnvironment);
        QCOMPARE(provider->source(), TmdbKeyProvider::Source::Environment);
        QCOMPARE(keyChanged.count(), 1);
        provider->setEnvironmentKey(QString());
        QCOMPARE(provider->source(), TmdbKeyProvider::Source::None);
        QVERIFY(!m_tmdb->hasApiKey());
    }

    void keychainAvailabilityFollowsTheStore()
    {
        auto provider = makeProvider(QString(), QString());
        TmdbSettingsViewModel settings(*provider);
        QVERIFY(settings.keychainAvailable());
        QSignalSpy changed(&settings, &TmdbSettingsViewModel::keychainAvailableChanged);
        m_store->setStorage(SecretStore::Storage::File);
        QCOMPARE(changed.count(), 1);
        QVERIFY(!settings.keychainAvailable());
        m_store->setStorage(SecretStore::Storage::Keychain);
        QVERIFY(settings.keychainAvailable());
    }

    // ------------------------------------------------------------------------------------------------ log hygiene
    void noFullKeyInLogsOrProperties()
    {
        QLoggingCategory::setFilterRules(u"makara.*.debug=true"_s);
        LogCapture logs;
        for (const QString &environment : {QString(), kEnvironment}) {
            auto provider = makeProvider(kStored, environment);
            TmdbSettingsViewModel settings(*provider);
            QVERIFY(loadAndWait(*provider));
            provider->setEnvironmentKey(kEnvironment);
            const QMetaObject *meta = settings.metaObject();
            for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
                const QString value = meta->property(i).read(&settings).toString();
                QVERIFY2(!value.contains(kStored) && !value.contains(kEnvironment), meta->property(i).name());
            }
        }
        QLoggingCategory::setFilterRules(QString());
        QVERIFY(logs.size() > 0);
        for (const auto &message : logs.messages()) {
            QVERIFY2(!message.text.contains(kStored), qPrintable(message.text));
            QVERIFY2(!message.text.contains(kEnvironment), qPrintable(message.text));
        }
        QVERIFY(logs.contains(u"…0000"_s));
    }
};

QTEST_GUILESS_MAIN(TestTmdbKeyProvider)

#include "tst_tmdb_key_provider.moc"
