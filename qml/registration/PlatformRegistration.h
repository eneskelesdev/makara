// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the platform singletons (QML_FOREIGN pattern, T-046): LanguageManager, Fmt and Motion live in
// makara_services (src/platform), so other services can use them; only these registration structs belong to the
// Makara QML module.

#include "platform/Fmt.h"
#include "platform/LanguageManager.h"
#include "platform/MotionPreference.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

// Singleton `LanguageManager`: the instance main.cpp / TestAppContext installed (LanguageManager::current()).
struct LanguageManagerRegistration
{
    Q_GADGET
    QML_FOREIGN(LanguageManager)
    QML_NAMED_ELEMENT(LanguageManager)
    QML_SINGLETON

public:
    static LanguageManager *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine)
    {
        return LanguageManager::create(qmlEngine, jsEngine);
    }
};

// Singleton `Fmt`: one formatter per engine, following the current LanguageManager.
struct FmtRegistration
{
    Q_GADGET
    QML_FOREIGN(Fmt)
    QML_NAMED_ELEMENT(Fmt)
    QML_SINGLETON

public:
    static Fmt *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine) { return Fmt::create(qmlEngine, jsEngine); }
};

// Singleton `Motion`: the system's reduce-motion choice (main.cpp's following instance, otherwise one per engine).
struct MotionRegistration
{
    Q_GADGET
    QML_FOREIGN(MotionPreference)
    QML_NAMED_ELEMENT(Motion)
    QML_SINGLETON

public:
    static MotionPreference *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine)
    {
        return MotionPreference::create(qmlEngine, jsEngine);
    }
};
