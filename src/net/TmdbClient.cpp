// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbClient.h"

#include "HttpClient.h"
#include "NetLog.h"
#include "RateLimiter.h"
#include "Redact.h"
#include "TmdbJson.h"

#include <QPromise>

#include <chrono>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

QUrl withTrailingSlash(QUrl url)
{
    if (!url.path().endsWith(u'/')) {
        url.setPath(url.path() + u'/');
    }
    return url;
}

QUrl urlFromEnvironment(const char *name, const QUrl &fallback)
{
    const QString value = qEnvironmentVariable(name).trimmed();
    if (value.isEmpty()) {
        return fallback;
    }
    QUrl url(value, QUrl::StrictMode);
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        qCWarning(lcNet) << name << "is not a valid URL; using" << fallback.toString();
        return fallback;
    }
    qCInfo(lcNet).noquote() << name << "->" << redactUrl(url);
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

// Every byte outside the unreserved set is percent-encoded, so '+' goes as %2B (servers read a bare '+' as a space),
// '%' as %25 and '&', '#', '=' cannot end the value. The encoded string is never decoded and rebuilt.
QString encodedQuery(const QList<std::pair<QString, QString>> &items)
{
    QByteArray query;
    for (const auto &[name, value] : items) {
        if (!query.isEmpty()) {
            query += '&';
        }
        query += QUrl::toPercentEncoding(name) + '=' + QUrl::toPercentEncoding(value);
    }
    return QString::fromLatin1(query);
}

QString yearText(std::optional<int> year)
{
    return year && *year > 0 ? QString::number(*year) : QString();
}

} // namespace

TmdbClient::Endpoints TmdbClient::Endpoints::production()
{
    return Endpoints{.apiBase = QUrl(u"https://api.themoviedb.org/3"_s),
                     .imageBase = QUrl(u"https://image.tmdb.org/t/p/"_s)};
}

TmdbClient::Endpoints TmdbClient::Endpoints::fromEnvironment()
{
    const Endpoints defaults = production();
    return Endpoints{.apiBase = urlFromEnvironment("MAKARA_TMDB_BASE_URL", defaults.apiBase),
                     .imageBase = urlFromEnvironment("MAKARA_TMDB_IMAGE_BASE_URL", defaults.imageBase)};
}

TmdbClient::TmdbClient(HttpClient &http, Endpoints endpoints, QObject *parent, int maxRequestsPerSecond)
    : QObject(parent)
    , m_http(http)
    , m_endpoints(std::move(endpoints))
    , m_limiter(new RateLimiter(maxRequestsPerSecond, 1000ms, this))
{
    m_endpoints.apiBase = withTrailingSlash(m_endpoints.apiBase);
    m_endpoints.imageBase = withTrailingSlash(m_endpoints.imageBase);
}

TmdbClient::~TmdbClient() = default;

void TmdbClient::setApiKey(const QString &key)
{
    const QString trimmed = key.trimmed();
    if (trimmed == m_apiKey) {
        return;
    }
    m_apiKey = trimmed;
    qCInfo(lcNet).noquote() << "TMDB key" << (m_apiKey.isEmpty() ? u"cleared"_s : redactSecret(m_apiKey))
                            << (isBearerToken(m_apiKey) ? "(v4 token)" : "");
}

bool TmdbClient::isBearerToken(const QString &key)
{
    return key.startsWith(u"eyJ"_s);
}

QString TmdbClient::languageTag(const QString &language)
{
    QString code = language.trimmed();
    if (code.contains(u'-')) {
        return code;
    }
    if (code.compare(u"tr"_s, Qt::CaseInsensitive) == 0) {
        return u"tr-TR"_s;
    }
    if (code.isEmpty() || code.compare(u"en"_s, Qt::CaseInsensitive) == 0) {
        return u"en-US"_s;
    }
    return code.toLower() + u'-' + code.toUpper();
}

QString TmdbClient::imageLanguages(const QString &language)
{
    const QString primary = languageTag(language).section(u'-', 0, 0).toLower();
    QStringList list{primary, u"null"_s};
    if (primary != u"en"_s) {
        list.append(u"en"_s);
    }
    return list.join(u',');
}

QUrl TmdbClient::imageUrl(const QString &filePath, const QString &size) const
{
    if (filePath.isEmpty()) {
        return {};
    }
    QString path = filePath;
    if (path.startsWith(u'/')) {
        path.remove(0, 1);
    }
    return m_endpoints.imageBase.resolved(QUrl(size + u'/' + path));
}

QFuture<std::expected<QJsonDocument, Error>> TmdbClient::getJson(const QString &path, QueryItems query)
{
    return getJson(path, std::move(query), m_apiKey);
}

QFuture<std::expected<QJsonDocument, Error>> TmdbClient::getJson(const QString &path, QueryItems query,
                                                                 const QString &key)
{
    if (key.isEmpty()) {
        return readyFuture<std::expected<QJsonDocument, Error>>(std::unexpected(
            Error{.code = ErrorCode::Unauthorized, .detail = u"TMDB: no API key, %1 not sent"_s.arg(path)}));
    }
    HttpRequest request;
    if (isBearerToken(key)) {
        request.headers.append({"Authorization", "Bearer " + key.toUtf8()});
    } else {
        // api_key first, so it is the same place in every logged URL.
        query.prepend({u"api_key"_s, key});
    }
    request.secrets.append(key);
    QUrl url = m_endpoints.apiBase.resolved(QUrl(path));
    url.setQuery(encodedQuery(query), QUrl::StrictMode);
    request.url = url;
    return m_http.getJson(std::move(request), m_limiter);
}

template <typename T, typename Parse>
QFuture<TmdbClient::Result<T>> TmdbClient::fetch(const QString &path, QueryItems query, Parse parse)
{
    return getJson(path, std::move(query))
        .then(this, [parse](const std::expected<QJsonDocument, Error> &document) -> Result<T> {
            if (!document) {
                return std::unexpected(document.error());
            }
            auto parsed = parse(*document);
            if (!parsed) {
                qCWarning(lcNet).noquote() << parsed.error().detail;
            }
            return parsed;
        });
}

QFuture<TmdbKeyStatus> TmdbClient::validateKey()
{
    return validateKey(m_apiKey);
}

QFuture<TmdbKeyStatus> TmdbClient::validateKey(const QString &key)
{
    const QString candidate = key.trimmed();
    if (candidate.isEmpty()) {
        return readyFuture(TmdbKeyStatus::Invalid);
    }
    return getJson(u"authentication"_s, {}, candidate)
        .then(this, [](const std::expected<QJsonDocument, Error> &document) {
            if (!document) {
                return document.error().code == ErrorCode::Unauthorized ? TmdbKeyStatus::Invalid
                                                                        : TmdbKeyStatus::NetworkUnavailable;
            }
            const auto success = TmdbJson::authenticationSuccess(*document);
            if (!success) {
                return TmdbKeyStatus::NetworkUnavailable; // not TMDB's answer
            }
            return *success ? TmdbKeyStatus::Valid : TmdbKeyStatus::Invalid;
        });
}

QFuture<TmdbClient::Result<TmdbSearchPage>> TmdbClient::searchMovie(const QString &query, std::optional<int> year,
                                                                    const QString &language)
{
    QueryItems params;
    params.append({u"query"_s, query.trimmed()});
    params.append({u"include_adult"_s, u"false"_s});
    params.append({u"language"_s, languageTag(language)});
    if (const QString y = yearText(year); !y.isEmpty()) {
        params.append({u"year"_s, y});
    }
    return fetch<TmdbSearchPage>(u"search/movie"_s, params, [](const QJsonDocument &document) {
        return TmdbJson::searchPage(document, TmdbMediaKind::Movie);
    });
}

QFuture<TmdbClient::Result<TmdbSearchPage>> TmdbClient::searchTv(const QString &query, std::optional<int> firstAirYear,
                                                                 const QString &language)
{
    QueryItems params;
    params.append({u"query"_s, query.trimmed()});
    params.append({u"include_adult"_s, u"false"_s});
    params.append({u"language"_s, languageTag(language)});
    if (const QString y = yearText(firstAirYear); !y.isEmpty()) {
        params.append({u"first_air_date_year"_s, y});
    }
    return fetch<TmdbSearchPage>(u"search/tv"_s, params, [](const QJsonDocument &document) {
        return TmdbJson::searchPage(document, TmdbMediaKind::Tv);
    });
}

QFuture<TmdbClient::Result<TmdbMovieDetails>> TmdbClient::movieDetails(int id, const QString &language)
{
    QueryItems params;
    params.append({u"language"_s, languageTag(language)});
    params.append({u"append_to_response"_s, u"images"_s});
    params.append({u"include_image_language"_s, imageLanguages(language)});
    return fetch<TmdbMovieDetails>(u"movie/%1"_s.arg(id), params, &TmdbJson::movieDetails);
}

QFuture<TmdbClient::Result<TmdbTvDetails>> TmdbClient::tvDetails(int id, const QString &language)
{
    QueryItems params;
    params.append({u"language"_s, languageTag(language)});
    params.append({u"append_to_response"_s, u"images"_s});
    params.append({u"include_image_language"_s, imageLanguages(language)});
    return fetch<TmdbTvDetails>(u"tv/%1"_s.arg(id), params, &TmdbJson::tvDetails);
}

QFuture<TmdbClient::Result<TmdbSeasonDetails>> TmdbClient::seasonDetails(int tvId, int season, const QString &language)
{
    QueryItems params;
    params.append({u"language"_s, languageTag(language)});
    return fetch<TmdbSeasonDetails>(u"tv/%1/season/%2"_s.arg(tvId).arg(season), params, &TmdbJson::seasonDetails);
}

QFuture<TmdbClient::Result<QList<TmdbGenre>>> TmdbClient::genreList(TmdbMediaKind kind, const QString &language)
{
    QueryItems params;
    params.append({u"language"_s, languageTag(language)});
    const QString path = kind == TmdbMediaKind::Movie ? u"genre/movie/list"_s : u"genre/tv/list"_s;
    return fetch<QList<TmdbGenre>>(path, params, &TmdbJson::genreList);
}
