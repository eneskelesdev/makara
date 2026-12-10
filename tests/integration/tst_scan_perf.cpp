// SPDX-License-Identifier: GPL-3.0-or-later
// T-012 (US-003, perf): 1,000 video files with realistic names (empty files in a scratch tree) are listed, parsed and
// written to the database in <= 30 s (target: a few seconds); a second, unchanged scan is faster still.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/ScanService.h"
#include "platform/FileSystemProbe.h"
#include "repositories/MediaFileRepository.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kLimitMs = 30'000;

// 1000 relative paths: 500 films in assorted naming styles, 500 episodes in series / season folders.
QStringList realisticPaths()
{
    const QStringList movieStyles{
        u"Filmler/%1 (%2)/%1 (%2).mkv"_s,    u"Filmler/%1.%2.1080p.BluRay.x264.mkv"_s, u"Filmler/%1 (%2) [2160p].mkv"_s,
        u"Filmler/Arsiv/%1 %2 WEB-DL.mp4"_s, u"Filmler/%1 (%2)/%1.%2.720p.mkv"_s,
    };
    QStringList paths;
    for (int i = 0; i < 500; ++i) {
        const QString title = u"Film Adi %1"_s.arg(i);
        paths.append(movieStyles.at(i % movieStyles.size()).arg(title).arg(1950 + i % 70));
    }
    for (int i = 0; i < 500; ++i) {
        const int series = i / 50;
        const int season = i / 10 % 5 + 1;
        const int episode = i % 10 + 1;
        const QString name = u"Dizi %1"_s.arg(series);
        if (series % 2 == 0) {
            paths.append(u"Diziler/%1/Season %2/%1 - S%3E%4.mkv"_s.arg(name)
                             .arg(season)
                             .arg(season, 2, 10, QLatin1Char('0'))
                             .arg(episode, 2, 10, QLatin1Char('0')));
        } else {
            paths.append(u"Diziler/%1/Sezon %2/Bölüm %3.mkv"_s.arg(name).arg(season).arg(episode));
        }
    }
    return paths;
}

} // namespace

class TestScanPerf : public QObject
{
    Q_OBJECT

private slots:
    void thousandFilesWithinLimit()
    {
        const TempDataDir dir;
        QVERIFY(dir.isValid());
        const QString root = dir.path() + u"/fs/arsiv"_s;
        const QStringList paths = realisticPaths();
        QCOMPARE(paths.size(), 1000);
        QCOMPARE(QSet<QString>(paths.begin(), paths.end()).size(), 1000);
        for (const QString &relative : paths) {
            const QString path = root + u"/"_s + relative;
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        const QString canonical = QFileInfo(root).canonicalFilePath();

        auto database = Database::open(dir.dataFilePath(u"library.sqlite"_s));
        QVERIFY(database);
        FakeVolumeSource volumes;
        volumes.mount(FakeVolumeSource::volume(u"1111-AAAA"_s, canonical, u"ARSIV"_s));
        const ManualClock clock;
        FolderService folders(**database, volumes, clock, RealFileSystemProbe::instance(), {});
        ScanService scans(**database, folders, clock, ScanService::Options{});
        QSignalSpy finished(&scans, &ScanService::scanFinished);

        QElapsedTimer timer;
        timer.start();
        const auto added = folders.addFolder(canonical);
        QVERIFY(added);
        QVERIFY(finished.wait(static_cast<int>(kLimitMs)));
        const qint64 firstMs = timer.elapsed();
        QCOMPARE(finished.first().at(1).toInt(), 1000);
        QCOMPARE(MediaFileRepository(**database, clock).countByFolder(added->id).value_or(-1), 1000);
        qInfo() << "first scan of 1000 files:" << firstMs << "ms";
        QVERIFY2(firstMs <= kLimitMs, qPrintable(QString::number(firstMs)));

        timer.restart();
        scans.rescanAll();
        QVERIFY(finished.wait(static_cast<int>(kLimitMs)));
        const qint64 secondMs = timer.elapsed();
        QCOMPARE(finished.at(1).at(1).toInt(), 0);
        qInfo() << "unchanged second scan:" << secondMs << "ms";
        QVERIFY2(secondMs <= kLimitMs, qPrintable(QString::number(secondMs)));
    }
};

QTEST_GUILESS_MAIN(TestScanPerf)
#include "tst_scan_perf.moc"
