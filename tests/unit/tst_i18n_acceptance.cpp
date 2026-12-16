// SPDX-License-Identifier: GPL-3.0-or-later
// T-003 QA: acceptance checks for US-034 / NFR-13 that complement tst_language_manager and tst_fmt:
// - the settings file resolves to <XDG_CONFIG_HOME>/makara/makara.conf (ADR-003) without MAKARA_CONFIG_DIR, and the
//   language choice is persisted there (never in the real ~/.config: XDG_CONFIG_HOME points at a temporary dir);
// - plural forms of every numerus ID follow the language rules for several n (NFR-13 f);
// - Turkish falls back to English when the Turkish catalog cannot be loaded at all (NFR-13 b).
#include "TempDataDir.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

namespace {
// Sets (or unsets, for a null value) an environment variable for the object's lifetime.
class ScopedEnv
{
public:
    ScopedEnv(const char *name, const QByteArray &value)
        : m_name(name)
        , m_wasSet(qEnvironmentVariableIsSet(name))
        , m_previous(qgetenv(name))
    {
        if (value.isNull()) {
            qunsetenv(name);
        } else {
            qputenv(name, value);
        }
    }
    ~ScopedEnv()
    {
        if (m_wasSet) {
            qputenv(m_name, m_previous);
        } else {
            qunsetenv(m_name);
        }
    }
    ScopedEnv(const ScopedEnv &) = delete;
    ScopedEnv &operator=(const ScopedEnv &) = delete;

private:
    const char *m_name;
    bool m_wasSet;
    QByteArray m_previous;
};

QStringList numerusIdsIn(const QString &tsFile)
{
    QFile file(tsFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QStringList ids;
    static const QRegularExpression re(QStringLiteral("<message id=\"([^\"]+)\" numerus=\"yes\""));
    auto it = re.globalMatch(QString::fromUtf8(file.readAll()));
    while (it.hasNext()) {
        ids.append(it.next().captured(1));
    }
    return ids;
}
} // namespace

class TestI18nAcceptance : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Same identity as main.cpp: organizationName stays empty, so AppConfigLocation is <XDG_CONFIG_HOME>/makara.
        QCoreApplication::setOrganizationDomain(QStringLiteral("makara.local"));
        QCoreApplication::setApplicationName(QStringLiteral("makara"));
        QVERIFY(QCoreApplication::organizationName().isEmpty());
    }

    void defaultSettingsFileIsUnderXdgConfigMakara()
    {
        QTemporaryDir xdg;
        QVERIFY(xdg.isValid());
        const ScopedEnv noOverride("MAKARA_CONFIG_DIR", QByteArray());
        const ScopedEnv config("XDG_CONFIG_HOME", xdg.path().toUtf8());

        QCOMPARE(AppPaths::configDir(), QDir(xdg.path()).filePath(QStringLiteral("makara")));
        QCOMPARE(AppPaths::settingsFile(), QDir(xdg.path()).filePath(QStringLiteral("makara/makara.conf")));
        QVERIFY(!AppPaths::settingsFile().contains(QStringLiteral("makara.local")));
    }

    void environmentOverrideWins()
    {
        QTemporaryDir xdg;
        QTemporaryDir profile;
        const ScopedEnv config("XDG_CONFIG_HOME", xdg.path().toUtf8());
        const ScopedEnv override("MAKARA_CONFIG_DIR", (profile.path() + QStringLiteral("/conf/")).toUtf8());
        QCOMPARE(AppPaths::settingsFile(), profile.path() + QStringLiteral("/conf/makara.conf"));
    }

    // The app's own path (AppPaths::settingsFile(), as main.cpp passes it) is where the choice is written and read.
    void choicePersistsInDefaultSettingsFile()
    {
        QTemporaryDir xdg;
        const ScopedEnv noOverride("MAKARA_CONFIG_DIR", QByteArray());
        const ScopedEnv config("XDG_CONFIG_HOME", xdg.path().toUtf8());
        const QString expectedFile = QDir(xdg.path()).filePath(QStringLiteral("makara/makara.conf"));
        QVERIFY(!QFile::exists(expectedFile));

        {
            LanguageManager manager(
                {.settingsFile = AppPaths::settingsFile(), .systemLocale = QLocale(QStringLiteral("en_US"))});
            QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
            manager.setLanguage(QStringLiteral("tr"));
        }
        QVERIFY(QFile::exists(expectedFile));
        const QSettings stored(expectedFile, QSettings::IniFormat);
        QCOMPARE(stored.value(QStringLiteral("ui/language")).toString(), QStringLiteral("tr"));

        // Next start on an English system: the user's choice beats the system language (NFR-13 c).
        const LanguageManager next(
            {.settingsFile = AppPaths::settingsFile(), .systemLocale = QLocale(QStringLiteral("en_US"))});
        QCOMPARE(next.language(), QStringLiteral("tr"));
        QCOMPARE(next.effectiveLanguage(), QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));
    }

    void backToSystemFollowsSystemLocale()
    {
        const TempDataDir dir;
        LanguageManager manager({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")),
                                 .systemLocale = QLocale(QStringLiteral("de_DE"))});
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en")); // unsupported system language -> English
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));
        manager.setLanguage(QStringLiteral("system"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Home"));
        const LanguageManager next({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")),
                                    .systemLocale = QLocale(QStringLiteral("tr_TR"))});
        QCOMPARE(next.language(), QStringLiteral("system"));
        QCOMPARE(next.effectiveLanguage(), QStringLiteral("tr"));
    }

    void unsupportedSessionOverrideIsIgnored()
    {
        const TempDataDir dir;
        LanguageManager manager({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")),
                                 .systemLocale = QLocale(QStringLiteral("tr_TR"))});
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("unsupported language override")));
        manager.setSessionOverride(QStringLiteral("de"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
    }

    // NFR-13 f: English singular/plural, Turkish one form; the number is always substituted.
    void pluralFormsOfEveryNumerusId_data()
    {
        QTest::addColumn<QString>("id");
        const QStringList ids = numerusIdsIn(QStringLiteral(MAKARA_EN_TS));
        QVERIFY(ids.size() >= 5);
        QCOMPARE(numerusIdsIn(QStringLiteral(MAKARA_TR_TS)), ids);
        for (const QString &id : ids) {
            QTest::newRow(qPrintable(id)) << id;
        }
    }

    void pluralFormsOfEveryNumerusId()
    {
        QFETCH(QString, id);
        const QByteArray key = id.toUtf8();
        const TempDataDir dir;
        LanguageManager manager({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf"))});

        manager.setLanguage(QStringLiteral("en"));
        const QString one = qtTrId(key.constData(), 1);
        const QString two = qtTrId(key.constData(), 2);
        QVERIFY2(one != two, qPrintable(one));
        for (int n : {0, 1, 2, 5, 21, 1000}) {
            const QString text = qtTrId(key.constData(), n);
            QVERIFY2(text.contains(QLocale().toString(n)) && !text.contains(QLatin1Char('%')) && text != id,
                     qPrintable(QStringLiteral("en n=%1: %2").arg(n).arg(text)));
            // English: only n == 1 is singular.
            QCOMPARE(text == QString(one).replace(QStringLiteral("1"), QLocale().toString(n)), n == 1);
        }

        manager.setLanguage(QStringLiteral("tr"));
        const QString trOne = qtTrId(key.constData(), 1);
        for (int n : {0, 1, 2, 5, 21, 1000}) {
            const QString text = qtTrId(key.constData(), n);
            QVERIFY2(text.contains(QLocale().toString(n)) && !text.contains(QLatin1Char('%')) && text != id,
                     qPrintable(QStringLiteral("tr n=%1: %2").arg(n).arg(text)));
            // Turkish has a single form: only the number differs.
            QCOMPARE(text, QString(trOne).replace(QStringLiteral("1"), QLocale().toString(n)));
        }
        QVERIFY2(trOne != one, qPrintable(trOne)); // really the Turkish catalog
    }

    void turkishPluralExamplesFromProduct()
    {
        const TempDataDir dir;
        LanguageManager manager({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf"))});
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("ep_count", 1), QStringLiteral("1 bölüm"));
        QCOMPARE(qtTrId("ep_count", 3), QStringLiteral("3 bölüm"));
        QCOMPARE(qtTrId("ep_count", 0), QStringLiteral("0 bölüm"));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(qtTrId("ep_count", 0), QStringLiteral("0 episodes"));
        QCOMPARE(qtTrId("ep_count", 1), QStringLiteral("1 episode"));
        QCOMPARE(qtTrId("ep_count", 3), QStringLiteral("3 episodes"));
        QCOMPARE(qtTrId("movie_count", 1), QStringLiteral("1 movie"));
        QCOMPARE(qtTrId("movie_count", 1234), QStringLiteral("1,234 movies")); // group separator (NFR-13)
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("movie_count", 1), QStringLiteral("1 film"));
        QCOMPARE(qtTrId("movie_count", 1234), QStringLiteral("1.234 film"));
    }

    // A Turkish catalog that cannot be loaded at all must not leave IDs on screen: English is shown.
    void missingTurkishCatalogFallsBackToEnglish()
    {
        QTemporaryDir qmDir;
        QVERIFY(QFile::copy(QStringLiteral(MAKARA_TEST_I18N_DIR "/makara_en.qm"),
                            qmDir.filePath(QStringLiteral("makara_en.qm"))));
        const TempDataDir dir;
        LanguageManager manager(
            {.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")), .translationsDir = qmDir.path()});
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("cannot load .*makara_tr\\.qm")));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Home"));
        QCOMPARE(qtTrId("test_en_only"), QStringLiteral("English only"));
    }
};

QTEST_GUILESS_MAIN(TestI18nAcceptance)
#include "tst_i18n_acceptance.moc"
