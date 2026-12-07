// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the view-model types (QML_FOREIGN pattern, T-046): the classes live in makara_services (src/ui).

#include "ui/LaunchContext.h"
#include "ui/PlayerPageModel.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

struct PlayerPageModelRegistration
{
    Q_GADGET
    QML_FOREIGN(PlayerPageModel)
    QML_NAMED_ELEMENT(PlayerPageModel)
};

// Singleton `Launch`: the LaunchContext main.cpp installed, or an empty one (QML tests, tools).
struct LaunchRegistration
{
    Q_GADGET
    QML_FOREIGN(LaunchContext)
    QML_NAMED_ELEMENT(Launch)
    QML_SINGLETON

public:
    static LaunchContext *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        if (LaunchContext *context = LaunchContext::current()) {
            QJSEngine::setObjectOwnership(context, QJSEngine::CppOwnership);
            return context;
        }
        return new LaunchContext(); // owned by the QML engine
    }
};
