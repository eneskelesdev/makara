// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: the fake_services demo executable starts, prints its base URLs and serves the fake TMDB API and images
// (the CLAUDE.md "Sahte TMDB/OpenSubtitles ile dene" command, with a free port instead of 8099).
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestFakeServices : public QObject
{
    Q_OBJECT

private:
    QProcess m_process;
    QUrl m_apiBase;
    QUrl m_imageBase;
    QUrl m_subtitlesBase;

    QByteArray fetch(const QUrl &url, int *status)
    {
        QNetworkAccessManager network;
        std::unique_ptr<QNetworkReply> reply(network.get(QNetworkRequest(url)));
        if (!QTest::qWaitFor([&reply] { return reply->isFinished(); }, 10'000)) {
            *status = -1;
            return {};
        }
        *status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        return reply->readAll();
    }

private slots:
    void initTestCase()
    {
        m_process.setProgram(QStringLiteral(MAKARA_FAKE_SERVICES));
        m_process.setArguments({u"--port"_s, u"0"_s});
        m_process.start();
        QVERIFY2(m_process.waitForStarted(5000), qPrintable(m_process.errorString()));
        QByteArray output;
        QVERIFY(QTest::qWaitFor(
            [&] {
                output += m_process.readAllStandardOutput();
                return output.contains("MAKARA_TMDB_IMAGE_BASE_URL=") && output.endsWith('\n');
            },
            10'000));
        const QString text = QString::fromUtf8(output);
        const auto api = QRegularExpression(u"MAKARA_TMDB_BASE_URL=(\\S+)"_s).match(text);
        const auto image = QRegularExpression(u"MAKARA_TMDB_IMAGE_BASE_URL=(\\S+)"_s).match(text);
        QVERIFY2(api.hasMatch() && image.hasMatch(), qPrintable(text));
        m_apiBase = QUrl(api.captured(1));
        m_imageBase = QUrl(image.captured(1));
        const auto subtitles = QRegularExpression(u"MAKARA_OPENSUBTITLES_BASE_URL=(\\S+)"_s).match(text);
        QVERIFY(subtitles.hasMatch());
        m_subtitlesBase = QUrl(subtitles.captured(1));
        QVERIFY(m_apiBase.path().endsWith(u"/tmdb/3"_s));
        QVERIFY(m_imageBase.path().endsWith(u"/tmdb-img/"_s));
    }

    void cleanupTestCase()
    {
        m_process.terminate();
        if (!m_process.waitForFinished(5000)) {
            m_process.kill();
            m_process.waitForFinished(5000);
        }
    }

    void servesApiWithTestKey()
    {
        QUrl url(m_apiBase.toString() + u"/search/movie"_s);
        url.setQuery(u"api_key=test-key-0000&query=Inception&language=tr-TR"_s);
        int status = 0;
        const QByteArray body = fetch(url, &status);
        QCOMPARE(status, 200);
        QVERIFY(body.contains("27205"));
        QVERIFY(QString::fromUtf8(body).contains(u"Başlangıç"_s));
    }

    void rejectsMissingKey()
    {
        int status = 0;
        (void)fetch(QUrl(m_apiBase.toString() + u"/authentication"_s), &status);
        QCOMPARE(status, 401);
    }

    void servesOpenSubtitles()
    {
        int status = 0;
        (void)fetch(QUrl(m_subtitlesBase.toString() + u"/subtitles?tmdb_id=27205"_s), &status);
        QCOMPARE(status, 403); // no Api-Key
    }

    void servesImages()
    {
        int status = 0;
        const QByteArray body = fetch(QUrl(m_imageBase.toString() + u"w500/inception_poster_tr.jpg"_s), &status);
        QCOMPARE(status, 200);
        QVERIFY(body.startsWith("\x89PNG"));
    }

    void rejectsBadArguments()
    {
        QProcess bad;
        bad.start(QStringLiteral(MAKARA_FAKE_SERVICES), {u"--tmdb-mode"_s, u"Nonsense"_s, u"--port"_s, u"0"_s});
        QVERIFY(bad.waitForFinished(5000));
        QCOMPARE(bad.exitCode(), 2);
    }
};

QTEST_GUILESS_MAIN(TestFakeServices)
#include "tst_fake_services.moc"
