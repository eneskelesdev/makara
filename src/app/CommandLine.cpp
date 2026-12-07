// SPDX-License-Identifier: GPL-3.0-or-later
#include "CommandLine.h"

#include <QCommandLineOption>
#include <QCommandLineParser>

std::expected<CommandLineOptions, QString> parseCommandLine(const QStringList &arguments)
{
    QCommandLineParser parser;
    parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
    // Command-line help is developer/QA facing and stays English (not part of the translated UI).
    const QCommandLineOption langOption(QStringLiteral("lang"),
                                        QStringLiteral("Interface language for this run only (tr or en)."),
                                        QStringLiteral("tr|en"));
    parser.addOption(langOption);
    const QCommandLineOption hwdecOption(
        QStringLiteral("hwdec"),
        QStringLiteral("mpv hardware decoding for this run (auto-safe, nvdec, nvdec-copy, vaapi, no, ...)."),
        QStringLiteral("value"));
    parser.addOption(hwdecOption);
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Video file to open."));

    if (!parser.parse(arguments)) {
        return std::unexpected(parser.errorText());
    }

    CommandLineOptions options;
    if (parser.isSet(langOption)) {
        options.language = parser.value(langOption);
        if (options.language != QLatin1String("tr") && options.language != QLatin1String("en")) {
            return std::unexpected(QStringLiteral("--lang must be 'tr' or 'en' (got '%1')").arg(options.language));
        }
    }
    if (parser.isSet(hwdecOption)) {
        options.hwdec = parser.value(hwdecOption).trimmed();
        if (options.hwdec.isEmpty()) {
            return std::unexpected(QStringLiteral("--hwdec needs a value (e.g. --hwdec=auto-safe)"));
        }
    }
    options.positional = parser.positionalArguments();
    return options;
}
