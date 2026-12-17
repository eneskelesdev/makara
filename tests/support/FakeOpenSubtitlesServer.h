// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QHttpServer>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

#include <memory>

class QHttpServerRequest;
class QHttpServerResponder;

// Fake OpenSubtitles REST API v1 on QHttpServer (ADR-004, T-037), like FakeTmdbServer. Answers come from
// tests/fixtures/opensubtitles. Not linked into the application.
//
// - Under /api/v1: POST /login, GET /infos/user, GET /subtitles, POST /download. Each needs an Api-Key and a User-Agent
//   of the form "Name v1" (else 403); /infos/user and /download also the token of login.json (else 401).
// - /subtitles answers search_episode.json for a request with season_number, else search_movie.json, reduced to the
//   asked `languages`; moviehash_match is only true in an answer to a request with a moviehash.
// - /download counts down the remaining downloads and links to /files/<file_id>.srt on this server: subtitle.srt, or
//   setSubtitle().
// - Modes: BadCredentials (/login 401), BadApiKey (403 everywhere), QuotaExceeded (/download 406), Empty (no search
//   results), Timeout (no request is ever answered).
class FakeOpenSubtitlesServer : public QObject
{
    Q_OBJECT

public:
    enum class Mode { Normal, BadCredentials, BadApiKey, QuotaExceeded, Empty, Timeout };
    Q_ENUM(Mode)

    struct RecordedRequest
    {
        QByteArray method;
        QString path;     // full path, e.g. "/api/v1/subtitles"
        QString rawQuery; // as sent
        QUrlQuery query;
        QHash<QByteArray, QByteArray> headers; // names in lower case
        QByteArray body;
        qint64 receivedMs = 0; // since the server object was created
    };

    explicit FakeOpenSubtitlesServer(QString fixturesDir = defaultFixturesDir(), QObject *parent = nullptr);
    ~FakeOpenSubtitlesServer() override;

    FakeOpenSubtitlesServer(const FakeOpenSubtitlesServer &) = delete;
    FakeOpenSubtitlesServer &operator=(const FakeOpenSubtitlesServer &) = delete;
    FakeOpenSubtitlesServer(FakeOpenSubtitlesServer &&) = delete;
    FakeOpenSubtitlesServer &operator=(FakeOpenSubtitlesServer &&) = delete;

    // Port 0 picks a free port. False (with a warning) on failure.
    bool listen(quint16 port = 0, const QHostAddress &address = QHostAddress::LocalHost);
    [[nodiscard]] QUrl apiBaseUrl() const; // http://127.0.0.1:<port>/api/v1

    void setMode(Mode mode) { m_mode = mode; }
    [[nodiscard]] Mode mode() const { return m_mode; }
    void setRemainingDownloads(int count) { m_remaining = count; }
    void setSubtitle(const QByteArray &contents) { m_subtitle = contents; }
    // The link of every /download answer instead of the one on this server.
    void setDownloadLink(const QString &link) { m_downloadLink = link; }
    // The next /subtitles request is redirected to this URL.
    void redirectNextSearch(const QUrl &target) { m_searchRedirect = target; }

    [[nodiscard]] QList<RecordedRequest> requests() const { return m_requests; }
    [[nodiscard]] qsizetype requestCount(const QString &pathSuffix) const;
    void clearRequests() { m_requests.clear(); }

    [[nodiscard]] static QString defaultFixturesDir();

private:
    void handle(const QHttpServerRequest &request, QHttpServerResponder &responder);
    void handleApi(const RecordedRequest &request, QHttpServerResponder &responder);
    void search(const RecordedRequest &request, QHttpServerResponder &responder);
    void download(const RecordedRequest &request, QHttpServerResponder &responder);
    [[nodiscard]] QByteArray fixture(const QString &name) const;
    static void respond(QHttpServerResponder &responder, int status, const QByteArray &body,
                        const QByteArray &contentType = "application/json");

    QString m_fixturesDir;
    QHttpServer m_server;
    quint16 m_port = 0;
    Mode m_mode = Mode::Normal;
    int m_remaining = 17; // as in user_info.json
    QByteArray m_subtitle;
    QString m_downloadLink;
    QUrl m_searchRedirect;
    QList<RecordedRequest> m_requests;
    QElapsedTimer m_clock;
    // Timeout mode: held until the destructor (a responder must not outlive the server's sockets).
    QList<std::shared_ptr<QHttpServerResponder>> m_unanswered;
};
