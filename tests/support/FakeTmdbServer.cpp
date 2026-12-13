// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeTmdbServer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHttpHeaders>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTimer>

#include <memory>
#include <utility>

#ifndef MAKARA_TMDB_FIXTURES_DIR
#error "MAKARA_TMDB_FIXTURES_DIR must be defined by the build (tests/CMakeLists.txt)"
#endif

using namespace Qt::StringLiterals;

namespace {

const QString kApiPrefix = u"/tmdb/3"_s;
const QString kImagePrefix = u"/tmdb-img/"_s;

QByteArray tmdbStatus(int statusCode, const char *message)
{
    return QJsonDocument(QJsonObject{{u"success"_s, false},
                                     {u"status_code"_s, statusCode},
                                     {u"status_message"_s, QString::fromLatin1(message)}})
        .toJson(QJsonDocument::Compact);
}

QByteArray emptySearchPage()
{
    return QJsonDocument(
               QJsonObject{
                   {u"page"_s, 1}, {u"results"_s, QJsonArray{}}, {u"total_pages"_s, 0}, {u"total_results"_s, 0}})
        .toJson(QJsonDocument::Compact);
}

QString requestKey(const QHttpServerRequest &request)
{
    QString apiKey = request.query().queryItemValue(u"api_key"_s, QUrl::FullyDecoded);
    if (!apiKey.isEmpty()) {
        return apiKey;
    }
    const QByteArray authorization = request.value("Authorization");
    if (authorization.startsWith("Bearer ")) {
        return QString::fromLatin1(authorization.mid(7)).trimmed();
    }
    return {};
}

} // namespace

FakeTmdbServer::FakeTmdbServer(QString fixturesDir, QObject *parent)
    : QObject(parent)
    , m_fixturesDir(std::move(fixturesDir))
{
    m_clock.start();
    m_server.setMissingHandler(this, [this](const QHttpServerRequest &request, QHttpServerResponder &responder) {
        handle(request, responder);
    });
}

FakeTmdbServer::~FakeTmdbServer()
{
    m_pending.clear();
}

QString FakeTmdbServer::defaultFixturesDir()
{
    return QStringLiteral(MAKARA_TMDB_FIXTURES_DIR);
}

QString FakeTmdbServer::normalizeQueryText(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text.toLower()) {
        out.append(c.isLetterOrNumber() ? c : u' ');
    }
    return out.simplified();
}

bool FakeTmdbServer::listen(quint16 port, const QHostAddress &address)
{
    if (!loadRoutes()) {
        return false;
    }
    auto tcp = std::make_unique<QTcpServer>();
    if (!tcp->listen(address, port)) {
        qWarning("FakeTmdbServer: cannot listen on port %u: %s", port, qPrintable(tcp->errorString()));
        return false;
    }
    m_port = tcp->serverPort();
    if (!m_server.bind(tcp.get())) {
        qWarning("FakeTmdbServer: bind failed");
        return false;
    }
    [[maybe_unused]] QTcpServer *owned = tcp.release(); // owned by m_server now
    return true;
}

QUrl FakeTmdbServer::rootUrl() const
{
    return QUrl(u"http://127.0.0.1:%1/"_s.arg(m_port));
}

QUrl FakeTmdbServer::apiBaseUrl() const
{
    return QUrl(u"http://127.0.0.1:%1%2"_s.arg(m_port).arg(kApiPrefix));
}

QUrl FakeTmdbServer::imageBaseUrl() const
{
    return QUrl(u"http://127.0.0.1:%1%2"_s.arg(m_port).arg(kImagePrefix));
}

void FakeTmdbServer::setMode(Mode mode)
{
    m_mode = mode;
    m_rateLimitRemaining = mode == Mode::RateLimitOnce ? 1 : mode == Mode::RateLimitTwice ? 2 : 0;
}

qsizetype FakeTmdbServer::requestCount(const QString &pathSuffix) const
{
    return std::ranges::count_if(m_requests,
                                 [&pathSuffix](const RecordedRequest &r) { return r.path.endsWith(pathSuffix); });
}

bool FakeTmdbServer::loadRoutes()
{
    QFile file(QDir(m_fixturesDir).filePath(u"routes.json"_s));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("FakeTmdbServer: cannot read %s", qPrintable(file.fileName()));
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    m_routes.clear();
    for (const auto &value : document.object().value(u"routes"_s).toArray()) {
        const QJsonObject object = value.toObject();
        Route route{
            .path = object.value(u"path"_s).toString(), .query = {}, .file = object.value(u"file"_s).toString()};
        const QJsonObject query = object.value(u"query"_s).toObject();
        for (auto it = query.begin(); it != query.end(); ++it) {
            route.query.append({it.key(), it.value().toString()});
        }
        m_routes.append(route);
    }
    if (m_routes.isEmpty()) {
        qWarning("FakeTmdbServer: no routes in %s", qPrintable(file.fileName()));
        return false;
    }
    return true;
}

const FakeTmdbServer::Route *FakeTmdbServer::findRoute(const QString &apiPath, const QUrlQuery &query) const
{
    const Route *best = nullptr;
    for (const Route &route : m_routes) {
        if (route.path != apiPath) {
            continue;
        }
        bool matches = true;
        for (const auto &[name, expected] : route.query) {
            QString actual = query.queryItemValue(name, QUrl::FullyDecoded);
            if (name == u"language"_s && actual.isEmpty()) {
                actual = u"en-US"_s; // TMDB's default
            }
            const bool same =
                name == u"query"_s ? normalizeQueryText(actual) == normalizeQueryText(expected) : actual == expected;
            if (!same) {
                matches = false;
                break;
            }
        }
        if (matches && (!best || route.query.size() > best->query.size())) {
            best = &route;
        }
    }
    return best;
}

void FakeTmdbServer::handle(const QHttpServerRequest &request, QHttpServerResponder &responder)
{
    const QString path = request.url().path();
    m_requests.append(RecordedRequest{.path = path,
                                      .query = request.query(),
                                      .userAgent = request.value("User-Agent"),
                                      .authorization = request.value("Authorization"),
                                      .receivedMs = m_clock.elapsed(),
                                      .status = 0});
    const qsizetype index = m_requests.size() - 1;

    if (path == kApiPrefix || path.startsWith(kApiPrefix + u'/')) {
        handleApi(path.mid(kApiPrefix.size()), request, responder, index);
    } else if (path.startsWith(kImagePrefix)) {
        handleImage(path.mid(kImagePrefix.size()), responder, index);
    } else {
        respond(responder, index, 404, tmdbStatus(34, "The resource you requested could not be found."));
    }
}

void FakeTmdbServer::handleApi(const QString &apiPath, const QHttpServerRequest &request,
                               QHttpServerResponder &responder, qsizetype recordIndex)
{
    const QString key = requestKey(request);
    if (key.isEmpty() || m_mode == Mode::InvalidKey || (!m_expectedKey.isEmpty() && key != m_expectedKey)) {
        respond(responder, recordIndex, 401, tmdbStatus(7, "Invalid API key: You must be granted a valid key."));
        return;
    }
    if (m_rateLimitRemaining > 0) {
        --m_rateLimitRemaining;
        respond(responder, recordIndex, 429,
                tmdbStatus(25, "Your request count (#) is over the allowed limit of (40)."), "application/json",
                m_retryAfter);
        return;
    }
    if (m_mode == Mode::ServerError) {
        respond(responder, recordIndex, 500, tmdbStatus(11, "Internal error: Something went wrong, contact TMDb."));
        return;
    }

    int status = 200;
    QByteArray body;
    const bool search = apiPath.startsWith(u"/search/"_s);
    const Route *route = search && m_mode == Mode::Empty ? nullptr : findRoute(apiPath, request.query());
    if (route) {
        QFile file(QDir(m_fixturesDir).filePath(route->file));
        if (file.open(QIODevice::ReadOnly)) {
            body = file.readAll();
        } else {
            status = 500;
            body = tmdbStatus(11, "fixture file missing");
        }
    } else if (search) {
        body = emptySearchPage();
    } else {
        status = 404;
        body = tmdbStatus(34, "The resource you requested could not be found.");
    }

    if (m_mode == Mode::Slow) {
        auto pending = std::make_shared<QHttpServerResponder>(std::move(responder));
        m_pending.append(pending);
        QTimer::singleShot(m_slowDelay, this, [this, weak = std::weak_ptr(pending), recordIndex, status, body] {
            if (const auto responder = weak.lock()) {
                respond(*responder, recordIndex, status, body);
                m_pending.removeOne(responder);
            }
        });
        return;
    }
    respond(responder, recordIndex, status, body);
}

void FakeTmdbServer::handleImage(const QString &imagePath, QHttpServerResponder &responder, qsizetype recordIndex)
{
    // <size>/<file>; the size is not checked (any "w500", "original", ...).
    const QString name = QFileInfo(imagePath.section(u'/', 1)).completeBaseName();
    if (name.isEmpty()) {
        respond(responder, recordIndex, 404, {}, "text/plain");
        return;
    }
    QString fixture = u"poster.png"_s;
    if (name.contains(u"backdrop"_s)) {
        fixture = u"backdrop.png"_s;
    } else if (name.contains(u"still"_s)) {
        fixture = u"still.png"_s;
    }
    QFile file(QDir(m_fixturesDir).filePath(u"images/"_s + fixture));
    if (!file.open(QIODevice::ReadOnly)) {
        respond(responder, recordIndex, 500, {}, "text/plain");
        return;
    }
    respond(responder, recordIndex, 200, file.readAll(), "image/png");
}

void FakeTmdbServer::respond(QHttpServerResponder &responder, qsizetype recordIndex, int status, const QByteArray &body,
                             const QByteArray &contentType, std::optional<int> retryAfter)
{
    if (recordIndex >= 0 && recordIndex < m_requests.size()) {
        m_requests[recordIndex].status = status;
    }
    QHttpHeaders headers;
    headers.append(QHttpHeaders::WellKnownHeader::ContentType, contentType);
    if (retryAfter) {
        headers.append(QHttpHeaders::WellKnownHeader::RetryAfter, QByteArray::number(*retryAfter));
    }
    responder.write(body, headers, static_cast<QHttpServerResponder::StatusCode>(status));
}
