// SPDX-License-Identifier: GPL-3.0-or-later
// T-006 / ADR-003: 1,000 media_files rows upserted in one transaction within 200 ms (file database, WAL).
#include "Clock.h"
#include "Database.h"
#include "FolderRepository.h"
#include "MediaFileRepository.h"

#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

namespace {
constexpr int kRows = 1000;
constexpr qint64 kBudgetMs = 200;

QList<ScannedFile> makeFiles(int sizeOffset)
{
    QList<ScannedFile> files;
    files.reserve(kRows);
    for (int i = 0; i < kRows; ++i) {
        const bool episode = i % 2 == 1;
        files.append(ScannedFile{
            .relPath = QStringLiteral("Klasör %1/Dosya.%2.%3.mkv")
                           .arg(i / 50)
                           .arg(i)
                           .arg(episode ? QStringLiteral("S01E01") : QStringLiteral("2020")),
            .sizeBytes = 1'000'000 + i + sizeOffset,
            .mtime = 1'600'000'000 + i,
            .parsedKind = episode ? ParsedKind::Episode : ParsedKind::Movie,
            .parsedTitle = QStringLiteral("Başlık %1").arg(i),
            .parsedYear = episode ? std::nullopt : std::optional<int>(2020),
            .parsedSeason = episode ? std::optional<int>(1) : std::nullopt,
            .parsedEpisode = episode ? std::optional<int>(i) : std::nullopt,
            .seriesGroupKey = episode ? QStringLiteral("dizi %1").arg(i / 10) : QString(),
        });
    }
    return files;
}
} // namespace

class TestDatabasePerf : public QObject
{
    Q_OBJECT

private slots:
    void upsertThousandRowsWithinBudget()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto db = Database::open(dir.filePath(QStringLiteral("perf.sqlite")));
        QVERIFY2(db.has_value(), db ? "" : qPrintable(db.error().detail));
        const ManualClock clock;
        FolderRepository folders(**db, clock);
        MediaFileRepository files(**db, clock);
        auto folder = folders.add(NewFolder{.identityMode = FolderIdentityMode::Path,
                                            .volumeUuid = {},
                                            .relPath = QStringLiteral("/arsiv"),
                                            .absPath = QStringLiteral("/arsiv")});
        QVERIFY(folder.has_value());

        // First scan (inserts) and a re-scan (conflict updates) both have to fit the budget.
        for (int pass = 0; pass < 2; ++pass) {
            const QList<ScannedFile> batch = makeFiles(pass);
            QElapsedTimer timer;
            timer.start();
            auto ids = files.upsertBatch(folder->id, batch);
            const qint64 elapsed = timer.elapsed();
            QVERIFY2(ids.has_value(), ids ? "" : qPrintable(ids.error().detail));
            QCOMPARE(ids->size(), kRows);
            qInfo("pass %d: %d rows upserted in %lld ms (budget %lld ms)", pass, kRows, elapsed, kBudgetMs);
            QVERIFY2(elapsed <= kBudgetMs, qPrintable(QStringLiteral("%1 ms").arg(elapsed)));
        }
        QCOMPARE(files.listByFolder(folder->id)->size(), kRows);
    }
};

QTEST_GUILESS_MAIN(TestDatabasePerf)
#include "tst_database_perf.moc"
