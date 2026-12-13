// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbSettingsViewModel.h"

#include "library/TmdbKeyProvider.h"

using namespace Qt::StringLiterals;

TmdbSettingsViewModel::TmdbSettingsViewModel(TmdbKeyProvider &keys, QObject *parent)
    : QObject(parent)
    , m_keys(keys)
{
    connect(&m_keys, &TmdbKeyProvider::loadedChanged, this, &TmdbSettingsViewModel::loadedChanged);
    connect(&m_keys, &TmdbKeyProvider::keyChanged, this, &TmdbSettingsViewModel::keyChanged);
    connect(&m_keys, &TmdbKeyProvider::storageChanged, this, &TmdbSettingsViewModel::keychainAvailableChanged);
}

bool TmdbSettingsViewModel::loaded() const
{
    return m_keys.isLoaded();
}

bool TmdbSettingsViewModel::hasKey() const
{
    return m_keys.hasKey();
}

QString TmdbSettingsViewModel::keySource() const
{
    switch (m_keys.source()) {
    case TmdbKeyProvider::Source::Settings:
        return u"settings"_s;
    case TmdbKeyProvider::Source::Environment:
        return u"env"_s;
    case TmdbKeyProvider::Source::None:
        break;
    }
    return u"none"_s;
}

QString TmdbSettingsViewModel::maskedKey() const
{
    return m_keys.maskedStoredKey();
}

QString TmdbSettingsViewModel::environmentVariable()
{
    return QString::fromLatin1(TmdbKeyProvider::kEnvironmentVariable);
}

bool TmdbSettingsViewModel::keychainAvailable() const
{
    return m_keys.storage() != SecretStore::Storage::File;
}

void TmdbSettingsViewModel::saveAndTest(const QString &key)
{
    if (busy()) {
        return;
    }
    setState(u"testing"_s);
    m_keys.saveAndTest(key).then(this, [this](TmdbKeyProvider::SaveOutcome outcome) {
        switch (outcome) {
        case TmdbKeyProvider::SaveOutcome::Verified:
            setState(u"verified"_s);
            emit keySaved();
            return;
        case TmdbKeyProvider::SaveOutcome::SavedUnverified:
            setState(u"offline"_s);
            emit keySaved();
            return;
        case TmdbKeyProvider::SaveOutcome::Invalid:
            setState(u"invalid"_s);
            return;
        case TmdbKeyProvider::SaveOutcome::StoreFailed:
            setState(u"failed"_s);
            return;
        }
    });
}

void TmdbSettingsViewModel::removeStoredKey()
{
    if (busy() || m_keys.source() != TmdbKeyProvider::Source::Settings) {
        return;
    }
    m_removeFailed = false;
    m_removing = true;
    emit stateChanged();
    m_keys.removeStoredKey().then(this, [this](bool removed) {
        m_removing = false;
        m_removeFailed = !removed;
        if (removed) {
            m_state = u"idle"_s;
        }
        emit stateChanged();
    });
}

void TmdbSettingsViewModel::resetState()
{
    if (!busy()) {
        setState(u"idle"_s);
    }
}

void TmdbSettingsViewModel::setState(const QString &state)
{
    if (m_state != state || m_removeFailed) {
        m_removeFailed = false;
        m_state = state;
        emit stateChanged();
    }
}
