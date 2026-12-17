// SPDX-License-Identifier: GPL-3.0-or-later
#include "NextEpisodeController.h"

#include "library/FolderService.h"
#include "platform/FileSystemProbe.h"
#include "player/PlayerController.h"
#include "ui/LibraryPresentation.h"
#include "ui/PlayGate.h"
#include "ui/UiLog.h"

#include <QDir>

#include <utility>

namespace {
const QString kAutoplayKey = QStringLiteral("player/autoplayNextEpisode");
} // namespace

NextEpisodeController::NextEpisodeController(Database &database, FolderService &folders, const FileSystemProbe &probe,
                                             PlayerController &player, PlayGate &gate, const QString &settingsFile,
                                             QString imagesDir, Options options, QObject *parent)
    : QObject(parent)
    , m_queries(database)
    , m_folders(folders)
    , m_probe(probe)
    , m_player(player)
    , m_gate(gate)
    , m_settings(settingsFile, QSettings::IniFormat)
    , m_imagesDir(std::move(imagesDir))
    , m_options(options)
    , m_autoplay(m_settings.value(kAutoplayKey, true).toBool())
{
    m_timer.setInterval(options.tick);
    connect(&m_timer, &QTimer::timeout, this, &NextEpisodeController::onTick);
    connect(&player, &PlayerController::finished, this, &NextEpisodeController::onFinished);
    // The page was left, or another file was opened.
    connect(&player, &PlayerController::fileChanged, this, &NextEpisodeController::clear);
    connect(&folders, &FolderService::foldersChanged, this, [this] {
        if (waiting() && !isThere(m_next)) {
            cancel();
        }
    });
}

void NextEpisodeController::setAutoplay(bool autoplay)
{
    if (m_autoplay == autoplay) {
        return;
    }
    m_autoplay = autoplay;
    m_settings.setValue(kAutoplayKey, autoplay);
    emit autoplayChanged();
}

QString NextEpisodeController::stillUrl() const
{
    return LibraryPresentation::imageUrl(m_imagesDir, m_next.stillFile);
}

void NextEpisodeController::onFinished()
{
    const std::optional<EpisodeRow> next = findNext();
    if (!next) {
        emit closeRequested();
        return;
    }
    m_next = *next;
    m_secondsLeft = m_options.seconds;
    m_timer.start();
    emit secondsLeftChanged();
    emit waitingChanged();
}

std::optional<EpisodeRow> NextEpisodeController::findNext() const
{
    if (!m_autoplay || m_player.fileId() <= 0) {
        return std::nullopt;
    }
    const auto next = m_queries.episodeAfter(m_player.fileId(), LibraryPresentation::onlineFolders(m_folders));
    if (!next) {
        qCWarning(lcUi) << "cannot read the next episode:" << next.error().detail;
        return std::nullopt;
    }
    return *next && isThere(**next) ? *next : std::nullopt;
}

bool NextEpisodeController::isThere(const EpisodeRow &episode) const
{
    const std::optional<FolderInfo> folder = m_folders.folder(episode.folderId);
    return folder && folder->status == FolderStatus::Online &&
           m_probe.exists(QDir(folder->absPath).filePath(episode.relPath));
}

void NextEpisodeController::onTick()
{
    --m_secondsLeft;
    emit secondsLeftChanged();
    if (m_secondsLeft <= 0) {
        playNow();
    }
}

void NextEpisodeController::playNow()
{
    if (!waiting()) {
        return;
    }
    if (!isThere(m_next)) {
        cancel();
        return;
    }
    const EpisodeRow next = clear();
    if (!m_gate.play({.fileId = next.fileId, .folderId = next.folderId, .relPath = next.relPath}, 0.0)) {
        emit closeRequested();
    }
}

void NextEpisodeController::cancel()
{
    if (waiting()) {
        clear();
        emit closeRequested();
    }
}

EpisodeRow NextEpisodeController::clear()
{
    m_timer.stop();
    EpisodeRow next = std::exchange(m_next, {});
    if (next.fileId > 0) {
        emit waitingChanged();
    }
    return next;
}
