// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "TmdbTypes.h"

#include <QJsonDocument>

#include <expected>

// JSON -> value type mapping of the TMDB answers (pure functions; unit tested with tests/fixtures/tmdb). Each returns
// ParseError if the document is not the expected object (e.g. no `id` / `results`); optional fields are tolerated.
namespace TmdbJson {

[[nodiscard]] std::expected<TmdbSearchPage, Error> searchPage(const QJsonDocument &document, TmdbMediaKind kind);
[[nodiscard]] std::expected<TmdbMovieDetails, Error> movieDetails(const QJsonDocument &document);
[[nodiscard]] std::expected<TmdbTvDetails, Error> tvDetails(const QJsonDocument &document);
[[nodiscard]] std::expected<TmdbSeasonDetails, Error> seasonDetails(const QJsonDocument &document);
[[nodiscard]] std::expected<QList<TmdbGenre>, Error> genreList(const QJsonDocument &document);
// GET /authentication: true for {"success": true}.
[[nodiscard]] std::expected<bool, Error> authenticationSuccess(const QJsonDocument &document);

// "2010-07-15" -> 2010; empty / malformed -> nullopt.
[[nodiscard]] std::optional<int> yearOf(const QString &date);

} // namespace TmdbJson
