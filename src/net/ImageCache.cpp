// SPDX-License-Identifier: GPL-3.0-or-later
#include "ImageCache.h"

#include "HttpClient.h"
#include "NetLog.h"
#include "TmdbClient.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QtConcurrentRun>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxFileNameLength = 200;

// Worker thread: writes `body` to `absolute` (directory created if needed) atomically.
ImageCache::Result writeImage(const QString &absolute, const QString &relative, const QByteArray &body)
{
    if (body.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::ParseError, .detail = u"empty image body for "_s + relative});
    }
    const QFileInfo info(absolute);
    if (!QDir().mkpath(info.absolutePath())) {
        return std::unexpected(
            Error{.code = ErrorCode::IoError, .detail = u"cannot create directory "_s + info.absolutePath()});
    }
    QSaveFile file(absolute);
    if (!file.open(QIODevice::WriteOnly) || file.write(body) != body.size() || !file.commit()) {
        return std::unexpected(
            Error{.code = ErrorCode::IoError, .detail = u"cannot write "_s + absolute + u": "_s + file.errorString()});
    }
    return relative;
}

} // namespace

ImageCache::ImageCache(HttpClient &http, TmdbClient &tmdb, QString imagesDir, QObject *parent)
    : QObject(parent)
    , m_http(http)
    , m_tmdb(tmdb)
    , m_imagesDir(std::move(imagesDir))
{}

ImageCache::~ImageCache()
{
    for (QFuture<Result> &write : m_writes) {
        write.waitForFinished();
    }
}

QString ImageCache::sizeFor(ImageKind kind)
{
    switch (kind) {
    case ImageKind::Poster:
        return u"w342"_s;
    case ImageKind::Backdrop:
        return u"w1280"_s;
    case ImageKind::Still:
        break;
    }
    return u"w300"_s;
}

QString ImageCache::folderFor(ImageKind kind)
{
    switch (kind) {
    case ImageKind::Poster:
        return u"posters"_s;
    case ImageKind::Backdrop:
        return u"backdrops"_s;
    case ImageKind::Still:
        break;
    }
    return u"stills"_s;
}

std::optional<QString> ImageCache::localFileName(const QString &tmdbPath)
{
    // TMDB file paths are "/<name>.<ext>": exactly one leading slash, then a plain name.
    if (!tmdbPath.startsWith(u'/')) {
        return std::nullopt;
    }
    QString name = tmdbPath.mid(1);
    if (name.isEmpty() || name.size() > kMaxFileNameLength || name.startsWith(u'.')) {
        return std::nullopt;
    }
    for (const QChar c : name) {
        const char16_t u = c.unicode();
        const bool plain = (u >= u'a' && u <= u'z') || (u >= u'A' && u <= u'Z') || (u >= u'0' && u <= u'9') ||
                           u == u'.' || u == u'_' || u == u'-';
        if (!plain) {
            return std::nullopt;
        }
    }
    if (name.contains(u".."_s)) {
        return std::nullopt;
    }
    return name;
}

std::optional<QString> ImageCache::relativePath(ImageKind kind, const QString &tmdbPath)
{
    const auto name = localFileName(tmdbPath);
    if (!name) {
        return std::nullopt;
    }
    return folderFor(kind) + u'/' + *name;
}

QString ImageCache::absolutePath(const QString &relative) const
{
    return m_imagesDir + u'/' + relative;
}

QFuture<ImageCache::Result> ImageCache::fetch(ImageKind kind, const QString &tmdbPath)
{
    if (tmdbPath.isEmpty()) {
        return QtFuture::makeReadyValueFuture(Result(QString()));
    }
    const auto relative = relativePath(kind, tmdbPath);
    if (!relative) {
        Error error{.code = ErrorCode::InvalidArgument, .detail = u"unsafe TMDB image path: "_s + tmdbPath};
        qCWarning(lcNet).noquote() << error.detail;
        return QtFuture::makeReadyValueFuture(Result(std::unexpected(std::move(error))));
    }
    const QString absolute = absolutePath(*relative);
    if (QFileInfo(absolute).isFile()) {
        return QtFuture::makeReadyValueFuture(Result(*relative));
    }
    if (const auto running = m_inFlight.constFind(*relative); running != m_inFlight.cend()) {
        return *running;
    }

    // Finished writes are dropped from the list the destructor waits for.
    m_writes.removeIf([](const QFuture<Result> &write) { return write.isFinished(); });

    const QUrl url = m_tmdb.imageUrl(tmdbPath, sizeFor(kind));
    const QString &rel = *relative;
    QFuture<Result> future =
        m_http.get(HttpRequest{.url = url, .headers = {}, .secrets = {}})
            .then(this,
                  [this, absolute, rel](const HttpClient::Result &response) -> QFuture<Result> {
                      if (!response) {
                          return QtFuture::makeReadyValueFuture(Result(std::unexpected(response.error())));
                      }
                      QFuture<Result> write = QtConcurrent::run(writeImage, absolute, rel, response->body);
                      m_writes.append(write);
                      return write;
                  })
            .unwrap()
            .then(this, [this, rel](const Result &result) {
                m_inFlight.remove(rel);
                if (result) {
                    qCDebug(lcNet).noquote() << "image cached:" << rel;
                }
                return result;
            });
    m_inFlight.insert(rel, future);
    return future;
}
