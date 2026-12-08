// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <expected>

// Parsed command line (docs/04-architecture.md "Komut satırı"). Later tasks add their options here.
struct CommandLineOptions
{
    QString language;       // --lang=tr|en: interface language for this run only; empty = use the stored setting
    QString hwdec;          // --hwdec=<value>: mpv hwdec override (HwdecConfig); empty = not given
    int diagRunSeconds = 0; // --diag-run=<seconds>: play the file, print diagnostics JSON, exit; 0 = off
    QStringList positional; // remaining arguments (files); positional.value(0) is the video to open
};

// `arguments` includes the program name (QCoreApplication::arguments()). On failure returns a message for stderr.
// --diag-run needs a positive number of seconds and a file argument.
[[nodiscard]] std::expected<CommandLineOptions, QString> parseCommandLine(const QStringList &arguments);
