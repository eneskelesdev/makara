// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the platform singletons (QML_FOREIGN pattern, T-046): LanguageManager and Fmt live in
// makara_services (src/platform), so other services can use them; only these registration structs belong to the
// Makara QML module.

#include "platform/Fmt.h"
#include "platform/LanguageManager.h"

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
