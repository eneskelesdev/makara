// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QString>

#include <expected>

// Application directories (ADR-003). Environment overrides (MAKARA_DATA_DIR, MAKARA_CONFIG_DIR) win over the XDG
// defaults so tests and trial profiles never touch the real profile. Nothing here ever points into a library folder
// (NFR-08): all application data lives below dataDir().
namespace AppPaths {

// MAKARA_CONFIG_DIR if set, otherwise QStandardPaths::AppConfigLocation (~/.config/makara).
[[nodiscard]] QString configDir();

// Create missing directories with mode 0700, leaving existing permissions untouched.
[[nodiscard]] bool ensureConfigDir();

// <configDir>/makara.conf: QSettings INI file. Always open it as QSettings(settingsFile(), QSettings::IniFormat);
// the default QSettings constructor would write to ~/.config/makara.local/ (organizationName is empty).
[[nodiscard]] QString settingsFile();

// <configDir>/secrets.ini: owner-only (0600) file of secrets when the keychain is unavailable (FileSecretStore,
// ADR-007). Never committed (.gitignore).
[[nodiscard]] QString secretsFile();

// MAKARA_DATA_DIR if set, otherwise QStandardPaths::AppDataLocation (~/.local/share/makara).
[[nodiscard]] QString dataDir();

// <dataDir>/library.sqlite
[[nodiscard]] QString databaseFile();

// <dataDir>/images: TMDB images (needed offline, so not in the cache directory).
[[nodiscard]] QString imagesDir();

// <dataDir>/subtitles: copies of downloaded and manually added subtitles (subtitles/<file_id>/).
[[nodiscard]] QString subtitlesDir();

// Creates dataDir(), imagesDir() and subtitlesDir() if missing. IoError names the directory that failed.
[[nodiscard]] std::expected<void, Error> ensureDataDirs();

} // namespace AppPaths
