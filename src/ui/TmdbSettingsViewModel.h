// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>

class TmdbKeyProvider;

// View-model of Settings > TMDB and of Home's "no TMDB key" banner (S-08, S-02 #nokey; US-001). QML singleton
// `TmdbSettings` (qml/registration/UiRegistration.h). Exposes no key in full: only maskedKey ("••••abcd").
//
//   keySource: "none" | "settings" | "env"   (which key the app uses; Settings wins over MAKARA_TMDB_API_KEY)
//   state:     "idle" | "testing" | "verified" | "invalid" | "offline" | "failed"   (last saveAndTest())
//   keychainAvailable: false when secrets go to the owner-only file (ADR-007 notice)
class TmdbSettingsViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)
    Q_PROPERTY(bool hasKey READ hasKey NOTIFY keyChanged FINAL)
    Q_PROPERTY(QString keySource READ keySource NOTIFY keyChanged FINAL)
    Q_PROPERTY(QString maskedKey READ maskedKey NOTIFY keyChanged FINAL)
    Q_PROPERTY(QString environmentVariable READ environmentVariable CONSTANT FINAL)
    Q_PROPERTY(bool keychainAvailable READ keychainAvailable NOTIFY keychainAvailableChanged FINAL)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool removing READ removing NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool removeFailed READ removeFailed NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged FINAL)

public:
    explicit TmdbSettingsViewModel(TmdbKeyProvider &keys, QObject *parent = nullptr);

    [[nodiscard]] bool loaded() const;
    [[nodiscard]] bool hasKey() const;
    [[nodiscard]] QString keySource() const;
    // Mask of the key stored in Settings (the field's value); empty when none is stored (environment or no key).
    [[nodiscard]] QString maskedKey() const;
    [[nodiscard]] static QString environmentVariable();
    [[nodiscard]] bool keychainAvailable() const;
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] bool removing() const { return m_removing; }
    [[nodiscard]] bool removeFailed() const { return m_removeFailed; }
    Q_INVOKABLE void removeStoredKey();
    [[nodiscard]] bool busy() const { return m_removing || m_state == QLatin1String("testing"); }

    // Validates and stores `key` (TmdbKeyProvider::saveAndTest); state follows: testing -> verified | invalid |
    // offline | failed. Ignored while a test is running.
    Q_INVOKABLE void saveAndTest(const QString &key);
    // Back to "idle" (e.g. the user edits the field after a result).
    Q_INVOKABLE void resetState();

signals:
    void loadedChanged();
    void keyChanged();
    void keychainAvailableChanged();
    void stateChanged();
    // The key was stored (verified or offline): the field can be cleared, maskedKey shows it.
    void keySaved();

private:
    void setState(const QString &state);

    TmdbKeyProvider &m_keys;
    bool m_removing = false;
    bool m_removeFailed = false;
    QString m_state = QStringLiteral("idle");
};
