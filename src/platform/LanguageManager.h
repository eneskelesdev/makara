// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QLocale>
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>

class QJSEngine;
class QQmlEngine;
class QTranslator;

// Interface language (US-034, ADR-008). Loads the ID-based translators (English as the base, Turkish on top when
// selected, so a missing Turkish ID falls back to English) and retranslates the attached QML engines without a
// restart. The choice is stored in QSettings under ui/language ("system", "tr" or "en").
//
// QML (singleton registered by qml/registration/PlatformRegistration.h): `LanguageManager.language`,
// `.effectiveLanguage`, `.locale`, `.revision`, `LanguageManager.setLanguage("en")`. Bindings that format text in C++
// (Fmt) depend on `revision`, which grows on every change of `language` or `effectiveLanguage`.
class LanguageManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged FINAL)
    Q_PROPERTY(QString effectiveLanguage READ effectiveLanguage NOTIFY effectiveLanguageChanged FINAL)
    // Language the "system" choice resolves to on this machine (tr | en), whatever is selected.
    Q_PROPERTY(QString systemLanguage READ systemLanguage CONSTANT FINAL)
    Q_PROPERTY(QLocale locale READ locale NOTIFY effectiveLanguageChanged FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged FINAL)

public:
    struct Options
    {
        QString settingsFile;                               // INI file (AppPaths::settingsFile() in the app)
        QString translationsDir = QStringLiteral(":/i18n"); // holds makara_en.qm and makara_tr.qm
        QLocale systemLocale = QLocale::system();
    };

    explicit LanguageManager(Options options, QObject *parent = nullptr);
    ~LanguageManager() override;

    LanguageManager(const LanguageManager &) = delete;
    LanguageManager &operator=(const LanguageManager &) = delete;

    // "tr" for a Turkish locale, "en" for everything else (en_US, en_GB, de_DE, C, empty).
    [[nodiscard]] static QString languageForLocale(const QLocale &locale);
    [[nodiscard]] static QString languageForLocaleName(const QString &localeName);
    [[nodiscard]] static bool isSupportedLanguage(const QString &language); // "tr" or "en"

    [[nodiscard]] QString language() const;          // persisted choice: system | tr | en
    [[nodiscard]] QString effectiveLanguage() const; // tr | en
    [[nodiscard]] QString systemLanguage() const;    // tr | en, from the system locale (T-003 rule)
    [[nodiscard]] QLocale locale() const;            // tr_TR | en_US
    [[nodiscard]] int revision() const;

    // Name of a supported language in that language ("Türkçe", "English"; never translated, US-034); "" otherwise.
    Q_INVOKABLE QString nativeLanguageName(const QString &language) const;

    // Persists the choice ("system", "tr" or "en"; anything else is ignored) and applies it at once. Clears a
    // --lang session override.
    Q_INVOKABLE void setLanguage(const QString &language);

    // --lang=tr|en: applies the language for this run only; the stored setting is left unchanged.
    void setSessionOverride(const QString &language);

    // QML engines to retranslate on every change (QQmlEngine::retranslate()). Engines are tracked weakly.
    void attachEngine(QQmlEngine *engine);

    // The instance QML's singleton create() returns. main.cpp and TestAppContext install one before loading QML.
    [[nodiscard]] static LanguageManager *current();
    static void setCurrent(LanguageManager *manager);

    // QML singleton factory (PlatformRegistration.h): current(), or a fallback instance with the default settings
    // file when none is installed; attaches the engine for retranslation.
    static LanguageManager *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

signals:
    void languageChanged();
    void effectiveLanguageChanged();
    void revisionChanged();

private:
    void apply();
    [[nodiscard]] QString resolveEffective() const;
    void installTranslators(const QString &effective);
    void removeTranslators();

    Options m_options;
    QString m_language;
    QString m_override;
    QString m_effective;
    QLocale m_locale;
    int m_revision = 0;
    std::unique_ptr<QTranslator> m_baseTranslator;
    std::unique_ptr<QTranslator> m_overlayTranslator;
    QList<QPointer<QQmlEngine>> m_engines;
};
