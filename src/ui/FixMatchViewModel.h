// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

struct Error;
class MatchService;
class Router;
class TmdbClient;
class TmdbKeyProvider;

// The "Fix match" dialog (S-07, US-020; QML singleton `FixMatch`): the file or item to fix, the TMDB search and
// "Apply" (MatchService::applyManualMatch). open*() fills the form from what the file name was read as and emits
// opened(); the dialog shows itself then. Closing it at any time before applied() changes nothing. Main thread only.
class FixMatchViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString fileName READ fileName NOTIFY opened FINAL)
    Q_PROPERTY(QString title READ title NOTIFY opened FINAL)
    Q_PROPERTY(QString year READ year NOTIFY opened FINAL) // "" = none
    // Movie / TV show. Changing it drops the results.
    Q_PROPERTY(bool series READ series WRITE setSeries NOTIFY seriesChanged FINAL)
    // Episode files a chosen show is applied to (the whole series group).
    Q_PROPERTY(int episodeCount READ episodeCount NOTIFY opened FINAL)
    // "idle" | "searching" | "results" | "none" | "applying"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    // Why the last search or "Apply" failed: "" | "key" (missing or rejected) | "net".
    Q_PROPERTY(QString error READ error NOTIFY stateChanged FINAL)
    // At most kMaxResults of { tmdbId, title, year, overview, poster (URL, may be empty) }.
    Q_PROPERTY(QVariantList results READ results NOTIFY stateChanged FINAL)

public:
    static constexpr int kMaxResults = 20;

    FixMatchViewModel(MatchService &matches, TmdbClient &tmdb, TmdbKeyProvider &keys, Router &router,
                      QObject *parent = nullptr);

    [[nodiscard]] QString fileName() const { return m_fileName; }
    [[nodiscard]] QString title() const { return m_title; }
    [[nodiscard]] QString year() const { return m_year; }
    [[nodiscard]] bool series() const { return m_series; }
    void setSeries(bool series);
    [[nodiscard]] int episodeCount() const { return m_episodeCount; }
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QVariantList results() const { return m_results; }

    // false if the file / item is gone.
    Q_INVOKABLE bool openFile(qint64 fileId);
    Q_INVOKABLE bool openItem(qint64 itemId, bool series);
    // `year`: "" or four digits. Nothing happens with a blank title or while applying.
    Q_INVOKABLE void search(const QString &title, const QString &year);
    // Binds the file (a show: its series group) to one of the results. A detail page on top is replaced by the new
    // item's.
    Q_INVOKABLE void apply(int tmdbId);
    // The dialog closed: forgets the search, drops an "Apply" that is still being fetched.
    Q_INVOKABLE void close();

signals:
    void opened();
    void seriesChanged();
    void stateChanged();
    void applied();

private:
    void setState(const QString &state, const QString &error = {});
    void fail(const Error &error, const QString &state);

    MatchService &m_matches;
    TmdbClient &m_tmdb;
    TmdbKeyProvider &m_keys;
    Router &m_router;

    qint64 m_fileId = 0;
    QString m_fileName;
    QString m_title;
    QString m_year;
    bool m_series = false;
    int m_episodeCount = 0;
    QString m_state = QStringLiteral("idle");
    QString m_error;
    QVariantList m_results;
    int m_request = 0; // answers of older searches are ignored
};
