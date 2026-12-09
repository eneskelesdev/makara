// SPDX-License-Identifier: GPL-3.0-or-later
// T-011: parseMediaPath() is fast enough for a scan: 10,000 paths within 1 s.
#include "MediaNameParser.h"

#include <QElapsedTimer>
#include <QtTest>

using namespace Qt::StringLiterals;

namespace {
constexpr int kPaths = 10'000;
constexpr qint64 kBudgetMs = 1000;
} // namespace

class TestMediaNameParserPerf : public QObject
{
    Q_OBJECT

private slots:
    void tenThousandPaths()
    {
        using Kind = ParsedMedia::Kind;
        // A mix of every pattern (episodes, folder episodes, movies, unknown), made unique per index, with the kind
        // each one must parse to.
        const QList<std::pair<QString, Kind>> templates = {
            {u"Filmler/Inception %1 (2010)/Inception %1 (2010).mkv"_s, Kind::Movie},
            {u"The.Matrix.%1.1999.1080p.BluRay.x264.mkv"_s, Kind::Movie},
            {u"Blade Runner %1 (2017) [2160p].mkv"_s, Kind::Movie},
            {u"Breaking.Bad.%1.S01E02.720p.mkv"_s, Kind::Episode},
            {u"Dark %1/Season 2/Dark %1 - S02E05 - Lost and Found.mkv"_s, Kind::Episode},
            {u"the.office.%1.2x03.mp4"_s, Kind::Episode},
            {u"Dizi Adı %1/Sezon 1/Bölüm 04.mkv"_s, Kind::Episode},
            {u"rastgele_video_final%1.mp4"_s, Kind::Unknown},
            // The slowest paths: series name cut from a numeric name, extras folder, yearless movie, "N. Bölüm".
            {u"%1 Reasons Why/Season 1/%1 Reasons Why - 01 1080p.mkv"_s, Kind::Episode},
            {u"Inception %1 (2010)/Extras/Behind the Scenes.mkv"_s, Kind::Unknown},
            {u"Filmler/İstanbul Hatırası %1/İstanbul Hatırası %1.mkv"_s, Kind::Movie},
            {u"Ezel %1/Ezel %1 2. Sezon 3. Bölüm 720p.mkv"_s, Kind::Episode},
        };
        QStringList paths;
        paths.reserve(kPaths);
        for (int i = 0; i < kPaths; ++i) {
            paths.append(templates.at(i % templates.size()).first.arg(i));
        }

        (void)parseMediaPath(paths.first()); // static patterns compiled outside the measurement
        QList<Kind> kinds;
        kinds.reserve(kPaths);
        QElapsedTimer timer;
        timer.start();
        for (const QString &path : std::as_const(paths)) {
            kinds.append(parseMediaPath(path).kind);
        }
        const qint64 elapsed = timer.elapsed();
        qInfo("%d paths parsed in %lld ms", kPaths, static_cast<long long>(elapsed));
        for (int i = 0; i < kPaths; ++i) {
            QVERIFY2(kinds.at(i) == templates.at(i % templates.size()).second, qPrintable(paths.at(i)));
        }
        QVERIFY2(elapsed <= kBudgetMs, qPrintable(u"%1 ms > %2 ms"_s.arg(elapsed).arg(kBudgetMs)));
    }
};

QTEST_GUILESS_MAIN(TestMediaNameParserPerf)
#include "tst_media_name_parser_perf.moc"
