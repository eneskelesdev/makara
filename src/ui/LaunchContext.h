// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

class PlayerEngine;

// What this run was started with, for QML (singleton `Launch`, qml/registration/UiRegistration.h): the video file from
// the command line, and the hand-over of the player page's engine to C++ observers (--diag-run, DiagRun).
//
//     Main.qml:        FileOpener.openPath(Launch.initialFile)
//     PlayerPage:      Component.onCompleted: Launch.attachPlayer(engine)   // before the file is loaded
//
// main.cpp installs the instance (setCurrent) before QML is loaded; without one (tests) the QML singleton is an
// empty instance owned by the engine.
class LaunchContext : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString initialFile READ initialFile CONSTANT FINAL)
    // --diag-run: the file is played from its beginning and nothing about it is stored.
    Q_PROPERTY(bool measuring READ measuring CONSTANT FINAL)

public:
    explicit LaunchContext(QString initialFile = {}, QObject *parent = nullptr);
    ~LaunchContext() override;

    // Absolute path of the file given on the command line; empty if none.
    [[nodiscard]] QString initialFile() const;

    [[nodiscard]] bool measuring() const { return m_measuring; }
    void setMeasuring(bool measuring) { m_measuring = measuring; } // before QML is loaded

    // FileDialog result (file:// URL) -> local path; empty for non-local URLs.
    Q_INVOKABLE static QString localFile(const QUrl &url);
    // Folder of a local file, where a FileDialog starts.
    Q_INVOKABLE static QUrl folderUrl(const QString &filePath);

    // Called by the player page once its engine exists; emits playerAttached.
    Q_INVOKABLE void attachPlayer(PlayerEngine *engine);

    [[nodiscard]] static LaunchContext *current();
    static void setCurrent(LaunchContext *context);

signals:
    void playerAttached(PlayerEngine *engine);

private:
    QString m_initialFile;
    bool m_measuring = false;
};
