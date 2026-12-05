// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>

// A throw-away profile for one test: creates <tmp>/data and <tmp>/config, points MAKARA_DATA_DIR and
// MAKARA_CONFIG_DIR at them for the object's lifetime, then restores the previous values and deletes everything.
class TempDataDir
{
public:
    TempDataDir();
    ~TempDataDir();

    TempDataDir(const TempDataDir &) = delete;
    TempDataDir &operator=(const TempDataDir &) = delete;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QString path() const;       // root of the temporary tree
    [[nodiscard]] QString dataPath() const;   // value of MAKARA_DATA_DIR while alive
    [[nodiscard]] QString configPath() const; // value of MAKARA_CONFIG_DIR while alive
    [[nodiscard]] QString dataFilePath(const QString &relative) const;
    [[nodiscard]] QString configFilePath(const QString &relative) const;

private:
    struct SavedVariable
    {
        bool wasSet = false;
        QByteArray value;
    };

    static SavedVariable replace(const char *name, const QString &value);
    static void restore(const char *name, const SavedVariable &saved);

    QTemporaryDir m_dir;
    bool m_valid = false;
    SavedVariable m_previousData;
    SavedVariable m_previousConfig;
};
