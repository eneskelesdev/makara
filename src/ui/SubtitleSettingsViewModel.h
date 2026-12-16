// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariantList>

class OpenSubtitlesAccountService;

// View-model of Settings > Subtitles (S-08; US-013, US-026): the order of the subtitle languages and the OpenSubtitles
// account. QML singleton `SubtitleSettings` (qml/registration/UiRegistration.h). Exposes the API key only as its mask
// and the password not at all.
//
//   languages: ISO 639-1 codes in order of preference, never empty (SubtitleLanguages); a change is stored at once and
//              used from the next opened file on
//   state:     "idle" | "testing" | "signedIn" | "badCredentials" | "badKey" | "offline" | "serviceError" | "failed"
//              (last saveAndTest(); failed: the store could not keep the details)
//   remainingDownloads: today's downloads left, known in state "signedIn"; -1 if the service did not tell
class SubtitleSettingsViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList languages READ languages NOTIFY languagesChanged FINAL)
    Q_PROPERTY(bool hasAccount READ hasAccount NOTIFY accountChanged FINAL)
    Q_PROPERTY(bool hasStoredDetails READ hasStoredDetails NOTIFY accountChanged FINAL)
    Q_PROPERTY(QString maskedKey READ maskedKey NOTIFY accountChanged FINAL)
    Q_PROPERTY(QString username READ username NOTIFY accountChanged FINAL)
    Q_PROPERTY(bool hasPassword READ hasPassword NOTIFY accountChanged FINAL)
    Q_PROPERTY(bool keychainAvailable READ keychainAvailable NOTIFY keychainAvailableChanged FINAL)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(int remainingDownloads READ remainingDownloads NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool removing READ removing NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool removeFailed READ removeFailed NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged FINAL)

public:
    SubtitleSettingsViewModel(OpenSubtitlesAccountService &account, const QString &settingsFile,
                              QObject *parent = nullptr);

    [[nodiscard]] QStringList languages() const { return m_languages; }
    // Name of a language in the interface language.
    Q_INVOKABLE [[nodiscard]] QString languageName(const QString &code) const;
    // The languages that are not in the order yet: [{ code, name }], sorted by name in the interface language.
    Q_INVOKABLE [[nodiscard]] QVariantList addableLanguages() const;
    Q_INVOKABLE void addLanguage(const QString &code);
    // The last language stays.
    Q_INVOKABLE void removeLanguage(int index);
    Q_INVOKABLE void moveLanguage(int from, int to);

    [[nodiscard]] bool hasAccount() const;
    [[nodiscard]] bool hasStoredDetails() const;
    [[nodiscard]] QString maskedKey() const;
    [[nodiscard]] QString username() const;
    [[nodiscard]] bool hasPassword() const;
    [[nodiscard]] bool keychainAvailable() const;
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] int remainingDownloads() const { return m_remaining; }
    [[nodiscard]] bool removing() const { return m_removing; }
    [[nodiscard]] bool removeFailed() const { return m_removeFailed; }
    [[nodiscard]] bool busy() const { return m_removing || m_state == QLatin1String("testing"); }

    // Signs in with the details and stores them if that worked; an empty one stands for the stored value. Ignored while
    // busy.
    Q_INVOKABLE void saveAndTest(const QString &apiKey, const QString &username, const QString &password);
    Q_INVOKABLE void removeAccount();
    // Back to "idle" (e.g. the user edits a field after a result).
    Q_INVOKABLE void resetState();

signals:
    void languagesChanged();
    void accountChanged();
    void keychainAvailableChanged();
    void stateChanged();
    // The details were stored: the fields can be cleared.
    void accountSaved();

private:
    void setLanguages(const QStringList &languages);
    void setState(const QString &state, int remaining = -1);

    OpenSubtitlesAccountService &m_account;
    QSettings m_settings;
    QStringList m_languages;
    QString m_state = QStringLiteral("idle");
    int m_remaining = -1;
    bool m_removing = false;
    bool m_removeFailed = false;
};
