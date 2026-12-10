// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the library types (QML_FOREIGN pattern, T-046): FolderService, ScanService, MatchService
// (src/library) and the
// folder list model (src/ui) live in makara_services; only these registration structs belong to the Makara QML module.

#include "app/AppContext.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "ui/FolderListModel.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

// `Folders.model` (roles: folderId, name, diskName, absPath, status, identityMode, uuid, relPath, mountPoint, label,
// previousPath, lastScanAt, itemCount).
struct FolderListModelRegistration
{
    Q_GADGET
    QML_FOREIGN(FolderListModel)
    QML_NAMED_ELEMENT(FolderListModel)
    QML_UNCREATABLE("FolderListModel is provided by Folders.model")
};

// Singleton `Folders`: the AppContext's FolderService. There is none without an AppContext (main.cpp and the QML
// tests' TestAppContext always install one); create() then returns nullptr and the access fails with a QML error.
struct FoldersRegistration
{
    Q_GADGET
    QML_FOREIGN(FolderService)
    QML_NAMED_ELEMENT(Folders)
    QML_SINGLETON

public:
    static FolderService *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->folders(), QJSEngine::CppOwnership);
        return &context->folders();
    }
};

// `Scanner.scanState` (running, folderId, folderName, done, total, queued): read-only value type.
struct ScanStateRegistration
{
    Q_GADGET
    QML_FOREIGN(ScanState)
    QML_VALUE_TYPE(scanState)
};

// Singleton `Scanner`: the AppContext's ScanService (`scanState`, `scanFolder(id)`, `rescanAll()`, `scanFinished`).
// Like `Folders`, there is none without an AppContext.
struct ScannerRegistration
{
    Q_GADGET
    QML_FOREIGN(ScanService)
    QML_NAMED_ELEMENT(Scanner)
    QML_SINGLETON

public:
    static ScanService *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->scans(), QJSEngine::CppOwnership);
        return &context->scans();
    }
};

// `Matcher.matchState` (running, done, total): read-only value type (T-015).
struct MatchProgressRegistration
{
    Q_GADGET
    QML_FOREIGN(MatchProgress)
    QML_VALUE_TYPE(matchState)
};

// Singleton `Matcher`: the AppContext's MatchService (`matchState`, `retryPending()`). Like `Folders`, there is none
// without an AppContext.
struct MatcherRegistration
{
    Q_GADGET
    QML_FOREIGN(MatchService)
    QML_NAMED_ELEMENT(Matcher)
    QML_SINGLETON

public:
    static MatchService *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->matches(), QJSEngine::CppOwnership);
        return &context->matches();
    }
};
