// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "net/OpenSubtitlesClient.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class Clock;
class Database;
class ExternalSubtitleService;
class OpenSubtitlesAccountService;

// Subtitles from OpenSubtitles for library files (US-027): what to search for, in which order the results come, and
// the download into the file's own copies (ExternalSubtitleService; nothing is written to the archive, NFR-08).
//
// Signs in with the stored account when there is no session yet, and once more when the session has ended. Main thread
// only; the video is hashed on a worker.
class OnlineSubtitleService : public QObject
{
    Q_OBJECT

public:
    template <typename T>
    using Result = OpenSubtitlesClient::Result<T>;

    // Everything must outlive the service.
    OnlineSubtitleService(Database &database, const Clock &clock, OpenSubtitlesClient &client,
                          OpenSubtitlesAccountService &account, ExternalSubtitleService &subtitles,
                          QObject *parent = nullptr);
    ~OnlineSubtitleService() override;

    OnlineSubtitleService(const OnlineSubtitleService &) = delete;
    OnlineSubtitleService &operator=(const OnlineSubtitleService &) = delete;
    OnlineSubtitleService(OnlineSubtitleService &&) = delete;
    OnlineSubtitleService &operator=(OnlineSubtitleService &&) = delete;

    // `languages`: ISO 639-1 codes, empty for all. `preferred`: the user's order, for the sorting. `filePath`: where
    // the file is now; one that cannot be read is searched for without its hash.
    [[nodiscard]] QFuture<Result<QList<OpenSubtitlesResult>>>
    search(qint64 fileId, const QString &filePath, const QStringList &languages, const QStringList &preferred);
    // Downloads a result and returns the path of its UTF-8 copy. A result that was downloaded for this file before is
    // not downloaded again. Uses up one of the day's downloads (OpenSubtitlesAccountService::quota()).
    [[nodiscard]] QFuture<Result<QString>> download(qint64 fileId, const OpenSubtitlesResult &result);

    // Made for exactly this file first, then by the user's languages (others after them), then by downloads.
    static void sort(QList<OpenSubtitlesResult> &results, const QStringList &preferred);
    // The service has Portuguese and Chinese only with a region: "pt" -> "pt-pt", "pt-br".
    [[nodiscard]] static QStringList serviceLanguages(const QStringList &languages);

private:
    // The matched title, else the name read from the path; without the hash.
    [[nodiscard]] OpenSubtitlesQuery queryFor(qint64 fileId, const QString &filePath) const;
    [[nodiscard]] QFuture<QString> hashOf(const QString &filePath);
    // Runs `call` with a session.
    template <typename T>
    [[nodiscard]] QFuture<Result<T>> signedIn(std::function<QFuture<Result<T>>()> call);
    template <typename T>
    [[nodiscard]] QFuture<Result<T>> afterSignIn(std::function<QFuture<Result<T>>()> call);

    Database &m_database;
    const Clock &m_clock;
    OpenSubtitlesClient &m_client;
    OpenSubtitlesAccountService &m_account;
    ExternalSubtitleService &m_subtitles;
    QString m_hashedPath; // the last hash, for another language
    QString m_hash;
};
