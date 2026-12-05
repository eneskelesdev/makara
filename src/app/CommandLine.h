// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <expected>

// Parsed command line (docs/04-architecture.md "Komut satırı"). Later tasks add their options here (T-005: video
// file, --hwdec, --diag-run).
struct CommandLineOptions
{
    QString language;       // --lang=tr|en: interface language for this run only; empty = use the stored setting
    QStringList positional; // remaining arguments (files)
};

// `arguments` includes the program name (QCoreApplication::arguments()). On failure returns a message for stderr.
[[nodiscard]] std::expected<CommandLineOptions, QString> parseCommandLine(const QStringList &arguments);
