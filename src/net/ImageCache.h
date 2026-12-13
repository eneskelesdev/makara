// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QFuture>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include <expected>
#include <optional>

class HttpClient;
class TmdbClient;

enum class ImageKind { Poster, Backdrop, Still };

// Local copy of TMDB images (US-004, US-021: shown offline; architecture assumption 5: kept in <data>/images, not in
// the cache directory). Layout: <imagesDir>/posters|backdrops|stills/<file>, where <file> is the TMDB file path
// without its leading slash ("/abc.jpg" -> "posters/abc.jpg"). Sizes: poster w342, backdrop w1280, still w300.
//
// - A TMDB path is only turned into a file name after localFileName() accepted it (one plain name of letters, digits,
//   '.', '_' and '-', not starting with '.'; no '/', "..", empty, ...): a hostile or broken path never leaves the
//   images directory (T-013 review). Anything else is InvalidArgument and nothing is requested.
// - An image already on disk is never downloaded again; concurrent fetches of the same file share one download.
// - The download runs on the main thread (HttpClient, no API key: the image server needs none); the file is written on
//   a worker thread (QtConcurrent, QSaveFile: never a half-written file). The destructor waits for running writes.
// - Never writes anywhere but below imagesDir (NFR-08). Main thread only.
class ImageCache : public QObject
{
    Q_OBJECT

public:
    // Path relative to imagesDir ("posters/abc.jpg"); empty when there was no image to fetch (empty TMDB path).
    using Result = std::expected<QString, Error>;

    ImageCache(HttpClient &http, TmdbClient &tmdb, QString imagesDir, QObject *parent = nullptr);
    ~ImageCache() override;

    ImageCache(const ImageCache &) = delete;
    ImageCache &operator=(const ImageCache &) = delete;
    ImageCache(ImageCache &&) = delete;
    ImageCache &operator=(ImageCache &&) = delete;

    [[nodiscard]] QString imagesDir() const { return m_imagesDir; }

    // "w342" / "w1280" / "w300".
    [[nodiscard]] static QString sizeFor(ImageKind kind);
    // "posters" / "backdrops" / "stills".
    [[nodiscard]] static QString folderFor(ImageKind kind);
    // The local file name of a TMDB file path ("/abc.jpg" -> "abc.jpg"), or nullopt if it is not a safe plain name.
    [[nodiscard]] static std::optional<QString> localFileName(const QString &tmdbPath);
    // folderFor(kind) + "/" + localFileName(); nullopt for an unsafe path.
    [[nodiscard]] static std::optional<QString> relativePath(ImageKind kind, const QString &tmdbPath);
    // imagesDir + "/" + relative.
    [[nodiscard]] QString absolutePath(const QString &relative) const;

    // Downloads the image unless it is on disk already (see class comment). Empty `tmdbPath`: ready result "".
    [[nodiscard]] QFuture<Result> fetch(ImageKind kind, const QString &tmdbPath);

private:
    HttpClient &m_http;
    TmdbClient &m_tmdb;
    QString m_imagesDir;
    QHash<QString, QFuture<Result>> m_inFlight; // by relative path
    QList<QFuture<Result>> m_writes;            // worker writes, waited for on destruction
};
