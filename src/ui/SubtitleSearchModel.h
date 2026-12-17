// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "net/OpenSubtitlesClient.h"

#include <QAbstractListModel>
#include <QList>
#include <QSettings>
#include <QString>
#include <QStringList>

class Clock;
class ExternalSubtitleService;
class OnlineSubtitleService;
class OpenSubtitlesAccountService;
class PlayerController;

// The player's "Search subtitles online" panel (S-06, US-027; QML singleton `SubtitleSearch`): the results for the file
// `Player` plays, their language filter and the download. Playback goes on whatever happens here.
//
//   state: "idle" | "searching" | "results" | "empty" | "error" (no connection, no answer, service error) |
//          "auth" (sign-in refused) | "noAccount"
//   filter: "" (the languages of Settings > Subtitles) | "all" | an ISO 639-1 code
//   quotaFull: the day's downloads are used up; quotaResetAt: when that ends (seconds since the epoch), 0 if unknown
//   allowedDownloads, remainingDownloads: -1 if unknown
class SubtitleSearchModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QStringList preferredLanguages READ preferredLanguages NOTIFY filterChanged FINAL)
    Q_PROPERTY(bool quotaFull READ quotaFull NOTIFY quotaChanged FINAL)
    Q_PROPERTY(qint64 quotaResetAt READ quotaResetAt NOTIFY quotaChanged FINAL)
    Q_PROPERTY(int allowedDownloads READ allowedDownloads NOTIFY quotaChanged FINAL)
    Q_PROPERTY(int remainingDownloads READ remainingDownloads NOTIFY quotaChanged FINAL)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged FINAL)
    Q_PROPERTY(bool downloadFailed READ downloadFailed NOTIFY downloadChanged FINAL)

public:
    enum Role {
        NameRole = Qt::UserRole + 1, // file or release name
        LanguageRole,                // "Türkçe"
        DownloadsRole,
        HashMatchRole,  // made for exactly this file
        DownloadedRole, // this file has it already: no download is used up
        BusyRole,       // being downloaded
    };

    // Everything must outlive the model. `settingsFile`: the subtitle languages.
    SubtitleSearchModel(OnlineSubtitleService &service, OpenSubtitlesAccountService &account,
                        ExternalSubtitleService &subtitles, PlayerController &player, const Clock &clock,
                        const QString &settingsFile, QObject *parent = nullptr);
    ~SubtitleSearchModel() override;

    SubtitleSearchModel(const SubtitleSearchModel &) = delete;
    SubtitleSearchModel &operator=(const SubtitleSearchModel &) = delete;
    SubtitleSearchModel(SubtitleSearchModel &&) = delete;
    SubtitleSearchModel &operator=(SubtitleSearchModel &&) = delete;

    // The panel opens: searches in the preferred languages.
    Q_INVOKABLE void begin();
    // The same search again ("Try again").
    Q_INVOKABLE void search();
    // The panel closes: results that are still on their way are dropped, a running download is finished.
    Q_INVOKABLE void end();
    // One at a time; `downloaded` when the subtitle is there.
    Q_INVOKABLE void download(int row);
    Q_INVOKABLE void retryDownload();
    // "tr" -> "Türkçe"
    Q_INVOKABLE [[nodiscard]] QString languageName(const QString &code) const;

    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    [[nodiscard]] QStringList preferredLanguages() const { return m_preferred; }
    [[nodiscard]] bool quotaFull() const { return m_quotaFull; }
    [[nodiscard]] qint64 quotaResetAt() const { return m_quotaResetAt; }
    [[nodiscard]] int allowedDownloads() const;
    [[nodiscard]] int remainingDownloads() const;
    [[nodiscard]] bool downloading() const { return m_downloadingId != 0; }
    [[nodiscard]] bool downloadFailed() const { return m_failed.fileId != 0; }

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

signals:
    void stateChanged();
    void filterChanged();
    void quotaChanged();
    void downloadChanged();
    // The subtitle is in the file's list and shown.
    void downloaded();

private:
    void setState(const QString &state);
    void setResults(const QList<OpenSubtitlesResult> &results);
    void showError(const OpenSubtitlesError &error);
    void start(const OpenSubtitlesResult &result);
    void finishDownload(qint64 fileId, const OpenSubtitlesResult &result,
                        const OpenSubtitlesClient::Result<QString> &copy, bool hadCopy);
    void refreshRows();

    OnlineSubtitleService &m_service;
    OpenSubtitlesAccountService &m_account;
    ExternalSubtitleService &m_subtitles;
    PlayerController &m_player;
    const Clock &m_clock;
    QSettings m_settings;
    QList<OpenSubtitlesResult> m_results;
    QString m_state = QStringLiteral("idle");
    QString m_filter;
    QStringList m_preferred;
    bool m_quotaFull = false;
    qint64 m_quotaResetAt = 0;
    qint64 m_downloadingId = 0;   // OpenSubtitles file id
    OpenSubtitlesResult m_failed; // the download that did not work
    qint64 m_fileId = 0;          // library file of the search
    quint64 m_searchNumber = 0;   // answers of earlier searches are dropped
};
