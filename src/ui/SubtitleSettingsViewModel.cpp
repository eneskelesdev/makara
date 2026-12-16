// SPDX-License-Identifier: GPL-3.0-or-later
#include "SubtitleSettingsViewModel.h"

#include "library/OpenSubtitlesAccountService.h"
#include "platform/LanguageManager.h"
#include "player/SubtitleLanguages.h"
#include "player/TrackNames.h"

#include <QCollator>
#include <QLocale>
#include <QVariantMap>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QString stateName(OpenSubtitlesAccountService::SaveOutcome outcome)
{
    using Outcome = OpenSubtitlesAccountService::SaveOutcome;
    switch (outcome) {
    case Outcome::SignedIn:
        return u"signedIn"_s;
    case Outcome::InvalidCredentials:
        return u"badCredentials"_s;
    case Outcome::InvalidApiKey:
        return u"badKey"_s;
    case Outcome::Offline:
        return u"offline"_s;
    case Outcome::ServiceError:
        return u"serviceError"_s;
    case Outcome::StoreFailed:
        break;
    }
    return u"failed"_s;
}

} // namespace

SubtitleSettingsViewModel::SubtitleSettingsViewModel(OpenSubtitlesAccountService &account, const QString &settingsFile,
                                                     QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_settings(settingsFile, QSettings::IniFormat)
    , m_languages(SubtitleLanguages::load(m_settings))
{
    connect(&m_account, &OpenSubtitlesAccountService::accountChanged, this, &SubtitleSettingsViewModel::accountChanged);
    connect(&m_account, &OpenSubtitlesAccountService::storageChanged, this,
            &SubtitleSettingsViewModel::keychainAvailableChanged);
}

QString SubtitleSettingsViewModel::languageName(const QString &code) const
{
    return TrackNames::language(code);
}

QVariantList SubtitleSettingsViewModel::addableLanguages() const
{
    QList<std::pair<QString, QString>> languages; // name, code
    for (const QString &code : TrackNames::knownLanguages()) {
        if (!m_languages.contains(code)) {
            languages.append({TrackNames::language(code), code});
        }
    }
    const LanguageManager *manager = LanguageManager::current();
    const QCollator collator(QLocale(manager ? manager->effectiveLanguage() : u"en"_s));
    std::ranges::sort(languages, [&](const auto &a, const auto &b) { return collator.compare(a.first, b.first) < 0; });
    QVariantList result;
    for (const auto &[name, code] : std::as_const(languages)) {
        result.append(QVariantMap{{u"code"_s, code}, {u"name"_s, name}});
    }
    return result;
}

void SubtitleSettingsViewModel::addLanguage(const QString &code)
{
    const QString known = TrackNames::languageCode(code);
    if (!known.isEmpty() && !m_languages.contains(known)) {
        setLanguages(m_languages + QStringList{known});
    }
}

void SubtitleSettingsViewModel::removeLanguage(int index)
{
    if (index < 0 || index >= m_languages.size() || m_languages.size() == 1) {
        return;
    }
    QStringList languages = m_languages;
    languages.removeAt(index);
    setLanguages(languages);
}

void SubtitleSettingsViewModel::moveLanguage(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_languages.size() || to >= m_languages.size()) {
        return;
    }
    QStringList languages = m_languages;
    languages.move(from, to);
    setLanguages(languages);
}

void SubtitleSettingsViewModel::setLanguages(const QStringList &languages)
{
    m_languages = languages;
    SubtitleLanguages::save(m_settings, languages);
    emit languagesChanged();
}

bool SubtitleSettingsViewModel::hasAccount() const
{
    return m_account.hasAccount();
}

bool SubtitleSettingsViewModel::hasStoredDetails() const
{
    return m_account.hasStoredDetails();
}

QString SubtitleSettingsViewModel::maskedKey() const
{
    return m_account.maskedApiKey();
}

QString SubtitleSettingsViewModel::username() const
{
    return m_account.username();
}

bool SubtitleSettingsViewModel::hasPassword() const
{
    return m_account.hasPassword();
}

bool SubtitleSettingsViewModel::keychainAvailable() const
{
    return m_account.storage() != SecretStore::Storage::File;
}

void SubtitleSettingsViewModel::saveAndTest(const QString &apiKey, const QString &username, const QString &password)
{
    if (busy()) {
        return;
    }
    setState(u"testing"_s);
    m_account.saveAndTest({.apiKey = apiKey, .username = username, .password = password})
        .then(this, [this](const OpenSubtitlesAccountService::SaveResult &result) {
            setState(stateName(result.outcome), result.remainingDownloads.value_or(-1));
            if (result.outcome == OpenSubtitlesAccountService::SaveOutcome::SignedIn) {
                emit accountSaved();
            }
        });
}

void SubtitleSettingsViewModel::removeAccount()
{
    if (busy() || !hasStoredDetails()) {
        return;
    }
    m_removeFailed = false;
    m_removing = true;
    emit stateChanged();
    m_account.remove().then(this, [this](bool removed) {
        m_removing = false;
        m_removeFailed = !removed;
        if (removed) {
            m_state = u"idle"_s;
            m_remaining = -1;
        }
        emit stateChanged();
    });
}

void SubtitleSettingsViewModel::resetState()
{
    if (!busy()) {
        setState(u"idle"_s);
    }
}

void SubtitleSettingsViewModel::setState(const QString &state, int remaining)
{
    if (m_state != state || m_remaining != remaining || m_removeFailed) {
        m_removeFailed = false;
        m_state = state;
        m_remaining = remaining;
        emit stateChanged();
    }
}
