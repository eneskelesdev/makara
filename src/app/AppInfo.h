// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLatin1StringView>

#ifndef MAKARA_VERSION
#error "MAKARA_VERSION must be provided by the build system (CMake project(VERSION), target makara_app_info)"
#endif

// Single source of truth for the application identity (ADR-001). The version comes from CMake project(VERSION).
namespace AppInfo {

// User-visible product name. T-003 moves the UI-facing copy to the translation ID "app_name".
inline constexpr QLatin1StringView kName{"Makara"};
// Executable / QCoreApplication::applicationName (also the data and config directory name).
inline constexpr QLatin1StringView kExecutableName{"makara"};
// QCoreApplication::organizationDomain.
inline constexpr QLatin1StringView kOrganizationDomain{"makara.local"};
// QML module URI.
inline constexpr QLatin1StringView kQmlUri{"Makara"};
inline constexpr QLatin1StringView kVersion{MAKARA_VERSION};
// The OpenSubtitles features are part of this build (batch 9, T-038): the About screen shows their attribution.
inline constexpr bool kOpenSubtitles = false;

} // namespace AppInfo
