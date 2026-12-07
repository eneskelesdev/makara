// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLatin1StringView>
#include <QString>

// mpv `hwdec` value (ADR-002, NFR-02). Priority: `--hwdec=<value>` command line > MAKARA_HWDEC environment variable >
// "auto-safe". mpv falls back to software decoding by itself when the requested hardware decoder is unusable.
namespace HwdecConfig {

inline constexpr QLatin1StringView kDefault{"auto-safe"};
inline constexpr QLatin1StringView kEnvironmentVariable{"MAKARA_HWDEC"};

// Pure resolution: the first non-blank value (trimmed) wins; blank values are ignored.
[[nodiscard]] QString resolve(const QString &commandLineValue, const QString &environmentValue);

// Process-wide `--hwdec=` value; main() sets it once after parsing the command line (empty = not given).
void setCommandLineValue(const QString &value);
[[nodiscard]] QString commandLineValue();

// resolve(commandLineValue(), $MAKARA_HWDEC): what a new VideoSurface asks mpv for.
[[nodiscard]] QString effective();

} // namespace HwdecConfig
