// SPDX-License-Identifier: GPL-3.0-or-later
#include "LanguageManager.h"

#include "platform/AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QQmlEngine>
#include <QSettings>
#include <QTranslator>

#include <utility>

Q_LOGGING_CATEGORY(lcI18n, "makara.i18n")

namespace {
const QString kSettingsKey = QStringLiteral("ui/language");
const QString kSystem = QStringLiteral("system");
const QString kTurkish = QStringLiteral("tr");
const QString kEnglish = QStringLiteral("en");

LanguageManager *s_current = nullptr;

QLocale localeFor(const QString &effective)
{
    return effective == kTurkish ? QLocale(QLocale::Turkish, QLocale::Turkey)
                                 : QLocale(QLocale::English, QLocale::UnitedStates);
}
} // namespace

LanguageManager::LanguageManager(Options options, QObject *parent)
    : QObject(parent)
    , m_options(std::move(options))
{
    const QSettings settings(m_options.settingsFile, QSettings::IniFormat);
    const QString stored = settings.value(kSettingsKey, kSystem).toString();
    m_language = (stored == kSystem || isSupportedLanguage(stored)) ? stored : kSystem;
    if (m_language != stored) {
        qCWarning(lcI18n) << "ignoring unknown ui/language value" << stored;
    }
    apply();
}

LanguageManager::~LanguageManager()
{
    removeTranslators();
    if (s_current == this) {
        s_current = nullptr;
    }
}

QString LanguageManager::languageForLocale(const QLocale &locale)
{
    return locale.language() == QLocale::Turkish ? kTurkish : kEnglish;
}

QString LanguageManager::languageForLocaleName(const QString &localeName)
{
    if (localeName.isEmpty()) {
        return kEnglish;
    }
    return languageForLocale(QLocale(localeName));
}

bool LanguageManager::isSupportedLanguage(const QString &language)
{
    return language == kTurkish || language == kEnglish;
}

QString LanguageManager::language() const
{
    return m_language;
}

QString LanguageManager::effectiveLanguage() const
{
    return m_effective;
}

QString LanguageManager::systemLanguage() const
{
    return languageForLocale(m_options.systemLocale);
}

QString LanguageManager::nativeLanguageName(const QString &language) const
{
    if (language == kTurkish) {
        return QStringLiteral("Türkçe");
    }
    if (language == kEnglish) {
        return QStringLiteral("English");
    }
    return {};
}

QLocale LanguageManager::locale() const
{
    return m_locale;
}

int LanguageManager::revision() const
{
    return m_revision;
}

void LanguageManager::setLanguage(const QString &language)
{
    if (language != kSystem && !isSupportedLanguage(language)) {
        qCWarning(lcI18n) << "unsupported language" << language;
        return;
    }
    QSettings settings(m_options.settingsFile, QSettings::IniFormat);
    settings.setValue(kSettingsKey, language);
    settings.sync();

    const bool changed = m_language != language;
    const int revisionBefore = m_revision;
    m_language = language;
    m_override.clear();
    if (changed) {
        emit languageChanged();
    }
    apply();
    if (changed && m_revision == revisionBefore) {
        // Same effective language (e.g. "system" -> "tr" on a Turkish system): nothing to retranslate, but the
        // revision still marks the change.
        ++m_revision;
        emit revisionChanged();
    }
}

void LanguageManager::setSessionOverride(const QString &language)
{
    if (!isSupportedLanguage(language)) {
        qCWarning(lcI18n) << "unsupported language override" << language;
        return;
    }
    m_override = language;
    apply();
}

void LanguageManager::attachEngine(QQmlEngine *engine)
{
    if (engine != nullptr && !m_engines.contains(engine)) {
        m_engines.append(engine);
    }
}

LanguageManager *LanguageManager::current()
{
    return s_current;
}

void LanguageManager::setCurrent(LanguageManager *manager)
{
    s_current = manager;
}

LanguageManager *LanguageManager::create(QQmlEngine *qmlEngine, QJSEngine * /*jsEngine*/)
{
    if (s_current == nullptr) {
        // Safety net for QML hosts that did not install an instance (main.cpp and TestAppContext do).
        qCWarning(lcI18n) << "no LanguageManager installed; creating one for" << AppPaths::settingsFile();
        s_current = new LanguageManager({.settingsFile = AppPaths::settingsFile()}, QCoreApplication::instance());
    }
    QJSEngine::setObjectOwnership(s_current, QJSEngine::CppOwnership);
    s_current->attachEngine(qmlEngine);
    return s_current;
}

QString LanguageManager::resolveEffective() const
{
    if (!m_override.isEmpty()) {
        return m_override;
    }
    if (isSupportedLanguage(m_language)) {
        return m_language;
    }
    return systemLanguage();
}

void LanguageManager::apply()
{
    const QString effective = resolveEffective();
    if (effective == m_effective && m_baseTranslator) {
        return;
    }
    installTranslators(effective);
    m_effective = effective;
    m_locale = localeFor(effective);
    QLocale::setDefault(m_locale);
    ++m_revision;
    qCInfo(lcI18n).noquote() << QStringLiteral("interface language %1 (setting: %2%3)")
                                    .arg(m_effective, m_language,
                                         m_override.isEmpty() ? QString() : QStringLiteral(", --lang=") + m_override);

    for (const QPointer<QQmlEngine> &engine : std::as_const(m_engines)) {
        if (engine) {
            engine->retranslate();
        }
    }
    emit effectiveLanguageChanged();
    emit revisionChanged();
}

void LanguageManager::installTranslators(const QString &effective)
{
    removeTranslators();
    const QDir dir(m_options.translationsDir);

    // Lookups go from the most recently installed translator to the oldest: install English first so that it is the
    // fallback for IDs the Turkish catalog lacks.
    auto base = std::make_unique<QTranslator>();
    if (base->load(dir.filePath(QStringLiteral("makara_en.qm")))) {
        QCoreApplication::installTranslator(base.get());
        m_baseTranslator = std::move(base);
    } else {
        qCCritical(lcI18n) << "cannot load English translations from" << m_options.translationsDir;
        m_baseTranslator = std::make_unique<QTranslator>(); // marks the manager as initialised
    }

    if (effective != kEnglish) {
        auto overlay = std::make_unique<QTranslator>();
        const QString file = dir.filePath(QStringLiteral("makara_%1.qm").arg(effective));
        if (overlay->load(file)) {
            QCoreApplication::installTranslator(overlay.get());
            m_overlayTranslator = std::move(overlay);
        } else {
            qCWarning(lcI18n) << "cannot load" << file << "- falling back to English";
        }
    }
}

void LanguageManager::removeTranslators()
{
    if (m_overlayTranslator) {
        QCoreApplication::removeTranslator(m_overlayTranslator.get());
        m_overlayTranslator.reset();
    }
    if (m_baseTranslator) {
        QCoreApplication::removeTranslator(m_baseTranslator.get());
        m_baseTranslator.reset();
    }
}
