// SPDX-License-Identifier: GPL-3.0-or-later
#include "MatchService.h"

#include "Database.h"
#include "MediaNameParser.h"
#include "ScanLog.h"
#include "TextNormalize.h"
#include "TmdbMatcher.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "net/ImageCache.h"
#include "net/TmdbClient.h"

#include <QFileInfo>
#include <QTimer>

#include <algorithm>
#include <tuple>
#include <utility>

using namespace Qt::StringLiterals;

struct MatchService::Job
{
    bool movie = true;
    QString query; // parsed title (movie) / series name
    std::optional<int> year;
    QList<MediaFileRecord> files;
    bool manual = false; // applyManualMatch()
    bool cancelled = false;
    qint64 itemId = 0; // movies.id / series.id the files were bound to
    std::function<void(const std::expected<qint64, Error> &)> done;
};

struct MatchService::SeriesWork
{
    struct Target
    {
        qint64 fileId = 0;
        int season = 0;
        int episode = 0;
        bool withMetadata = true; // false: an assumed season that could not be mapped (episode row without metadata)
    };

    std::shared_ptr<Job> job;
    int tmdbId = 0;
    qint64 seriesId = 0;
    std::optional<QList<std::pair<int, int>>> seasonList; // (season number, episode count), from tvDetails
    std::optional<int> fallbackRuntime;                   // tvDetails episode_run_time
    QList<Target> targets;
    QList<int> seasonsToFetch;
    qsizetype nextSeason = 0;
    QHash<int, TmdbSeasonDetails> seasons; // interface language
    QHash<int, TmdbSeasonDetails> english; // en-US, only for seasons with blank texts
    qsizetype nextTarget = 0;
    QList<std::pair<qint64, EpisodeRecord>> prepared; // by hand: file id and episode, written together at the end
};

namespace {

bool isNetworkProblem(ErrorCode code)
{
    switch (code) {
    case ErrorCode::Offline:
    case ErrorCode::Timeout:
    case ErrorCode::Unauthorized:
    case ErrorCode::RateLimited:
    case ErrorCode::ServerError:
        return true;
    default:
        return false;
    }
}

bool blank(const QString &text)
{
    return text.trimmed().isEmpty();
}

QList<TmdbMatcher::Candidate> candidatesOf(const TmdbSearchPage &page)
{
    QList<TmdbMatcher::Candidate> candidates;
    candidates.reserve(page.results.size());
    for (const TmdbSearchResult &result : page.results) {
        candidates.append(TmdbMatcher::Candidate{.id = result.id,
                                                 .title = result.title,
                                                 .originalTitle = result.originalTitle,
                                                 .year = result.year,
                                                 .originCountries = result.originCountries,
                                                 .voteCount = result.voteCount,
                                                 .popularity = result.popularity});
    }
    return candidates;
}

QList<TmdbMatcher::ImageOption> optionsOf(const QList<TmdbImage> &images)
{
    QList<TmdbMatcher::ImageOption> options;
    options.reserve(images.size());
    for (const TmdbImage &image : images) {
        options.append(TmdbMatcher::ImageOption{.filePath = image.filePath, .language = image.language});
    }
    return options;
}

const TmdbEpisode *findEpisode(const QHash<int, TmdbSeasonDetails> &seasons, int season, int episode)
{
    const auto it = seasons.constFind(season);
    if (it == seasons.cend()) {
        return nullptr;
    }
    for (const TmdbEpisode &candidate : it->episodes) {
        if (candidate.episodeNumber == episode) {
            return &candidate;
        }
    }
    return nullptr;
}

MatchUpdate unmatched(UnmatchedReason reason)
{
    return MatchUpdate{.state = MatchState::Unmatched,
                       .reason = reason,
                       .movieId = std::nullopt,
                       .episodeId = std::nullopt,
                       .manual = false};
}

MatchUpdate matchedMovie(qint64 movieId)
{
    return MatchUpdate{.state = MatchState::Matched,
                       .reason = UnmatchedReason::None,
                       .movieId = movieId,
                       .episodeId = std::nullopt,
                       .manual = false};
}

MatchUpdate matchedEpisode(qint64 episodeId)
{
    return MatchUpdate{.state = MatchState::Matched,
                       .reason = UnmatchedReason::None,
                       .movieId = std::nullopt,
                       .episodeId = episodeId,
                       .manual = false};
}

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u" "_s + error.detail;
}

} // namespace

MatchService::MatchService(Database &database, TmdbClient &tmdb, ImageCache &images, TmdbKeyProvider &keys,
                           ScanService *scans, const Clock &clock, Options options, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_tmdb(tmdb)
    , m_images(images)
    , m_keys(keys)
    , m_options(std::move(options))
    , m_files(database, clock)
    , m_metadata(database, clock)
{
    if (!m_options.followTriggers) {
        return;
    }
    // Start-up: the key is read asynchronously; match once it is known (and there is one).
    connect(&m_keys, &TmdbKeyProvider::loadedChanged, this, [this] {
        if (m_keys.isLoaded() && m_keys.hasKey()) {
            retryPending();
        }
    });
    connect(&m_keys, &TmdbKeyProvider::keyBecameValid, this, &MatchService::retryPending);
    if (scans) {
        connect(scans, &ScanService::scanFinished, this,
                [this](qint64 /*folderId*/, int /*addedCount*/) { retryPending(); });
    }
}

MatchService::~MatchService() = default;

QString MatchService::language() const
{
    const QString language = m_options.language ? m_options.language() : QString();
    return language == u"tr"_s ? language : u"en"_s;
}

void MatchService::setState(const MatchProgress &state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    emit matchStateChanged();
}

void MatchService::retryPending()
{
    if (!m_keys.isLoaded() || !m_keys.hasKey()) {
        qCInfo(lcScan) << "match: no TMDB key yet; pending files wait";
        return;
    }
    if (m_state.running) {
        m_again = true;
        return;
    }
    startRun();
}

void MatchService::startRun()
{
    const auto pending = m_files.listPending();
    if (!pending) {
        qCWarning(lcScan).noquote() << "match: cannot list pending files:" << describe(pending.error());
        emit runFinished(false);
        return;
    }
    if (pending->isEmpty()) {
        emit runFinished(true);
        return;
    }

    // Groups: movies by folded title + year, episodes by series group (one TV search per series).
    QHash<QString, std::shared_ptr<Job>> byKey;
    QList<std::shared_ptr<Job>> jobs;
    for (const MediaFileRecord &file : *pending) {
        const bool movie = file.parsedKind == ParsedKind::Movie;
        if (!movie && file.parsedKind != ParsedKind::Episode) {
            continue; // never pending in practice (the scan makes them unmatched)
        }
        const QString folded = TextNormalize::foldKey(file.parsedTitle);
        const QString key =
            movie ? u"m:"_s + folded + u'|' + (file.parsedYear ? QString::number(*file.parsedYear) : QString())
                  : u"s:"_s + (file.seriesGroupKey.isEmpty() ? folded : file.seriesGroupKey);
        auto &job = byKey[key];
        if (!job) {
            job = std::make_shared<Job>(
                Job{.movie = movie, .query = file.parsedTitle, .year = std::nullopt, .files = {}, .done = {}});
            jobs.append(job);
        }
        if (!job->year && file.parsedYear) {
            job->year = file.parsedYear;
        }
        job->files.append(file);
    }

    // Series that only their name identifies go last, see knownSeries().
    std::ranges::stable_partition(jobs, [](const auto &job) { return job->movie || job->year.has_value(); });

    m_jobs = jobs;
    m_nextJob = 0;
    m_language = language();
    m_languageTag = TmdbClient::languageTag(m_language);
    qCInfo(lcScan) << "match: run started," << pending->size() << "pending files in" << jobs.size() << "groups,"
                   << m_languageTag;
    setState(MatchProgress{.running = true, .done = 0, .total = static_cast<int>(pending->size())});
    QTimer::singleShot(0, this, &MatchService::nextJob);
}

void MatchService::nextJob()
{
    if (!m_state.running) {
        return;
    }
    if (m_nextJob >= m_jobs.size()) {
        finishRun(true);
        return;
    }
    const std::shared_ptr<Job> job = m_jobs.at(m_nextJob++);
    if (job->movie) {
        runMovie(job);
    } else {
        runSeries(job);
    }
}

void MatchService::finishJob(const Job &job)
{
    if (job.manual) {
        finishManual(job);
        return;
    }
    MatchProgress state = m_state;
    state.done = std::min(state.total, state.done + static_cast<int>(job.files.size()));
    setState(state);
    // Queued: the next group starts from the event loop (the interface stays responsive between groups).
    QTimer::singleShot(0, this, &MatchService::nextJob);
}

void MatchService::finishRun(bool completed)
{
    m_jobs.clear();
    m_nextJob = 0;
    qCInfo(lcScan) << "match: run" << (completed ? "finished" : "stopped") << m_state.done << "/" << m_state.total;
    setState(MatchProgress{.running = false, .done = m_state.done, .total = m_state.total});
    if (m_prune) {
        pruneWhenIdle();
    }
    emit runFinished(completed);
    if (m_again) {
        m_again = false;
        QTimer::singleShot(0, this, &MatchService::retryPending);
    }
}

bool MatchService::handleError(const Job &job, const Error &error, const char *step)
{
    if (job.manual) {
        qCWarning(lcScan).noquote() << "match: by hand:" << step << "failed for" << job.query << "-" << describe(error);
        finishManual(job, error);
        return false;
    }
    if (isNetworkProblem(error.code)) {
        qCWarning(lcScan).noquote() << "match: stopped at" << step << "for" << job.query << "-" << describe(error)
                                    << "; remaining files stay pending";
        finishRun(false);
        return true;
    }
    qCWarning(lcScan).noquote() << "match:" << step << "failed for" << job.query << "-" << describe(error)
                                << "; the group stays pending";
    finishJob(job);
    return false;
}

std::expected<void, Error> MatchService::markFiles(const Job &job, MatchUpdate update)
{
    update.manual = job.manual;
    for (const MediaFileRecord &file : job.files) {
        if (job.manual) {
            if (auto done = m_files.setMatch(file.id, update); !done) {
                return done;
            }
            continue;
        }
        if (auto done = m_files.setAutoMatch(file.id, update); !done) {
            qCWarning(lcScan).noquote() << "match: cannot store the result of file" << file.id
                                        << describe(done.error());
        }
    }
    return {};
}

// ----------------------------------------------------------------------------------------------------------- by hand

QList<MediaFileRecord> MatchService::filesToFix(qint64 fileId, bool series) const
{
    const auto found = m_files.find(fileId);
    if (!found || !*found) {
        return {};
    }
    const MediaFileRecord &file = **found;
    if (series && file.parsedKind == ParsedKind::Episode && !file.seriesGroupKey.isEmpty()) {
        if (const auto group = m_files.listByGroup(file.folderId, file.seriesGroupKey); group && !group->isEmpty()) {
            return *group;
        }
    }
    if (!series && file.movieId) {
        if (auto copies = m_files.listByMovie(*file.movieId); copies) {
            copies->removeIf([&file](const MediaFileRecord &other) {
                return other.id != file.id &&
                       (TextNormalize::foldKey(other.parsedTitle) != TextNormalize::foldKey(file.parsedTitle) ||
                        other.parsedYear != file.parsedYear);
            });
            return *copies;
        }
    }
    return {file};
}

qint64 MatchService::fileToFix(qint64 itemId, bool series) const
{
    const auto files = series ? m_files.listBySeries(itemId) : m_files.listByMovie(itemId);
    if (!files || files->isEmpty()) {
        return 0;
    }
    return std::ranges::min_element(*files, {},
                                    [](const MediaFileRecord &file) {
                                        return std::tuple(file.presence == FilePresence::Missing, file.manualMatch,
                                                          file.parsedYear.has_value());
                                    })
        ->id;
}

bool MatchService::applyManualMatch(qint64 fileId, bool series, int tmdbId,
                                    std::function<void(const std::expected<qint64, Error> &)> done)
{
    if (m_manual) {
        return false;
    }
    auto job = std::make_shared<Job>();
    job->movie = !series;
    job->manual = true;
    job->files = filesToFix(fileId, series);
    job->query = u"file %1"_s.arg(fileId);
    job->done = std::move(done);
    m_manual = job;
    if (!m_state.running) {
        m_language = language();
        m_languageTag = TmdbClient::languageTag(m_language);
    }
    QTimer::singleShot(0, this, [this, job, tmdbId] {
        if (job->files.isEmpty()) {
            finishManual(*job, Error{.code = ErrorCode::NotFound, .detail = u"the file is gone"_s});
        } else if (!m_keys.hasKey()) {
            finishManual(*job, Error{.code = ErrorCode::Unauthorized, .detail = u"no TMDB key"_s});
        } else if (job->movie) {
            bindMovie(job, tmdbId);
        } else {
            bindSeries(job, tmdbId);
        }
    });
    return true;
}

void MatchService::cancelManualMatch()
{
    if (m_manual) {
        m_manual->cancelled = true;
        m_manual.reset();
    }
}

void MatchService::finishManual(const Job &job, const std::optional<Error> &error)
{
    if (m_manual.get() == &job) {
        m_manual.reset();
    }
    pruneWhenIdle();
    if (job.cancelled) {
        return;
    }
    if (error) {
        job.done(std::unexpected(*error));
        return;
    }
    qCInfo(lcScan) << "match:" << job.files.size() << "files bound by hand";
    emit manualMatchApplied();
    job.done(job.itemId);
}

void MatchService::pruneWhenIdle()
{
    m_prune = m_state.running || m_manual;
    if (m_prune) {
        return;
    }
    if (auto pruned = m_metadata.pruneOrphans(); !pruned) {
        qCWarning(lcScan).noquote() << "match: cannot remove unused metadata:" << describe(pruned.error());
    }
}

// ------------------------------------------------------------------------------------------------------------ genres

void MatchService::ensureGenres(TmdbMediaKind kind, const std::shared_ptr<Job> &job, std::function<void()> then)
{
    const QString key = (kind == TmdbMediaKind::Movie ? u"movie:"_s : u"tv:"_s) + m_languageTag;
    if (m_genresLoaded.contains(key)) {
        then();
        return;
    }
    m_tmdb.genreList(kind, m_language)
        .then(this, [this, key, job, then = std::move(then)](const TmdbClient::Result<QList<TmdbGenre>> &list) {
            if (!list) {
                handleError(*job, list.error(), "genre list");
                return;
            }
            QList<GenreRecord> records;
            QSet<int> ids;
            for (const TmdbGenre &genre : *list) {
                if (!blank(genre.name)) {
                    records.append(GenreRecord{.tmdbId = genre.id, .name = genre.name});
                    ids.insert(genre.id);
                }
            }
            if (auto stored = m_metadata.upsertGenres(records); !stored) {
                handleError(*job, stored.error(), "storing genres");
                return;
            }
            m_genresLoaded.insert(key, ids);
            then();
        });
}

QList<int> MatchService::storeGenres(const QList<TmdbGenre> &genres, const QList<TmdbGenre> &english)
{
    QSet<int> known;
    for (const QSet<int> &ids : std::as_const(m_genresLoaded)) {
        known.unite(ids);
    }
    QList<GenreRecord> records;
    QList<int> ids;
    for (const TmdbGenre &genre : genres) {
        QString englishName;
        for (const TmdbGenre &other : english) {
            if (other.id == genre.id) {
                englishName = other.name;
            }
        }
        const QString name = TmdbMatcher::firstNonBlank({genre.name, englishName});
        if (!name.isEmpty()) {
            records.append(GenreRecord{.tmdbId = genre.id, .name = name});
        } else if (!known.contains(genre.id)) {
            continue; // no name anywhere: not stored, not linked
        }
        if (!ids.contains(genre.id)) {
            ids.append(genre.id);
        }
    }
    if (auto stored = m_metadata.upsertGenres(records); !stored) {
        qCWarning(lcScan).noquote() << "match: cannot store genres:" << describe(stored.error());
        ids.removeIf([&known](int id) { return !known.contains(id); });
    }
    return ids;
}

// ------------------------------------------------------------------------------------------------------------ movies

void MatchService::runMovie(const std::shared_ptr<Job> &job)
{
    if (blank(job->query)) {
        markFiles(*job, unmatched(UnmatchedReason::NoResult));
        finishJob(*job);
        return;
    }
    QStringList titles{job->query};
    for (const MediaFileRecord &file : std::as_const(job->files)) {
        for (const QString &title : alternativeMovieTitles(file.relPath, job->query, job->year)) {
            if (!titles.contains(title)) {
                titles.append(title);
            }
        }
    }
    searchMovie(job, titles);
}

// Searches for titles.first(); without a result the rest of the list follows.
void MatchService::searchMovie(const std::shared_ptr<Job> &job, const QStringList &titles)
{
    const QString &title = titles.first();
    m_tmdb.searchMovie(title, job->year, m_language)
        .then(this, [this, job, titles](const TmdbClient::Result<TmdbSearchPage> &page) {
            if (!page) {
                handleError(*job, page.error(), "movie search");
                return;
            }
            const auto decision = TmdbMatcher::choose(titles.first(), job->year, candidatesOf(*page));
            if (decision.outcome == TmdbMatcher::Outcome::NoResult && titles.size() > 1) {
                searchMovie(job, titles.sliced(1));
                return;
            }
            if (decision.outcome != TmdbMatcher::Outcome::Match) {
                const bool ambiguous = decision.outcome == TmdbMatcher::Outcome::Ambiguous;
                qCInfo(lcScan).noquote() << "match: movie" << job->query << (ambiguous ? "is ambiguous" : "not found");
                markFiles(*job, unmatched(ambiguous ? UnmatchedReason::Ambiguous : UnmatchedReason::NoResult));
                finishJob(*job);
                return;
            }
            bindMovie(job, decision.id);
        });
}

void MatchService::bindMovie(const std::shared_ptr<Job> &job, int tmdbId)
{
    const auto existing = m_metadata.movieByTmdbId(tmdbId);
    if (!existing || !*existing || (*existing)->metaLanguage != m_languageTag) {
        fetchMovie(job, tmdbId);
        return;
    }
    job->itemId = (*existing)->id;
    if (!job->cancelled) {
        auto stored = m_database.transaction([&] { return markFiles(*job, matchedMovie(job->itemId)); });
        if (!stored) {
            handleError(*job, stored.error(), "storing the match");
            return;
        }
    }
    finishJob(*job);
}

void MatchService::fetchMovie(const std::shared_ptr<Job> &job, int tmdbId)
{
    m_tmdb.movieDetails(tmdbId, m_language)
        .then(this, [this, job, tmdbId](const TmdbClient::Result<TmdbMovieDetails> &details) {
            if (!details) {
                handleError(*job, details.error(), "movie details");
                return;
            }
            const bool needEnglish =
                m_language != u"en"_s &&
                (blank(details->title) || blank(details->overview) ||
                 std::ranges::any_of(details->genres, [](const TmdbGenre &g) { return blank(g.name); }));
            if (!needEnglish) {
                ensureGenres(TmdbMediaKind::Movie, job,
                             [this, job, d = *details] { storeMovie(job, d, std::nullopt); });
                return;
            }
            m_tmdb.movieDetails(tmdbId, u"en"_s)
                .then(this, [this, job, d = *details](const TmdbClient::Result<TmdbMovieDetails> &english) {
                    if (!english && isNetworkProblem(english.error().code)) {
                        handleError(*job, english.error(), "movie details (en-US)");
                        return;
                    }
                    std::optional<TmdbMovieDetails> en;
                    if (english) {
                        en = *english;
                    }
                    ensureGenres(TmdbMediaKind::Movie, job, [this, job, d, en] { storeMovie(job, d, en); });
                });
        });
}

void MatchService::storeMovie(const std::shared_ptr<Job> &job, const TmdbMovieDetails &details,
                              const std::optional<TmdbMovieDetails> &english)
{
    const QString poster = TmdbMatcher::pickImage(optionsOf(details.images.posters), m_language, details.posterPath);
    const QString backdrop =
        TmdbMatcher::pickImage(optionsOf(details.images.backdrops), QString(), details.backdropPath);

    m_images.fetch(ImageKind::Poster, poster)
        .then(this, [this, job, details, english, backdrop](const ImageCache::Result &posterFile) {
            if (!posterFile && isNetworkProblem(posterFile.error().code)) {
                handleError(*job, posterFile.error(), "poster");
                return;
            }
            m_images.fetch(ImageKind::Backdrop, backdrop)
                .then(this, [this, job, details, english,
                             posterPath = posterFile.value_or(QString())](const ImageCache::Result &backdropFile) {
                    if (!backdropFile && isNetworkProblem(backdropFile.error().code)) {
                        handleError(*job, backdropFile.error(), "backdrop");
                        return;
                    }
                    if (job->cancelled) {
                        finishJob(*job);
                        return;
                    }
                    const TmdbMovieDetails empty;
                    const TmdbMovieDetails &en = english ? *english : empty;
                    MovieRecord record{
                        .id = 0,
                        .tmdbId = details.id,
                        .title = TmdbMatcher::firstNonBlank({details.title, en.title, details.originalTitle}),
                        .originalTitle = details.originalTitle,
                        .year = details.year,
                        .overview = TmdbMatcher::firstNonBlank({details.overview, en.overview}),
                        .runtimeMin = details.runtime ? details.runtime : en.runtime,
                        .rating = details.voteCount > 0 ? std::optional<double>(details.voteAverage) : std::nullopt,
                        .posterFile = posterPath,
                        .backdropFile = backdropFile.value_or(QString()),
                        .metaLanguage = m_languageTag,
                        .updatedAt = 0,
                        .genreIds = {},
                    };
                    auto stored = m_database.transaction([&]() -> std::expected<void, Error> {
                        record.genreIds = storeGenres(details.genres, en.genres);
                        auto id = m_metadata.upsertMovie(record);
                        if (!id) {
                            return std::unexpected(id.error());
                        }
                        job->itemId = *id;
                        return markFiles(*job, matchedMovie(*id));
                    });
                    if (!stored) {
                        handleError(*job, stored.error(), "storing the movie");
                        return;
                    }
                    qCInfo(lcScan).noquote() << "match: movie" << job->query << "-> tmdb" << details.id;
                    finishJob(*job);
                });
        });
}

// ------------------------------------------------------------------------------------------------------------ series

int MatchService::knownSeries(const QList<int> &tmdbIds) const
{
    int known = 0;
    for (const int id : tmdbIds) {
        const auto series = m_metadata.seriesByTmdbId(id);
        if (!series || !*series) {
            continue;
        }
        if (known != 0) {
            return 0;
        }
        known = id;
    }
    return known;
}

void MatchService::runSeries(const std::shared_ptr<Job> &job)
{
    if (blank(job->query)) {
        markFiles(*job, unmatched(UnmatchedReason::NoResult));
        finishJob(*job);
        return;
    }
    // A new file of a group that was fixed by hand belongs to the series chosen then.
    const MediaFileRecord &file = job->files.first();
    if (const auto chosen = m_metadata.manualSeries(file.folderId, file.seriesGroupKey); chosen && *chosen) {
        bindSeries(job, **chosen);
        return;
    }
    m_tmdb.searchTv(job->query, job->year, m_language)
        .then(this, [this, job](const TmdbClient::Result<TmdbSearchPage> &page) {
            if (!page) {
                handleError(*job, page.error(), "TV search");
                return;
            }
            auto decision = TmdbMatcher::choose(job->query, job->year, candidatesOf(*page));
            if (const int known = job->year ? 0 : knownSeries(decision.tied); known != 0) {
                decision = {.outcome = TmdbMatcher::Outcome::Match, .id = known};
            }
            if (decision.outcome != TmdbMatcher::Outcome::Match) {
                const bool ambiguous = decision.outcome == TmdbMatcher::Outcome::Ambiguous;
                qCInfo(lcScan).noquote() << "match: series" << job->query << (ambiguous ? "is ambiguous" : "not found");
                markFiles(*job, unmatched(ambiguous ? UnmatchedReason::Ambiguous : UnmatchedReason::NoResult));
                finishJob(*job);
                return;
            }
            bindSeries(job, decision.id);
        });
}

void MatchService::bindSeries(const std::shared_ptr<Job> &job, int tmdbId)
{
    auto work = std::make_shared<SeriesWork>();
    work->job = job;
    work->tmdbId = tmdbId;
    const bool assumed =
        std::ranges::any_of(job->files, [](const MediaFileRecord &f) { return f.parsedSeasonAssumed; });
    const auto existing = m_metadata.seriesByTmdbId(tmdbId);
    if (!assumed && existing && *existing && (*existing)->metaLanguage == m_languageTag) {
        work->seriesId = (*existing)->id;
        fetchSeasons(work);
        return;
    }
    fetchSeries(work);
}

void MatchService::fetchSeries(const std::shared_ptr<SeriesWork> &work)
{
    m_tmdb.tvDetails(work->tmdbId, m_language)
        .then(this, [this, work](const TmdbClient::Result<TmdbTvDetails> &details) {
            if (!details) {
                handleError(*work->job, details.error(), "TV details");
                return;
            }
            const bool needEnglish =
                m_language != u"en"_s &&
                (blank(details->name) || blank(details->overview) ||
                 std::ranges::any_of(details->genres, [](const TmdbGenre &g) { return blank(g.name); }));
            if (!needEnglish) {
                ensureGenres(TmdbMediaKind::Tv, work->job,
                             [this, work, d = *details] { storeSeries(work, d, std::nullopt); });
                return;
            }
            m_tmdb.tvDetails(work->tmdbId, u"en"_s)
                .then(this, [this, work, d = *details](const TmdbClient::Result<TmdbTvDetails> &english) {
                    if (!english && isNetworkProblem(english.error().code)) {
                        handleError(*work->job, english.error(), "TV details (en-US)");
                        return;
                    }
                    std::optional<TmdbTvDetails> en;
                    if (english) {
                        en = *english;
                    }
                    ensureGenres(TmdbMediaKind::Tv, work->job, [this, work, d, en] { storeSeries(work, d, en); });
                });
        });
}

void MatchService::storeSeries(const std::shared_ptr<SeriesWork> &work, const TmdbTvDetails &details,
                               const std::optional<TmdbTvDetails> &english)
{
    QList<std::pair<int, int>> seasons;
    for (const TmdbSeasonSummary &season : details.seasons) {
        seasons.append({season.seasonNumber, season.episodeCount});
    }
    work->seasonList = seasons;
    if (!details.episodeRunTime.isEmpty() && details.episodeRunTime.front() > 0) {
        work->fallbackRuntime = details.episodeRunTime.front();
    }

    const QString poster = TmdbMatcher::pickImage(optionsOf(details.images.posters), m_language, details.posterPath);
    const QString backdrop =
        TmdbMatcher::pickImage(optionsOf(details.images.backdrops), QString(), details.backdropPath);
    m_images.fetch(ImageKind::Poster, poster)
        .then(this, [this, work, details, english, backdrop](const ImageCache::Result &posterFile) {
            if (!posterFile && isNetworkProblem(posterFile.error().code)) {
                handleError(*work->job, posterFile.error(), "poster");
                return;
            }
            m_images.fetch(ImageKind::Backdrop, backdrop)
                .then(this, [this, work, details, english,
                             posterPath = posterFile.value_or(QString())](const ImageCache::Result &backdropFile) {
                    if (!backdropFile && isNetworkProblem(backdropFile.error().code)) {
                        handleError(*work->job, backdropFile.error(), "backdrop");
                        return;
                    }
                    const TmdbTvDetails empty;
                    const TmdbTvDetails &en = english ? *english : empty;
                    SeriesRecord record{
                        .id = 0,
                        .tmdbId = details.id,
                        .title = TmdbMatcher::firstNonBlank({details.name, en.name, details.originalName}),
                        .originalTitle = details.originalName,
                        .firstAirYear = details.year,
                        .lastAirYear = details.lastAirYear,
                        .overview = TmdbMatcher::firstNonBlank({details.overview, en.overview}),
                        .posterFile = posterPath,
                        .backdropFile = backdropFile.value_or(QString()),
                        .metaLanguage = m_languageTag,
                        .updatedAt = 0,
                        .genreIds = {},
                    };
                    auto stored = m_database.transaction([&]() -> std::expected<void, Error> {
                        record.genreIds = storeGenres(details.genres, en.genres);
                        auto id = m_metadata.upsertSeries(record);
                        if (!id) {
                            return std::unexpected(id.error());
                        }
                        work->seriesId = *id;
                        return {};
                    });
                    if (!stored) {
                        handleError(*work->job, stored.error(), "storing the series");
                        return;
                    }
                    fetchSeasons(work);
                });
        });
}

void MatchService::fetchSeasons(const std::shared_ptr<SeriesWork> &work)
{
    // Targets (season, episode) of every file; the seasons whose details are needed, once each.
    if (work->targets.isEmpty()) {
        for (const MediaFileRecord &file : std::as_const(work->job->files)) {
            SeriesWork::Target target{.fileId = file.id,
                                      .season = file.parsedSeason.value_or(1),
                                      .episode = file.parsedEpisode.value_or(0),
                                      .withMetadata = file.parsedEpisode.has_value()};
            if (file.parsedSeasonAssumed && file.parsedEpisode) {
                const auto mapped = work->seasonList
                                        ? TmdbMatcher::mapAbsoluteEpisode(*file.parsedEpisode, *work->seasonList)
                                        : std::nullopt;
                if (mapped) {
                    target.season = mapped->season;
                    target.episode = mapped->episode;
                } else {
                    target.withMetadata = false;
                }
            }
            work->targets.append(target);
            if (target.withMetadata && !work->seasonsToFetch.contains(target.season)) {
                work->seasonsToFetch.append(target.season);
            }
        }
    }
    if (work->nextSeason >= work->seasonsToFetch.size()) {
        storeEpisodes(work);
        return;
    }
    const int season = work->seasonsToFetch.at(work->nextSeason++);
    m_tmdb.seasonDetails(work->tmdbId, season, m_language)
        .then(this, [this, work, season](const TmdbClient::Result<TmdbSeasonDetails> &details) {
            if (!details) {
                if (details.error().code == ErrorCode::NotFound) {
                    qCInfo(lcScan).noquote() << "match:" << work->job->query << "has no season" << season << "on TMDB";
                    fetchSeasons(work);
                    return;
                }
                handleError(*work->job, details.error(), "season details");
                return;
            }
            work->seasons.insert(season, *details);
            bool needEnglish = false;
            if (m_language != u"en"_s) {
                for (const SeriesWork::Target &target : std::as_const(work->targets)) {
                    if (target.season != season || !target.withMetadata) {
                        continue;
                    }
                    const TmdbEpisode *episode = findEpisode(work->seasons, season, target.episode);
                    if (episode && (blank(episode->name) || blank(episode->overview))) {
                        needEnglish = true;
                    }
                }
            }
            if (!needEnglish) {
                fetchSeasons(work);
                return;
            }
            m_tmdb.seasonDetails(work->tmdbId, season, u"en"_s)
                .then(this, [this, work, season](const TmdbClient::Result<TmdbSeasonDetails> &english) {
                    if (!english && isNetworkProblem(english.error().code)) {
                        handleError(*work->job, english.error(), "season details (en-US)");
                        return;
                    }
                    if (english) {
                        work->english.insert(season, *english);
                    }
                    fetchSeasons(work);
                });
        });
}

void MatchService::storeEpisodes(const std::shared_ptr<SeriesWork> &work)
{
    if (work->nextTarget >= work->targets.size()) {
        if (work->job->manual) {
            storeManualEpisodes(*work);
            return;
        }
        qCInfo(lcScan).noquote() << "match: series" << work->job->query << "-> tmdb" << work->tmdbId;
        finishJob(*work->job);
        return;
    }
    const SeriesWork::Target target = work->targets.at(work->nextTarget++);
    const TmdbEpisode *found =
        target.withMetadata ? findEpisode(work->seasons, target.season, target.episode) : nullptr;
    const TmdbEpisode episode = found ? *found : TmdbEpisode{};
    const TmdbEpisode *foundEnglish = findEpisode(work->english, target.season, target.episode);
    const TmdbEpisode english = foundEnglish ? *foundEnglish : TmdbEpisode{};

    m_images.fetch(ImageKind::Still, episode.stillPath)
        .then(this,
              [this, work, target, found = found != nullptr, episode, english](const ImageCache::Result &stillFile) {
                  if (!stillFile && isNetworkProblem(stillFile.error().code)) {
                      handleError(*work->job, stillFile.error(), "still");
                      return;
                  }
                  EpisodeRecord record{
                      .id = 0,
                      .seriesId = work->seriesId,
                      .season = target.season,
                      .episode = target.episode,
                      .title = TmdbMatcher::firstNonBlank({episode.name, english.name}),
                      .overview = TmdbMatcher::firstNonBlank({episode.overview, english.overview}),
                      .runtimeMin = episode.runtime ? episode.runtime : (found ? work->fallbackRuntime : std::nullopt),
                      .stillFile = stillFile.value_or(QString()),
                  };
                  if (work->job->manual) {
                      work->prepared.append({target.fileId, record});
                      storeEpisodes(work);
                      return;
                  }
                  auto stored = m_database.transaction([&]() -> std::expected<void, Error> {
                      auto id = m_metadata.upsertEpisode(record);
                      if (!id) {
                          return std::unexpected(id.error());
                      }
                      auto marked = m_files.setAutoMatch(target.fileId, matchedEpisode(*id));
                      if (!marked) {
                          return std::unexpected(marked.error());
                      }
                      return {};
                  });
                  if (!stored) {
                      qCWarning(lcScan).noquote()
                          << "match: cannot store episode of file" << target.fileId << describe(stored.error());
                  }
                  storeEpisodes(work);
              });
}

void MatchService::storeManualEpisodes(const SeriesWork &work)
{
    Job &job = *work.job;
    if (!job.cancelled) {
        auto stored = m_database.transaction([&]() -> std::expected<void, Error> {
            for (auto [fileId, record] : work.prepared) {
                record.seriesId = work.seriesId;
                if (record.title.isEmpty() && record.episode == 0) {
                    // The name has no episode number: the file name is all there is to show.
                    const auto file = std::ranges::find(job.files, fileId, &MediaFileRecord::id);
                    record.title = cleanMediaTitle(QFileInfo(file->relPath).completeBaseName());
                }
                auto id = m_metadata.upsertEpisode(record);
                if (!id) {
                    return std::unexpected(id.error());
                }
                MatchUpdate update = matchedEpisode(*id);
                update.manual = true;
                if (auto bound = m_files.setMatch(fileId, update); !bound) {
                    return bound;
                }
            }
            return {};
        });
        if (!stored) {
            handleError(job, stored.error(), "storing the episodes");
            return;
        }
        job.itemId = work.seriesId;
    }
    finishJob(job);
}
