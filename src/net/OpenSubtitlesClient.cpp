// SPDX-License-Identifier: GPL-3.0-or-later
#include "OpenSubtitlesClient.h"

#include "AppInfo.h"
#include "HttpClient.h"
#include "NetLog.h"
#include "RateLimiter.h"
#include "Redact.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPromise>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

using Kind = OpenSubtitlesError::Kind;

template <typename T>
using Result = OpenSubtitlesClient::Result<T>;

QUrl withTrailingSlash(QUrl url)
{
    if (!url.path().endsWith(u'/')) {
        url.setPath(url.path() + u'/');
    }
    return url;
}

template <typename T>
QFuture<T> readyFuture(T value)
{
    QPromise<T> promise;
    promise.start();
    promise.addResult(std::move(value));
    promise.finish();
    return promise.future();
}

bool isHostOf(const QString &host, const QString &domain)
{
    return host.compare(domain, Qt::CaseInsensitive) == 0 || host.endsWith(u'.' + domain, Qt::CaseInsensitive);
}

OpenSubtitlesError failure(Kind kind, ErrorCode code, const QString &detail)
{
    return OpenSubtitlesError{
        .kind = kind, .error = Error{.code = code, .detail = u"OpenSubtitles: "_s + detail}, .resetAt = {}};
}

OpenSubtitlesError unexpectedAnswer(const QString &what)
{
    OpenSubtitlesError error = failure(Kind::Service, ErrorCode::ParseError, what);
    qCWarning(lcNet).noquote() << error.error.detail;
    return error;
}

std::optional<int> intValue(const QJsonObject &object, const QString &name)
{
    const QJsonValue value = object.value(name);
    return value.isDouble() ? std::optional<int>(value.toInt()) : std::nullopt;
}

// "2026-12-17T00:00:00.000Z"
std::optional<QDateTime> resetTime(const QJsonObject &object)
{
    const QDateTime at = QDateTime::fromString(object.value(u"reset_time_utc"_s).toString(), Qt::ISODateWithMs);
    return at.isValid() ? std::optional<QDateTime>(at.toUTC()) : std::nullopt;
}

enum class Call { Login, SignedIn };

// An answer with an error status, or one that is not a JSON object. The service's own message is not put into the
// detail: it may name the user.
std::expected<QJsonObject, OpenSubtitlesError> readAnswer(const HttpClient::Result &result, Call call)
{
    if (!result) {
        return std::unexpected(OpenSubtitlesError{.kind = Kind::Service, .error = result.error(), .resetAt = {}});
    }
    const QJsonDocument document = QJsonDocument::fromJson(result->body);
    const QJsonObject object = document.object();
    const int status = result->status;
    if (status >= 200 && status < 300) {
        if (!document.isObject()) {
            return std::unexpected(unexpectedAnswer(u"the answer is not a JSON object"_s));
        }
        return object;
    }

    const QString message = object.value(u"message"_s).toString();
    const QString detail = u"HTTP %1"_s.arg(status);
    const auto mentions = [&message](QLatin1StringView text) { return message.contains(text, Qt::CaseInsensitive); };
    if (status == 403 ||
        (status == 401 && (mentions("api key"_L1) || mentions("api-key"_L1) || mentions("consume"_L1)))) {
        return std::unexpected(failure(Kind::InvalidApiKey, ErrorCode::Unauthorized, detail));
    }
    if (call == Call::Login && (status == 401 || (status == 400 && mentions("username"_L1)))) {
        return std::unexpected(failure(Kind::InvalidCredentials, ErrorCode::Unauthorized, detail));
    }
    if (status == 401) {
        return std::unexpected(failure(Kind::NotSignedIn, ErrorCode::Unauthorized, detail));
    }
    // 406 is also the answer to an unknown file_id: only the quota answer has the counters.
    if (status == 406 && (object.contains(u"remaining"_s) || object.contains(u"reset_time_utc"_s))) {
        OpenSubtitlesError error = failure(Kind::QuotaExceeded, ErrorCode::RateLimited, detail);
        error.resetAt = resetTime(object);
        return std::unexpected(std::move(error));
    }
    return std::unexpected(failure(Kind::Service, HttpClient::classifyStatus(status), detail));
}

QList<OpenSubtitlesResult> parseResults(const QJsonArray &data)
{
    QList<OpenSubtitlesResult> results;
    for (const QJsonValue &entry : data) {
        const QJsonObject attributes = entry.toObject().value(u"attributes"_s).toObject();
        // One row per file: a subtitle for a film on several discs has several.
        for (const QJsonValue &fileValue : attributes.value(u"files"_s).toArray()) {
            const QJsonObject file = fileValue.toObject();
            OpenSubtitlesResult result;
            result.fileId = file.value(u"file_id"_s).toInteger();
            if (result.fileId <= 0) {
                continue;
            }
            result.fileName = file.value(u"file_name"_s).toString();
            result.language = attributes.value(u"language"_s).toString();
            result.release = attributes.value(u"release"_s).toString();
            result.downloadCount = attributes.value(u"download_count"_s).toInt();
            result.hashMatch = attributes.value(u"moviehash_match"_s).toBool();
            results.append(result);
        }
    }
    return results;
}

// The service redirects to its canonical form (names sorted, everything in lower case, '+' for a space): send that.
QString canonicalQuery(const QMap<QString, QString> &items)
{
    QByteArray query;
    for (const auto &[name, value] : items.asKeyValueRange()) {
        if (!query.isEmpty()) {
            query += '&';
        }
        query += name.toLatin1() + '=' + QUrl::toPercentEncoding(value.toLower(), " ,").replace(' ', '+');
    }
    return QString::fromLatin1(query);
}

} // namespace

OpenSubtitlesClient::OpenSubtitlesClient(HttpClient &http, const QUrl &apiBase, QObject *parent,
                                         std::chrono::milliseconds rateWindow)
    : QObject(parent)
    , m_http(http)
    , m_apiBase(withTrailingSlash(apiBase))
    , m_limiter(new RateLimiter(1, rateWindow, this))
{}

OpenSubtitlesClient::~OpenSubtitlesClient() = default;

QUrl OpenSubtitlesClient::productionBase()
{
    return QUrl(u"https://api.opensubtitles.com/api/v1"_s);
}

QUrl OpenSubtitlesClient::baseFromEnvironment()
{
    const QString value = qEnvironmentVariable("MAKARA_OPENSUBTITLES_BASE_URL").trimmed();
    if (value.isEmpty()) {
        return productionBase();
    }
    const QUrl url(value, QUrl::StrictMode);
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        qCWarning(lcNet) << "MAKARA_OPENSUBTITLES_BASE_URL is not a valid URL; using the default";
        return productionBase();
    }
    qCInfo(lcNet).noquote() << "MAKARA_OPENSUBTITLES_BASE_URL ->" << redactUrl(url);
    return url;
}

QUrl OpenSubtitlesClient::sessionBase(const QUrl &current, const QString &host)
{
    const QString domain = u"opensubtitles.com"_s;
    if (!isHostOf(current.host(), domain)) {
        return current;
    }
    QUrl url = current;
    url.setHost(host, QUrl::StrictMode);
    return url.isValid() && isHostOf(url.host(), domain) ? url : current;
}

HttpRequest OpenSubtitlesClient::requestFor(const Session &session, const QString &path)
{
    HttpRequest request;
    request.url = session.base.resolved(QUrl(path));
    request.headers = {
        {"Api-Key", session.apiKey.toUtf8()},
        {"Accept", "application/json"},
        {"User-Agent", "Makara v" + QByteArray(AppInfo::kVersion.data(), AppInfo::kVersion.size())},
    };
    request.secrets = {session.apiKey};
    if (!session.token.isEmpty()) {
        request.headers.append({"Authorization", "Bearer " + session.token.toUtf8()});
        request.secrets.append(session.token);
    }
    request.errorStatusIsResponse = true;
    return request;
}

void OpenSubtitlesClient::signOut()
{
    ++m_loginNumber; // a login that is still running does not sign in again
    m_session = {};
}

QFuture<Result<OpenSubtitlesAccount>> OpenSubtitlesClient::login(const OpenSubtitlesCredentials &credentials)
{
    using Answer = Result<OpenSubtitlesAccount>;
    const quint64 number = ++m_loginNumber;
    Session session{.base = m_apiBase, .apiKey = credentials.apiKey.trimmed(), .token = {}};
    if (session.apiKey.isEmpty()) {
        return readyFuture<Answer>(
            std::unexpected(failure(Kind::InvalidApiKey, ErrorCode::Unauthorized, u"no API key, not sent"_s)));
    }
    if (credentials.username.isEmpty() || credentials.password.isEmpty()) {
        return readyFuture<Answer>(std::unexpected(
            failure(Kind::InvalidCredentials, ErrorCode::Unauthorized, u"no user name or password, not sent"_s)));
    }
    HttpRequest request = requestFor(session, u"login"_s);
    request.jsonBody =
        QJsonDocument(QJsonObject{{u"username"_s, credentials.username}, {u"password"_s, credentials.password}})
            .toJson(QJsonDocument::Compact);
    request.secrets.append({credentials.username, credentials.password});
    return m_http.send(std::move(request), m_limiter)
        .then(this,
              [this, session, number](const HttpClient::Result &result) mutable -> QFuture<Answer> {
                  const auto answer = readAnswer(result, Call::Login);
                  if (!answer) {
                      return readyFuture<Answer>(std::unexpected(answer.error()));
                  }
                  session.token = answer->value(u"token"_s).toString();
                  if (session.token.isEmpty()) {
                      return readyFuture<Answer>(std::unexpected(unexpectedAnswer(u"login without a token"_s)));
                  }
                  session.base = sessionBase(session.base, answer->value(u"base_url"_s).toString());
                  OpenSubtitlesAccount account;
                  account.allowedDownloads =
                      intValue(answer->value(u"user"_s).toObject(), u"allowed_downloads"_s).value_or(0);
                  return finishLogin(session, number, account);
              })
        .unwrap();
}

QFuture<Result<OpenSubtitlesAccount>> OpenSubtitlesClient::finishLogin(const Session &session, quint64 number,
                                                                       OpenSubtitlesAccount account)
{
    return m_http.send(requestFor(session, u"infos/user"_s), m_limiter)
        .then(
            this,
            [this, session, number, account](const HttpClient::Result &result) mutable -> Result<OpenSubtitlesAccount> {
                // The login itself has succeeded: without this answer only the remaining count is unknown.
                if (const auto answer = readAnswer(result, Call::SignedIn)) {
                    const QJsonObject data = answer->value(u"data"_s).toObject();
                    account.allowedDownloads =
                        intValue(data, u"allowed_downloads"_s).value_or(account.allowedDownloads);
                    account.remainingDownloads = intValue(data, u"remaining_downloads"_s);
                }
                if (number == m_loginNumber) {
                    m_session = session;
                }
                return account;
            });
}

QFuture<Result<QList<OpenSubtitlesResult>>> OpenSubtitlesClient::search(const OpenSubtitlesQuery &query,
                                                                        const QStringList &languages)
{
    using Answer = Result<QList<OpenSubtitlesResult>>;
    if (!isSignedIn()) {
        return readyFuture<Answer>(
            std::unexpected(failure(Kind::NotSignedIn, ErrorCode::Unauthorized, u"search without login"_s)));
    }
    QMap<QString, QString> items; // sorted by name
    const auto add = [&items](const QString &name, std::optional<int> value) {
        if (value) {
            items.insert(name, QString::number(*value));
        }
    };
    add(u"tmdb_id"_s, query.tmdbId);
    add(u"parent_tmdb_id"_s, query.parentTmdbId);
    add(u"season_number"_s, query.season);
    add(u"episode_number"_s, query.episode);
    if (!query.movieHash.isEmpty()) {
        items.insert(u"moviehash"_s, query.movieHash);
    }
    if (const QString text = query.text.simplified(); !text.isEmpty()) {
        items.insert(u"query"_s, text);
    }
    if (items.isEmpty()) {
        return readyFuture<Answer>(
            std::unexpected(failure(Kind::Service, ErrorCode::InvalidArgument, u"nothing to search for"_s)));
    }
    if (!languages.isEmpty()) {
        QStringList sorted = languages;
        sorted.sort();
        items.insert(u"languages"_s, sorted.join(u','));
    }

    HttpRequest request = requestFor(m_session, u"subtitles"_s);
    request.url.setQuery(canonicalQuery(items), QUrl::StrictMode);
    request.redirects = HttpRedirects::SameOrigin;
    return m_http.send(std::move(request), m_limiter).then(this, [](const HttpClient::Result &result) -> Answer {
        const auto answer = readAnswer(result, Call::SignedIn);
        if (!answer) {
            return std::unexpected(answer.error());
        }
        const QJsonValue data = answer->value(u"data"_s);
        if (!data.isArray()) {
            return std::unexpected(unexpectedAnswer(u"search answer without data"_s));
        }
        return parseResults(data.toArray());
    });
}

QFuture<Result<OpenSubtitlesDownload>> OpenSubtitlesClient::download(qint64 fileId)
{
    using Answer = Result<OpenSubtitlesDownload>;
    if (!isSignedIn()) {
        return readyFuture<Answer>(
            std::unexpected(failure(Kind::NotSignedIn, ErrorCode::Unauthorized, u"download without login"_s)));
    }
    HttpRequest request = requestFor(m_session, u"download"_s);
    request.jsonBody = QJsonDocument(QJsonObject{{u"file_id"_s, fileId}}).toJson(QJsonDocument::Compact);
    return m_http.send(std::move(request), m_limiter)
        .then(this,
              [this](const HttpClient::Result &result) -> QFuture<Answer> {
                  const auto answer = readAnswer(result, Call::SignedIn);
                  if (!answer) {
                      return readyFuture<Answer>(std::unexpected(answer.error()));
                  }
                  OpenSubtitlesDownload download;
                  download.fileName = answer->value(u"file_name"_s).toString();
                  download.remainingDownloads = intValue(*answer, u"remaining"_s);
                  download.resetAt = resetTime(*answer);
                  const QUrl link(answer->value(u"link"_s).toString(), QUrl::StrictMode);
                  if (link.isEmpty() && download.remainingDownloads.value_or(1) <= 0) {
                      OpenSubtitlesError error =
                          failure(Kind::QuotaExceeded, ErrorCode::RateLimited, u"no downloads left"_s);
                      error.resetAt = download.resetAt;
                      return readyFuture<Answer>(std::unexpected(std::move(error)));
                  }
                  if (!isAllowedLink(link)) {
                      return readyFuture<Answer>(
                          std::unexpected(unexpectedAnswer(u"download link missing or on another server"_s)));
                  }
                  return fetchFile(link, download);
              })
        .unwrap();
}

bool OpenSubtitlesClient::isAllowedLink(const QUrl &link) const
{
    if (!link.isValid() || link.host().isEmpty()) {
        return false;
    }
    if (link.scheme() == m_apiBase.scheme() && link.authority() == m_apiBase.authority()) {
        return true;
    }
    return link.scheme() == "https"_L1 &&
           (isHostOf(link.host(), u"opensubtitles.com"_s) || isHostOf(link.host(), u"opensubtitles.org"_s));
}

QFuture<Result<OpenSubtitlesDownload>> OpenSubtitlesClient::fetchFile(const QUrl &link, OpenSubtitlesDownload download)
{
    HttpRequest request;
    request.url = link;
    request.headers = {{"User-Agent", "Makara v" + QByteArray(AppInfo::kVersion.data(), AppInfo::kVersion.size())}};
    // Whoever has the link can fetch the file on this account.
    request.secrets = {link.path(), link.path(QUrl::FullyEncoded)};
    if (link.hasQuery()) {
        request.secrets.append({link.query(QUrl::PrettyDecoded), link.query(QUrl::FullyEncoded)});
    }
    request.redirects = HttpRedirects::SameOrigin;
    return m_http.get(std::move(request), m_limiter)
        .then(this,
              [download =
                   std::move(download)](const HttpClient::Result &result) mutable -> Result<OpenSubtitlesDownload> {
                  if (!result) {
                      return std::unexpected(
                          OpenSubtitlesError{.kind = Kind::Service, .error = result.error(), .resetAt = {}});
                  }
                  if (result->body.isEmpty()) {
                      return std::unexpected(unexpectedAnswer(u"the subtitle file is empty"_s));
                  }
                  download.data = result->body;
                  return std::move(download);
              });
}
