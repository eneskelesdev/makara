// SPDX-License-Identifier: GPL-3.0-or-later
// Demo / manual-test server: fake TMDB API and images (later also OpenSubtitles, T-037) from tests/fixtures, so the
// app can be tried without a key and without internet (CLAUDE.md "Sahte TMDB/OpenSubtitles ile dene"):
//   ./build/dev/tests/fake_services --port 8099 &
//   MAKARA_TMDB_BASE_URL=http://127.0.0.1:8099/tmdb/3 MAKARA_TMDB_IMAGE_BASE_URL=http://127.0.0.1:8099/tmdb-img/
//   MAKARA_TMDB_API_KEY=test-key-0000 ./build/dev/makara      (the three variables on the makara command line)
#include "FakeTmdbServer.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QMetaEnum>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("fake_services"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Fake TMDB server for Makara demos and manual tests."));
    parser.addHelpOption();
    const QCommandLineOption portOption(QStringLiteral("port"), QStringLiteral("Port to listen on (0: any free port)."),
                                        QStringLiteral("port"), QStringLiteral("8099"));
    const QCommandLineOption fixturesOption(QStringLiteral("fixtures"), QStringLiteral("TMDB fixture directory."),
                                            QStringLiteral("dir"), FakeTmdbServer::defaultFixturesDir());
    const QCommandLineOption modeOption(QStringLiteral("tmdb-mode"),
                                        QStringLiteral("TMDB mode: Normal, InvalidKey, RateLimitOnce, RateLimitTwice, "
                                                       "ServerError, Slow, Empty."),
                                        QStringLiteral("mode"), QStringLiteral("Normal"));
    parser.addOption(portOption);
    parser.addOption(fixturesOption);
    parser.addOption(modeOption);
    parser.process(app);

    bool portOk = false;
    const uint port = parser.value(portOption).toUInt(&portOk);
    if (!portOk || port > 65535) {
        QTextStream(stderr) << "fake_services: invalid --port\n";
        return 2;
    }
    const QMetaEnum modes = QMetaEnum::fromType<FakeTmdbServer::Mode>();
    bool modeOk = false;
    const int mode = modes.keyToValue(parser.value(modeOption).toLatin1().constData(), &modeOk);
    if (!modeOk) {
        QTextStream(stderr) << "fake_services: unknown --tmdb-mode\n";
        return 2;
    }

    FakeTmdbServer tmdb(parser.value(fixturesOption));
    tmdb.setMode(static_cast<FakeTmdbServer::Mode>(mode));
    if (!tmdb.listen(static_cast<quint16>(port))) {
        return 1;
    }

    QTextStream out(stdout);
    out << "fake_services listening on " << tmdb.rootUrl().toString() << '\n'
        << "  MAKARA_TMDB_BASE_URL=" << tmdb.apiBaseUrl().toString() << '\n'
        << "  MAKARA_TMDB_IMAGE_BASE_URL=" << tmdb.imageBaseUrl().toString() << '\n';
    out.flush();
    return QCoreApplication::exec();
}
