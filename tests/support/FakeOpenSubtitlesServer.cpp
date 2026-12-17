// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeOpenSubtitlesServer.h"

#include <QDir>
#include <QFile>
#include <QHttpHeaders>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTcpServer>

#include <algorithm>
#include <utility>

#ifndef MAKARA_OPENSUBTITLES_FIXTURES_DIR
#error "MAKARA_OPENSUBTITLES_FIXTURES_DIR must be defined by the build (tests/CMakeLists.txt)"
#endif

using namespace Qt::StringLiterals;

namespace {

const QString kApiPrefix = u"/api/v1"_s;
const QString kFilesPrefix = u"/files/"_s;

QByteArray compact(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

} // namespace

FakeOpenSubtitlesServer::FakeOpenSubtitlesServer(QString fixturesDir, QObject *parent)
    : QObject(parent)
    , m_fixturesDir(std::move(fixturesDir))
    , m_subtitle(fixture(u"subtitle.srt"_s))
{
    m_clock.start();
    m_server.setMissingHandler(this, [this](const QHttpServerRequest &request, QHttpServerResponder &responder) {
        handle(request, responder);
    });
}

FakeOpenSubtitlesServer::~FakeOpenSubtitlesServer()
{
    m_unanswered.clear();
}

QString FakeOpenSubtitlesServer::defaultFixturesDir()
{
    return QStringLiteral(MAKARA_OPENSUBTITLES_FIXTURES_DIR);
}

bool FakeOpenSubtitlesServer::listen(quint16 port, const QHostAddress &address)
{
    auto tcp = std::make_unique<QTcpServer>();
    if (!tcp->listen(address, port)) {
        qWarning("FakeOpenSubtitlesServer: cannot listen on port %u: %s", port, qPrintable(tcp->errorString()));
        return false;
    }
    m_port = tcp->serverPort();
    if (!m_server.bind(tcp.get())) {
        qWarning("FakeOpenSubtitlesServer: bind failed");
        return false;
    }
    [[maybe_unused]] QTcpServer *owned = tcp.release(); // owned by m_server now
    return true;
}

QUrl FakeOpenSubtitlesServer::apiBaseUrl() const
{
    return QUrl(u"http://127.0.0.1:%1%2"_s.arg(m_port).arg(kApiPrefix));
}

qsizetype FakeOpenSubtitlesServer::requestCount(const QString &pathSuffix) const
{
    return std::ranges::count_if(m_requests,
                                 [&pathSuffix](const RecordedRequest &r) { return r.path.endsWith(pathSuffix); });
}

QByteArray FakeOpenSubtitlesServer::fixture(const QString &name) const
{
    QFile file(QDir(m_fixturesDir).filePath(name));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("FakeOpenSubtitlesServer: cannot read %s", qPrintable(file.fileName()));
        return {};
    }
    return file.readAll();
}

void FakeOpenSubtitlesServer::respond(QHttpServerResponder &responder, int status, const QByteArray &body,
                                      const QByteArray &contentType)
{
    QHttpHeaders headers;
    headers.append(QHttpHeaders::WellKnownHeader::ContentType, contentType);
    responder.write(body, headers, static_cast<QHttpServerResponder::StatusCode>(status));
}

void FakeOpenSubtitlesServer::handle(const QHttpServerRequest &request, QHttpServerResponder &responder)
{
    RecordedRequest recorded;
    recorded.method = request.method() == QHttpServerRequest::Method::Post ? "POST" : "GET";
    recorded.path = request.url().path();
    recorded.rawQuery = request.url().query(QUrl::FullyEncoded);
    recorded.query = request.query();
    recorded.body = request.body();
    recorded.receivedMs = m_clock.elapsed();
    for (const auto &[name, value] : request.headers().toListOfPairs()) {
        recorded.headers.insert(name.toLower(), value);
    }
    m_requests.append(recorded);

    if (m_mode == Mode::Timeout) {
        m_unanswered.append(std::make_shared<QHttpServerResponder>(std::move(responder)));
    } else if (recorded.path.startsWith(kFilesPrefix)) {
        respond(responder, 200, m_subtitle, "application/x-subrip");
    } else if (recorded.path.startsWith(kApiPrefix + u'/')) {
        handleApi(recorded, responder);
    } else {
        respond(responder, 404, "{}");
    }
}

void FakeOpenSubtitlesServer::handleApi(const RecordedRequest &request, QHttpServerResponder &responder)
{
    static const QRegularExpression userAgent(u"^\\S+ v\\d"_s);
    if (m_mode == Mode::BadApiKey || request.headers.value("api-key").isEmpty() ||
        !userAgent.match(QString::fromLatin1(request.headers.value("user-agent"))).hasMatch()) {
        respond(responder, 403, fixture(u"bad_api_key.json"_s));
        return;
    }
    const QString endpoint = request.path.mid(kApiPrefix.size());
    if (endpoint == u"/login"_s && request.method == "POST") {
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        const bool refused = m_mode == Mode::BadCredentials || body.value(u"username"_s).toString().isEmpty() ||
                             body.value(u"password"_s).toString().isEmpty();
        respond(responder, refused ? 401 : 200, fixture(refused ? u"login_bad_credentials.json"_s : u"login.json"_s));
        return;
    }
    if (endpoint == u"/subtitles"_s) {
        search(request, responder);
        return;
    }
    const QString token = QJsonDocument::fromJson(fixture(u"login.json"_s)).object().value(u"token"_s).toString();
    if (request.headers.value("authorization") != "Bearer " + token.toLatin1()) {
        respond(responder, 401, fixture(u"invalid_token.json"_s));
        return;
    }
    if (endpoint == u"/infos/user"_s) {
        QJsonObject answer = QJsonDocument::fromJson(fixture(u"user_info.json"_s)).object();
        QJsonObject data = answer.value(u"data"_s).toObject();
        data.insert(u"remaining_downloads"_s, m_mode == Mode::QuotaExceeded ? 0 : m_remaining);
        answer.insert(u"data"_s, data);
        respond(responder, 200, compact(answer));
        return;
    }
    if (endpoint == u"/download"_s && request.method == "POST") {
        download(request, responder);
        return;
    }
    respond(responder, 404, "{}");
}

void FakeOpenSubtitlesServer::search(const RecordedRequest &request, QHttpServerResponder &responder)
{
    if (!m_searchRedirect.isEmpty()) {
        QHttpHeaders headers;
        headers.append(QHttpHeaders::WellKnownHeader::Location, std::exchange(m_searchRedirect, {}).toEncoded());
        responder.write(QByteArray(), headers, QHttpServerResponder::StatusCode::MovedPermanently);
        return;
    }
    if (m_mode == Mode::Empty) {
        respond(responder, 200, fixture(u"search_empty.json"_s));
        return;
    }
    const bool episode = request.query.hasQueryItem(u"season_number"_s);
    const bool withHash = request.query.hasQueryItem(u"moviehash"_s);
    const QStringList languages =
        request.query.queryItemValue(u"languages"_s, QUrl::FullyDecoded).split(u',', Qt::SkipEmptyParts);
    QJsonObject answer =
        QJsonDocument::fromJson(fixture(episode ? u"search_episode.json"_s : u"search_movie.json"_s)).object();
    QJsonArray data;
    for (const QJsonValue &value : answer.value(u"data"_s).toArray()) {
        QJsonObject entry = value.toObject();
        QJsonObject attributes = entry.value(u"attributes"_s).toObject();
        if (!languages.isEmpty() && !languages.contains(attributes.value(u"language"_s).toString())) {
            continue;
        }
        if (!withHash) {
            attributes.insert(u"moviehash_match"_s, false);
            entry.insert(u"attributes"_s, attributes);
        }
        data.append(entry);
    }
    answer.insert(u"data"_s, data);
    answer.insert(u"total_count"_s, data.size());
    respond(responder, 200, compact(answer));
}

void FakeOpenSubtitlesServer::download(const RecordedRequest &request, QHttpServerResponder &responder)
{
    if (m_mode == Mode::QuotaExceeded || m_remaining <= 0) {
        respond(responder, 406, fixture(u"download_quota.json"_s));
        return;
    }
    const qint64 fileId = QJsonDocument::fromJson(request.body).object().value(u"file_id"_s).toInteger();
    if (fileId <= 0) {
        respond(responder, 406, fixture(u"invalid_file_id.json"_s));
        return;
    }
    --m_remaining;
    const QString name = u"%1.srt"_s.arg(fileId);
    QJsonObject answer = QJsonDocument::fromJson(fixture(u"download.json"_s)).object();
    answer.insert(u"link"_s, m_downloadLink.isEmpty() ? u"http://127.0.0.1:%1%2%3"_s.arg(m_port).arg(kFilesPrefix, name)
                                                      : m_downloadLink);
    answer.insert(u"file_name"_s, name);
    answer.insert(u"remaining"_s, m_remaining);
    respond(responder, 200, compact(answer));
}
