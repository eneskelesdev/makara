// SPDX-License-Identifier: GPL-3.0-or-later
// T-012: walkVideoFiles() on real scratch directories: recursion, hidden entries, extension and sample filters, extras
// kept, symbolic links (to files, to directories, loops, broken), cancellation, unreadable directories, read only.
#include "MediaNameParser.h"
#include "TempDataDir.h"
#include "library/FileWalker.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QtTest>

#include <memory>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

QStringList relPaths(const QList<FoundFile> &files)
{
    QStringList paths;
    for (const FoundFile &file : files) {
        paths.append(file.relPath);
    }
    return paths;
}

// Path, size and mtime of everything below `root` (also hidden entries).
QStringList snapshot(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        entries.append(QDir(root).relativeFilePath(info.filePath()) + u" "_s + QString::number(info.size()) + u" "_s +
                       QString::number(info.lastModified().toMSecsSinceEpoch()));
    }
    entries.sort();
    return entries;
}

} // namespace

class TestFileWalker : public QObject
{
    Q_OBJECT

private:
    QString path(const QString &relative) const { return m_root + u"/"_s + relative; }
    void touch(const QString &relative, qint64 size = 5) const
    {
        QDir().mkpath(QFileInfo(path(relative)).absolutePath());
        QFile file(path(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(size));
    }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QVERIFY(QDir().mkpath(m_dir->path() + u"/lib"_s));
        m_root = QFileInfo(m_dir->path() + u"/lib"_s).canonicalFilePath();
    }

    void cleanup() { m_dir.reset(); }

    void recursiveWithFiltersAndSortedPaths()
    {
        touch(u"Filmler/Inception (2010)/Inception (2010).mkv"_s);
        touch(u"Filmler/Inception (2010)/Inception (2010).srt"_s);
        touch(u"Filmler/Inception (2010)/Trailers/Teaser.mkv"_s); // extra: kept (US-019)
        touch(u"Dark/Season 2/Dark - S02E05.MKV"_s);              // upper case extension
        touch(u"a/b/c/d/deep.webm"_s);
        for (const QString &ext : {u"mp4"_s, u"m4v"_s, u"avi"_s, u"mov"_s, u"ts"_s, u"m2ts"_s, u"wmv"_s}) {
            touch(u"ext/video."_s + ext);
        }
        touch(u"notes.txt"_s);
        touch(u"poster.jpg"_s);
        touch(u"video.mkv.part"_s);
        touch(u"Movie.Sample.mkv"_s);                // sample < 150 MiB: left out
        touch(u"sample-big.mkv"_s, kSampleMaxBytes); // not smaller than 150 MiB: kept (sparse file)
        touch(u".hidden.mkv"_s);
        touch(u".cache/inside.mkv"_s);
        touch(u"Dizi/.thumbs/x.mkv"_s);

        const QList<FoundFile> found = walkVideoFiles(m_root);
        QCOMPARE(relPaths(found), (QStringList{
                                      u"Dark/Season 2/Dark - S02E05.MKV"_s,
                                      u"Filmler/Inception (2010)/Inception (2010).mkv"_s,
                                      u"Filmler/Inception (2010)/Trailers/Teaser.mkv"_s,
                                      u"a/b/c/d/deep.webm"_s,
                                      u"ext/video.avi"_s,
                                      u"ext/video.m2ts"_s,
                                      u"ext/video.m4v"_s,
                                      u"ext/video.mov"_s,
                                      u"ext/video.mp4"_s,
                                      u"ext/video.ts"_s,
                                      u"ext/video.wmv"_s,
                                      u"sample-big.mkv"_s,
                                  }));
        const FoundFile &first = found.first();
        QCOMPARE(first.sizeBytes, 5);
        QCOMPARE(first.mtime, QFileInfo(path(first.relPath)).lastModified().toSecsSinceEpoch());
        QCOMPARE(found.last().sizeBytes, kSampleMaxBytes);
    }

    void emptyOrMissingRoot()
    {
        QVERIFY(walkVideoFiles(m_root).isEmpty());
        QVERIFY(walkVideoFiles(path(u"does-not-exist"_s)).isEmpty());
        QVERIFY(walkVideoFiles(QString()).isEmpty());
    }

    void symbolicLinksAreFollowedOnceAndLoopsEnd()
    {
        touch(u"Diziler/Dark/Dark.S01E01.mkv"_s);
        touch(u"Filmler/Film (2020).mkv"_s);
        // Outside the library: a film reached through a link to a file and a directory reached through a link.
        QVERIFY(QDir().mkpath(m_dir->path() + u"/outside/Belgesel"_s));
        {
            QFile external(m_dir->path() + u"/outside/Belgesel/Doc (2001).mkv"_s);
            QVERIFY(external.open(QIODevice::WriteOnly));
            external.write("x");
        }
        QVERIFY(QFile::link(m_dir->path() + u"/outside/Belgesel/Doc (2001).mkv"_s, path(u"Doc (2001).mkv"_s)));
        QVERIFY(QFile::link(m_dir->path() + u"/outside/Belgesel"_s, path(u"Belgesel"_s)));
        // Loops: a link to the library root and one to its own parent; a second link to a listed directory.
        QVERIFY(QFile::link(m_root, path(u"Diziler/Dark/root-loop"_s)));
        QVERIFY(QFile::link(path(u"Diziler"_s), path(u"Diziler/Dark/parent-loop"_s)));
        QVERIFY(QFile::link(path(u"Filmler"_s), path(u"AFilmler-link"_s)));
        // Broken link with a video name.
        QVERIFY(QFile::link(path(u"gone.mkv"_s), path(u"broken.mkv"_s)));

        const QList<FoundFile> found = walkVideoFiles(m_root);
        // A directory reachable directly and through a link is reported under its own path.
        QCOMPARE(relPaths(found), (QStringList{
                                      u"Belgesel/Doc (2001).mkv"_s,
                                      u"Diziler/Dark/Dark.S01E01.mkv"_s,
                                      u"Doc (2001).mkv"_s,
                                      u"Filmler/Film (2020).mkv"_s,
                                  }));
    }

    void cancellationStopsTheWalk()
    {
        for (int i = 0; i < 50; ++i) {
            touch(u"d%1/f.mkv"_s.arg(i));
        }
        int polls = 0;
        const QList<FoundFile> found = walkVideoFiles(m_root, [&polls] { return ++polls > 5; });
        QVERIFY(found.size() < 50);
        QCOMPARE(walkVideoFiles(m_root, [] { return false; }).size(), 50);
    }

    void unreadableDirectoryIsSkipped()
    {
        if (::geteuid() == 0) {
            QSKIP("root reads every directory");
        }
        touch(u"ok/a.mkv"_s);
        touch(u"locked/b.mkv"_s);
        QVERIFY(QFile::setPermissions(path(u"locked"_s), QFileDevice::Permissions{}));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"^cannot read folder .*locked"_s));
        const QList<FoundFile> found = walkVideoFiles(m_root);
        QVERIFY(QFile::setPermissions(path(u"locked"_s),
                                      QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QCOMPARE(relPaths(found), QStringList{u"ok/a.mkv"_s});
    }

    // Names that are not valid UTF-8 (old Latin-1/CP1254 copies) are skipped with a warning; Qt 6.10's own directory
    // listing stops at such a name and loses every later entry (T-012 QA). Everything else is still listed.
    void nonUtf8NamesAreSkippedAndTheRestIsListed()
    {
        for (const QString &name : {u"A (2001).mkv"_s, u"Normal (2002).mkv"_s, u"Z (2003).mkv"_s, u"sub/B (2004).mkv"_s,
                                    u"zz/C (2005).mkv"_s}) {
            touch(name);
        }
        const QByteArray root = QFile::encodeName(m_root);
        // CP1254 "Şş": a file, a directory holding a video, and a valid file inside that unreachable directory.
        const QByteArray badFile = root + "/Kara Sevda \xDE\xFE (2015).mkv";
        const QByteArray badDir = root + "/Dizi \xDE";
        const int fd = ::open(badFile.constData(), O_CREAT | O_WRONLY, 0644);
        QVERIFY(fd >= 0);
        ::close(fd);
        QCOMPARE(::mkdir(badDir.constData(), 0755), 0);
        const int inner = ::open((badDir + "/Inner (2010).mkv").constData(), O_CREAT | O_WRONLY, 0644);
        QVERIFY(inner >= 0);
        ::close(inner);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Kara Sevda %DE%FE"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Dizi %DE"_s));
        const QList<FoundFile> found = walkVideoFiles(m_root);
        // QDir::removeRecursively() has the same Qt bug: remove these by hand so the scratch directory goes away.
        QCOMPARE(::unlink((badDir + "/Inner (2010).mkv").constData()), 0);
        QCOMPARE(::rmdir(badDir.constData()), 0);
        QCOMPARE(::unlink(badFile.constData()), 0);
        QCOMPARE(relPaths(found), (QStringList{
                                      u"A (2001).mkv"_s,
                                      u"Normal (2002).mkv"_s,
                                      u"Z (2003).mkv"_s,
                                      u"sub/B (2004).mkv"_s,
                                      u"zz/C (2005).mkv"_s,
                                  }));
    }

    // NFR-08: the walk never changes the archive.
    void walkingWritesNothing()
    {
        touch(u"Filmler/Film (2020).mkv"_s);
        touch(u"Filmler/.hidden/x.mkv"_s);
        touch(u"Filmler/readme.txt"_s);
        const QStringList before = snapshot(m_root);
        QCOMPARE(walkVideoFiles(m_root).size(), 1);
        QCOMPARE(snapshot(m_root), before);
    }
};

QTEST_GUILESS_MAIN(TestFileWalker)
#include "tst_file_walker.moc"
