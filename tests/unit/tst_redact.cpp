// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: secret masking for logs and error details (US-001: at most the last 4 characters of a key).
#include "Redact.h"

#include <QtTest>

using namespace Qt::StringLiterals;

class TestRedact : public QObject
{
    Q_OBJECT

private slots:
    void redactSecretKeepsLastFour()
    {
        QCOMPARE(redactSecret(u"test-key-0000"), u"…0000"_s);
        QCOMPARE(redactSecret(u"abcdef0123456789abcdef0123456789"), u"…6789"_s);
    }

    void redactSecretShortValues()
    {
        QCOMPARE(redactSecret(u""), QString());
        QCOMPARE(redactSecret(u"abcd"), u"…"_s); // 4 chars: showing them would show the whole secret
        QCOMPARE(redactSecret(u"a"), u"…"_s);
        QCOMPARE(redactSecret(u"abcde"), u"…bcde"_s);
    }

    void redactUrlMasksApiKeyOnly()
    {
        const QUrl url(
            u"https://api.themoviedb.org/3/search/movie?api_key=test-key-0000&query=Inception&language=tr-TR"_s);
        const QString text = redactUrl(url);
        QVERIFY2(!text.contains(u"test-key-0000"_s), qPrintable(text));
        QVERIFY2(text.contains(u"api_key=…0000"_s), qPrintable(text));
        QVERIFY(text.contains(u"query=Inception"_s));
        QVERIFY(text.contains(u"language=tr-TR"_s));
        QVERIFY(text.startsWith(u"https://api.themoviedb.org/3/search/movie?"_s));
    }

    void redactUrlCustomParamsAndUserInfo()
    {
        const QUrl url(u"https://user:pw-secret@example.org/x?token=abcdefgh&api_key=zzzzzzzz"_s);
        const QString text = redactUrl(url, {u"token"_s});
        QVERIFY(!text.contains(u"pw-secret"_s));
        QVERIFY(!text.contains(u"abcdefgh"_s));
        QVERIFY(text.contains(u"token=…efgh"_s));
        QVERIFY(text.contains(u"api_key=zzzzzzzz"_s)); // not in the list
    }

    void redactUrlWithoutQuery()
    {
        QCOMPARE(redactUrl(QUrl(u"https://image.tmdb.org/t/p/w500/a.jpg"_s)),
                 u"https://image.tmdb.org/t/p/w500/a.jpg"_s);
    }

    void scrubSecretsReplacesEveryOccurrence()
    {
        const QString text =
            scrubSecrets(u"Error transferring http://h/x?api_key=test-key-0000 - key test-key-0000 rejected"_s,
                         {u"test-key-0000"_s});
        QVERIFY(!text.contains(u"test-key-0000"_s));
        QCOMPARE(text.count(u"…0000"_s), 2);
    }

    void scrubSecretsPercentEncoded()
    {
        const QString secret = u"k+y/s=cret9876"_s;
        const QString text = scrubSecrets(u"url ?a=k%2By%2Fs%3Dcret9876 end"_s, {secret});
        QCOMPARE(text, u"url ?a=\u20269876 end"_s);
    }

    void scrubSecretsIgnoresEmpty() { QCOMPARE(scrubSecrets(u"nothing here"_s, {QString()}), u"nothing here"_s); }
};

QTEST_GUILESS_MAIN(TestRedact)
#include "tst_redact.moc"
