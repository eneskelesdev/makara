// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbJson.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

using namespace Qt::StringLiterals;

namespace {

std::unexpected<Error> parseError(const QString &what)
{
    return std::unexpected(Error{.code = ErrorCode::ParseError, .detail = QStringLiteral("TMDB JSON: ") + what});
}

QString str(const QJsonObject &object, QLatin1StringView key)
{
    return object.value(key).toString(); // null / missing / not a string -> empty
}

int integer(const QJsonObject &object, QLatin1StringView key)
{
    return object.value(key).toInt();
}

double real(const QJsonObject &object, QLatin1StringView key)
{
    return object.value(key).toDouble();
}

std::optional<int> positive(const QJsonObject &object, QLatin1StringView key)
{
    const int value = object.value(key).toInt();
    return value > 0 ? std::optional<int>(value) : std::nullopt;
}

QList<int> intList(const QJsonObject &object, QLatin1StringView key)
{
    QList<int> values;
    for (const auto &value : object.value(key).toArray()) {
        values.append(value.toInt());
    }
    return values;
}

QStringList stringList(const QJsonObject &object, QLatin1StringView key)
{
    QStringList values;
    for (const auto &value : object.value(key).toArray()) {
        if (const QString text = value.toString(); !text.isEmpty()) {
            values.append(text);
        }
    }
    return values;
}

QList<TmdbGenre> genres(const QJsonArray &array)
{
    QList<TmdbGenre> list;
    for (const auto &value : array) {
        const QJsonObject genre = value.toObject();
        if (genre.contains("id"_L1)) {
            list.append(TmdbGenre{.id = integer(genre, "id"_L1), .name = str(genre, "name"_L1)});
        }
    }
    return list;
}

QList<TmdbImage> imageList(const QJsonArray &array)
{
    QList<TmdbImage> list;
    for (const auto &value : array) {
        const QJsonObject image = value.toObject();
        const QString path = str(image, "file_path"_L1);
        if (path.isEmpty()) {
            continue;
        }
        list.append(TmdbImage{.filePath = path,
                              .language = str(image, "iso_639_1"_L1),
                              .width = integer(image, "width"_L1),
                              .height = integer(image, "height"_L1),
                              .voteAverage = real(image, "vote_average"_L1)});
    }
    return list;
}

TmdbImages images(const QJsonObject &object)
{
    const QJsonObject images = object.value("images"_L1).toObject();
    return TmdbImages{.posters = imageList(images.value("posters"_L1).toArray()),
                      .backdrops = imageList(images.value("backdrops"_L1).toArray())};
}

std::expected<QJsonObject, Error> objectWithId(const QJsonDocument &document, const QString &what)
{
    if (!document.isObject()) {
        return parseError(what + QStringLiteral(": not an object"));
    }
    QJsonObject object = document.object();
    if (!object.value("id"_L1).isDouble()) {
        return parseError(what + QStringLiteral(": no numeric id"));
    }
    return object;
}

} // namespace

namespace TmdbJson {

std::optional<int> yearOf(const QString &date)
{
    if (date.size() < 4) {
        return std::nullopt;
    }
    bool ok = false;
    const int year = QStringView(date).left(4).toInt(&ok);
    if (!ok || year <= 0 || (date.size() > 4 && date.at(4) != u'-')) {
        return std::nullopt;
    }
    return year;
}

std::expected<TmdbSearchPage, Error> searchPage(const QJsonDocument &document, TmdbMediaKind kind)
{
    if (!document.isObject() || !document.object().value("results"_L1).isArray()) {
        return parseError(QStringLiteral("search: no results array"));
    }
    const QJsonObject root = document.object();
    const bool movie = kind == TmdbMediaKind::Movie;
    const auto titleKey = QLatin1StringView(movie ? "title" : "name");
    const auto originalKey = QLatin1StringView(movie ? "original_title" : "original_name");
    const auto dateKey = QLatin1StringView(movie ? "release_date" : "first_air_date");

    TmdbSearchPage page{.page = std::max(1, integer(root, "page"_L1)),
                        .totalPages = integer(root, "total_pages"_L1),
                        .totalResults = integer(root, "total_results"_L1),
                        .results = {}};
    for (const auto &value : root.value("results"_L1).toArray()) {
        const QJsonObject item = value.toObject();
        if (!item.value("id"_L1).isDouble()) {
            continue; // not a usable result
        }
        const QString date = str(item, dateKey);
        page.results.append(TmdbSearchResult{.id = integer(item, "id"_L1),
                                             .title = str(item, titleKey),
                                             .originalTitle = str(item, originalKey),
                                             .originalLanguage = str(item, "original_language"_L1),
                                             .date = date,
                                             .year = yearOf(date),
                                             .overview = str(item, "overview"_L1),
                                             .posterPath = str(item, "poster_path"_L1),
                                             .backdropPath = str(item, "backdrop_path"_L1),
                                             .genreIds = intList(item, "genre_ids"_L1),
                                             .popularity = real(item, "popularity"_L1),
                                             .voteAverage = real(item, "vote_average"_L1),
                                             .voteCount = integer(item, "vote_count"_L1),
                                             .originCountries = stringList(item, "origin_country"_L1)});
    }
    return page;
}

std::expected<TmdbMovieDetails, Error> movieDetails(const QJsonDocument &document)
{
    const auto object = objectWithId(document, QStringLiteral("movie"));
    if (!object) {
        return std::unexpected(object.error());
    }
    const QJsonObject &o = *object;
    const QString date = str(o, "release_date"_L1);
    return TmdbMovieDetails{.id = integer(o, "id"_L1),
                            .title = str(o, "title"_L1),
                            .originalTitle = str(o, "original_title"_L1),
                            .originalLanguage = str(o, "original_language"_L1),
                            .overview = str(o, "overview"_L1),
                            .tagline = str(o, "tagline"_L1),
                            .releaseDate = date,
                            .year = yearOf(date),
                            .runtime = positive(o, "runtime"_L1),
                            .voteAverage = real(o, "vote_average"_L1),
                            .voteCount = integer(o, "vote_count"_L1),
                            .posterPath = str(o, "poster_path"_L1),
                            .backdropPath = str(o, "backdrop_path"_L1),
                            .genres = genres(o.value("genres"_L1).toArray()),
                            .images = images(o)};
}

std::expected<TmdbTvDetails, Error> tvDetails(const QJsonDocument &document)
{
    const auto object = objectWithId(document, QStringLiteral("tv"));
    if (!object) {
        return std::unexpected(object.error());
    }
    const QJsonObject &o = *object;
    const QString date = str(o, "first_air_date"_L1);
    const QString lastDate = str(o, "last_air_date"_L1);
    QList<TmdbSeasonSummary> seasons;
    for (const auto &value : o.value("seasons"_L1).toArray()) {
        const QJsonObject season = value.toObject();
        seasons.append(TmdbSeasonSummary{.id = integer(season, "id"_L1),
                                         .seasonNumber = integer(season, "season_number"_L1),
                                         .name = str(season, "name"_L1),
                                         .overview = str(season, "overview"_L1),
                                         .airDate = str(season, "air_date"_L1),
                                         .episodeCount = integer(season, "episode_count"_L1),
                                         .posterPath = str(season, "poster_path"_L1)});
    }
    return TmdbTvDetails{.id = integer(o, "id"_L1),
                         .name = str(o, "name"_L1),
                         .originalName = str(o, "original_name"_L1),
                         .originalLanguage = str(o, "original_language"_L1),
                         .overview = str(o, "overview"_L1),
                         .tagline = str(o, "tagline"_L1),
                         .firstAirDate = date,
                         .year = yearOf(date),
                         .lastAirDate = lastDate,
                         .lastAirYear = yearOf(lastDate),
                         .episodeRunTime = intList(o, "episode_run_time"_L1),
                         .numberOfSeasons = integer(o, "number_of_seasons"_L1),
                         .numberOfEpisodes = integer(o, "number_of_episodes"_L1),
                         .voteAverage = real(o, "vote_average"_L1),
                         .voteCount = integer(o, "vote_count"_L1),
                         .posterPath = str(o, "poster_path"_L1),
                         .backdropPath = str(o, "backdrop_path"_L1),
                         .genres = genres(o.value("genres"_L1).toArray()),
                         .seasons = seasons,
                         .images = images(o)};
}

std::expected<TmdbSeasonDetails, Error> seasonDetails(const QJsonDocument &document)
{
    const auto object = objectWithId(document, QStringLiteral("season"));
    if (!object) {
        return std::unexpected(object.error());
    }
    const QJsonObject &o = *object;
    QList<TmdbEpisode> episodes;
    for (const auto &value : o.value("episodes"_L1).toArray()) {
        const QJsonObject episode = value.toObject();
        episodes.append(TmdbEpisode{.id = integer(episode, "id"_L1),
                                    .seasonNumber = integer(episode, "season_number"_L1),
                                    .episodeNumber = integer(episode, "episode_number"_L1),
                                    .name = str(episode, "name"_L1),
                                    .overview = str(episode, "overview"_L1),
                                    .airDate = str(episode, "air_date"_L1),
                                    .runtime = positive(episode, "runtime"_L1),
                                    .stillPath = str(episode, "still_path"_L1),
                                    .voteAverage = real(episode, "vote_average"_L1)});
    }
    return TmdbSeasonDetails{.id = integer(o, "id"_L1),
                             .seasonNumber = integer(o, "season_number"_L1),
                             .name = str(o, "name"_L1),
                             .overview = str(o, "overview"_L1),
                             .airDate = str(o, "air_date"_L1),
                             .posterPath = str(o, "poster_path"_L1),
                             .episodes = episodes};
}

std::expected<QList<TmdbGenre>, Error> genreList(const QJsonDocument &document)
{
    if (!document.isObject() || !document.object().value("genres"_L1).isArray()) {
        return parseError(QStringLiteral("genre list: no genres array"));
    }
    return genres(document.object().value("genres"_L1).toArray());
}

std::expected<bool, Error> authenticationSuccess(const QJsonDocument &document)
{
    if (!document.isObject() || !document.object().value("success"_L1).isBool()) {
        return parseError(QStringLiteral("authentication: no success flag"));
    }
    return document.object().value("success"_L1).toBool();
}

} // namespace TmdbJson
