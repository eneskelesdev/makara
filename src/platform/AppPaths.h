// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Application directories (ADR-003). Environment overrides (MAKARA_CONFIG_DIR, ...) win over the XDG defaults so tests
// and trial profiles never touch the real profile. T-003 adds the configuration side; data directories follow (T-006).
namespace AppPaths {

// MAKARA_CONFIG_DIR if set, otherwise QStandardPaths::AppConfigLocation (~/.config/makara).
[[nodiscard]] QString configDir();

// <configDir>/makara.conf: QSettings INI file. Always open it as QSettings(settingsFile(), QSettings::IniFormat);
// the default QSettings constructor would write to ~/.config/makara.local/ (organizationName is empty).
[[nodiscard]] QString settingsFile();

} // namespace AppPaths
