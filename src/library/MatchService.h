// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "net/TmdbTypes.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <chrono>
#include <expected>
#include <functional>
#include <memory>
#include <optional>

class Clock;
class Database;
class ImageCache;
class ScanService;
class TmdbClient;
class TmdbKeyProvider;

// Progress of automatic matching for the interface (`matchState { running, done, total }`). QML value type
// `matchState`.
struct MatchProgress
{
    Q_GADGET
    Q_PROPERTY(bool running MEMBER running FINAL)
    Q_PROPERTY(int done MEMBER done FINAL)
    Q_PROPERTY(int total MEMBER total FINAL)

public:
    bool running = false;
    int done = 0;  // files decided (matched, unmatched, or left pending after an error) in this run
    int total = 0; // pending files when the run started

    friend bool operator==(const MatchProgress &, const MatchProgress &) = default;
};

// TMDB matching of parsed files (US-004; ADR-004, ADR-010).
//
// A run takes every pending row (MediaFileRepository::listPending(): match_state 'pending', manual_match 0, not an
// extra) and works through them one group at a time, strictly in sequence (every request goes through TmdbClient's
// rate limiter; 429 answers are waited out by HttpClient, so a rate limit never makes a file unmatched):
// - Movies, grouped by parsed title + year: searchMovie -> TmdbMatcher::choose() -> movieDetails (+ en-US details when
//   a text is blank in the interface language) -> poster and backdrop through ImageCache -> movies row (+ genres).
//   A title without a result is searched again under alternativeMovieTitles() (no edition, folder name, Roman numeral).
// - Episodes, grouped by series_group_key (one TV search per series): searchTv (first_air_date_year when the parse has
//   a year) -> tvDetails -> one seasonDetails per season needed -> stills -> one series row and an episodes row per
//   episode; all episodes of the series end up under that one series row. Episodes whose season was assumed
//   (parsed_season_assumed) are mapped from their absolute number with the season list
//   (TmdbMatcher::mapAbsoluteEpisode()); if that fails the series is matched and the episode row stays without
//   metadata.
//   Series without a year come last in a run: when several series have that name, the one the library already has is
//   taken ("DMC/Devil May Cry - S02E01.mkv" next to "Devil May Cry - 2025/...").
// - An already stored movie / series (same TMDB id, same metadata language) is reused without details requests.
// - Text language (US-004): interface language (tr-TR / en-US); every blank field falls back to en-US, a title then to
//   the original title. Posters: TmdbMatcher::pickImage() (interface language, textless, English, TMDB default);
//   backdrops prefer textless, then English, then TMDB's default. Genre names come from genreList in the interface
//   language (once per language and kind for the service's lifetime).
// - Outcome per file (MediaFileRepository::setAutoMatch(): never touches a manual match): matched, or unmatched with
//   reason ambiguous / no_result. A network problem (Offline, Timeout, Unauthorized, RateLimited after all retries,
//   ServerError) stops the run and leaves the remaining files pending; any other failure (unexpected answer, image or
//   database error) leaves that group pending and goes on.
//
// - Files of a series group that was bound by hand earlier (a new episode of it) go to that series without a search.
//
// By hand (US-020, T-030): applyManualMatch() binds one file, or its whole series group, to a chosen TMDB record with
// the same steps as above and locks it (manual_match = 1). Nothing is written to the files before everything is
// fetched; it works alongside a run.
//
// Another interface language (US-034, T-031): after the pending files a run fetches every movie and series whose
// meta_language differs again (details, episodes, genre names, posters of the language) under the same TMDB id. The
// files, manual matches and playback states are not touched. A record changes in one transaction, and meta_language
// with it, so the old texts stay until then and an interrupted refresh goes on with the rest in the next run. A run
// whose language changes meanwhile starts again. Progress: `refreshState` (records).
//
// Runs start with retryPending(); with Options::followTriggers it is called when the TMDB key has been loaded at start
// and there is one (TmdbKeyProvider::loadedChanged), when a key was just validated (keyBecameValid) and after every
// completed folder scan (ScanService::scanFinished). Without a loaded key retryPending() does nothing (rows stay
// pending; the next trigger retries). A trigger during a run queues one more run after it.
//
// Main thread only: requests are asynchronous, database writes happen here, image files are written by ImageCache on
// a worker. Never writes into a library folder (NFR-08). QML singleton `Matcher` (qml/registration).
class MatchService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(MatchProgress matchState READ matchState NOTIFY matchStateChanged FINAL)
    Q_PROPERTY(MatchProgress refreshState READ refreshState NOTIFY refreshStateChanged FINAL)

public:
    struct Options
    {
        // Interface language ("tr" | "en"); empty function: "en". The app passes LanguageManager's effective language.
        std::function<QString()> language;
        // Start runs on the triggers above. QML tests that script rows themselves turn this off.
        bool followTriggers = true;
    };

    MatchService(Database &database, TmdbClient &tmdb, ImageCache &images, TmdbKeyProvider &keys, ScanService *scans,
                 const Clock &clock, Options options, QObject *parent = nullptr);
    ~MatchService() override;

    MatchService(const MatchService &) = delete;
    MatchService &operator=(const MatchService &) = delete;
    MatchService(MatchService &&) = delete;
    MatchService &operator=(MatchService &&) = delete;

    // Starts a run over every pending row (see class comment); queued if one is running.
    Q_INVOKABLE void retryPending();

    // The files "Apply" binds together (US-020). Series: the episode files of the same series group; movie: the files
    // of the same movie with the same parsed title and year (copies). Otherwise only the file itself; empty if it is
    // gone.
    [[nodiscard]] QList<MediaFileRecord> filesToFix(qint64 fileId, bool series) const;
    // The file "Fix match" on a detail page stands for: of a movie / series made of several names, the one most likely
    // wrong (not fixed by hand yet, parsed without a year); 0 if the item has no file.
    [[nodiscard]] qint64 fileToFix(qint64 itemId, bool series) const;
    // `done` gets movies.id / series.id, always later (never before this returns) and not after cancelManualMatch().
    // false if another one is still being applied.
    bool applyManualMatch(qint64 fileId, bool series, int tmdbId,
                          std::function<void(const std::expected<qint64, Error> &)> done);
    // Drops the manual match being applied: the files stay as they are.
    void cancelManualMatch();
    // Language of titles and texts: "tr" | "en".
    [[nodiscard]] QString language() const;

    [[nodiscard]] MatchProgress matchState() const { return m_state; }
    [[nodiscard]] MatchProgress refreshState() const { return m_refresh; }
    [[nodiscard]] bool isIdle() const { return !m_state.running && !m_again; }

signals:
    void matchStateChanged();
    void refreshStateChanged();
    // Records were refreshed; at most once per kRefreshNotifyInterval while a refresh runs (runFinished ends it).
    void metadataRefreshed();
    // A run ended: `completed` false if it was stopped by a network problem (or the pending rows could not be read).
    // Also emitted (completed) by a run that found nothing pending.
    void runFinished(bool completed);
    // Files were bound by hand.
    void manualMatchApplied();

private:
    static constexpr std::chrono::milliseconds kRefreshNotifyInterval{1000};

    struct Job;
    struct SeriesWork;

    void startRun();
    void nextJob();
    void finishJob(const Job &job);
    void finishRun(bool completed);
    // Network problems stop the run; other errors skip the group. Returns true if the run was stopped.
    bool handleError(const Job &job, const Error &error, const char *step);
    void setState(const MatchProgress &state);
    void setRefreshState(const MatchProgress &state);
    // The jobs of a language refresh (none when everything is in `tag` already).
    [[nodiscard]] QList<std::shared_ptr<Job>> refreshJobs(const QString &language, const QString &tag) const;
    void runRefresh(const std::shared_ptr<Job> &job);

    void runMovie(const std::shared_ptr<Job> &job);
    void searchMovie(const std::shared_ptr<Job> &job, const QStringList &titles);
    void bindMovie(const std::shared_ptr<Job> &job, int tmdbId);
    void fetchMovie(const std::shared_ptr<Job> &job, int tmdbId);
    void storeMovie(const std::shared_ptr<Job> &job, const TmdbMovieDetails &details,
                    const std::optional<TmdbMovieDetails> &english);
    void runSeries(const std::shared_ptr<Job> &job);
    // The one series among `tmdbIds` that the library already has; 0 if none or several.
    [[nodiscard]] int knownSeries(const QList<int> &tmdbIds) const;
    void bindSeries(const std::shared_ptr<Job> &job, int tmdbId);
    void fetchSeries(const std::shared_ptr<SeriesWork> &work);
    void storeSeries(const std::shared_ptr<SeriesWork> &work, const TmdbTvDetails &details,
                     const std::optional<TmdbTvDetails> &english);
    void fetchSeasons(const std::shared_ptr<SeriesWork> &work);
    void storeEpisodes(const std::shared_ptr<SeriesWork> &work);
    void storeManualEpisodes(const SeriesWork &work);
    void storeRefreshedSeries(const SeriesWork &work);
    void finishManual(const Job &job, const std::optional<Error> &error = std::nullopt);
    // Removes movies / series no file belongs to any more, once nothing is being stored.
    void pruneWhenIdle();

    // Calls `then` once the genre list of `kind` in the current language is stored (requested at most once per
    // language and kind); on an error the job ends through handleError() instead.
    void ensureGenres(TmdbMediaKind kind, const std::shared_ptr<Job> &job, std::function<void()> then);
    // Genre ids of a record that exist in the genres table (stores names the list did not have).
    [[nodiscard]] QList<int> storeGenres(const QList<TmdbGenre> &genres, const QList<TmdbGenre> &english);
    // Automatic: problems are only logged. By hand: the first one is returned.
    std::expected<void, Error> markFiles(const Job &job, MatchUpdate update);

    Database &m_database;
    TmdbClient &m_tmdb;
    ImageCache &m_images;
    TmdbKeyProvider &m_keys;
    Options m_options;
    MediaFileRepository m_files;
    MetadataRepository m_metadata;

    QList<std::shared_ptr<Job>> m_jobs;
    qsizetype m_nextJob = 0;
    std::shared_ptr<Job> m_manual; // being applied by hand
    bool m_prune = false;
    QString m_language;   // "tr" | "en" of the current run
    bool m_again = false; // a trigger arrived during the run
    MatchProgress m_state;
    MatchProgress m_refresh;
    QTimer m_refreshNotify;
    QHash<QString, QSet<int>> m_genresLoaded; // "<kind>:<tag>" -> genre ids stored from genreList
};
