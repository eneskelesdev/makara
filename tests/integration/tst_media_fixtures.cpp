// SPDX-License-Identifier: GPL-3.0-or-later
// tools/make_fixtures.sh: generated media match ADR-005 / T-002, generation is deterministic and idempotent, and a
// missing ffmpeg degrades to a warning plus the .ffmpeg-missing marker (tests then skip).
#include "MediaFixtures.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QTemporaryDir>
#include <QtTest>

#include <optional>

namespace {

const QStringList kDefaultFixtures = {
    QStringLiteral("basic_h264_2audio_sub.mkv"),
    QStringLiteral("short_5s.mp4"),
    QStringLiteral("long_60s.mkv"),
    QStringLiteral("broken.mkv"),
    QStringLiteral("empty.mkv"),
    QStringLiteral("not_video.mkv"),
    QStringLiteral("sub_cp1254.srt"),
    QStringLiteral("sub_utf8.srt"),
    QStringLiteral("Film.mkv"),
    QStringLiteral("Film.tr.srt"),
};
const QStringList kTextFixtures = {
    QStringLiteral("empty.mkv"),    QStringLiteral("not_video.mkv"), QStringLiteral("sub_cp1254.srt"),
    QStringLiteral("sub_utf8.srt"), QStringLiteral("Film.tr.srt"),
};

struct RunResult
{
    int exitCode = -1;
    QString out;
    QString err;
};

RunResult runScript(const QStringList &arguments, const QProcessEnvironment &environment = {})
{
    QProcess process;
    if (!environment.isEmpty()) {
        process.setProcessEnvironment(environment);
    }
    process.start(QStringLiteral("bash"), QStringList{QStringLiteral(MAKARA_MAKE_FIXTURES_SCRIPT)} + arguments);
    if (!process.waitForFinished(120'000)) {
        process.kill();
        return {};
    }
    return {.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1,
            .out = QString::fromUtf8(process.readAllStandardOutput()),
            .err = QString::fromUtf8(process.readAllStandardError())};
}

QByteArray sha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&file);
    return hash.result().toHex();
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Decodes the Windows-1254 subset used by the fixture (ASCII + Turkish letters); nullopt on any other byte.
std::optional<QString> decodeCp1254(const QByteArray &bytes)
{
    static const QHash<uchar, QChar> kTurkish = {
        {0xE7, u'ç'}, {0xF0, u'ğ'}, {0xFD, u'ı'}, {0xDD, u'İ'}, {0xF6, u'ö'}, {0xFE, u'ş'},
        {0xFC, u'ü'}, {0xC7, u'Ç'}, {0xD0, u'Ğ'}, {0xD6, u'Ö'}, {0xDE, u'Ş'}, {0xDC, u'Ü'},
    };
    QString text;
    for (const char c : bytes) {
        const auto byte = static_cast<uchar>(c);
        if (byte < 0x80) {
            text += QLatin1Char(c);
        } else if (kTurkish.contains(byte)) {
            text += kTurkish.value(byte);
        } else {
            return std::nullopt;
        }
    }
    return text;
}

} // namespace

class TestMediaFixtures : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        m_ffprobe = QStandardPaths::findExecutable(QStringLiteral("ffprobe"));
        if (m_ffprobe.isEmpty()) {
            QSKIP("ffprobe yok");
        }
    }

    void allDefaultFixturesExist()
    {
        for (const QString &name : kDefaultFixtures) {
            QVERIFY2(QFileInfo::exists(MediaFixtures::path(name)), qPrintable(name));
        }
        QVERIFY(!QFileInfo::exists(MediaFixtures::path(QStringLiteral(".ffmpeg-missing"))));
    }

    void basicFileHasVideoTwoAudioAndTwoSubtitleTracks()
    {
        const QJsonObject probe = ffprobe(MediaFixtures::path(QStringLiteral("basic_h264_2audio_sub.mkv")));
        QVERIFY(!probe.isEmpty());
        QVERIFY(probe[u"format"][u"format_name"].toString().contains(u"matroska"));
        const double duration = probe[u"format"][u"duration"].toString().toDouble();
        QVERIFY2(duration > 9.9 && duration < 10.2, qPrintable(QString::number(duration)));

        const QJsonArray streams = probe[u"streams"].toArray();
        QCOMPARE(streams.size(), 5);
        const QJsonObject video = streams.at(0).toObject();
        QCOMPARE(video[u"codec_type"].toString(), u"video");
        QCOMPARE(video[u"codec_name"].toString(), u"h264");
        QCOMPARE(video[u"width"].toInt(), 320);
        QCOMPARE(video[u"height"].toInt(), 240);

        const auto checkTrack = [&](int index, const QString &type, const QString &codec, const QString &language,
                                    const QString &title) {
            const QJsonObject stream = streams.at(index).toObject();
            QCOMPARE(stream[u"codec_type"].toString(), type);
            QCOMPARE(stream[u"codec_name"].toString(), codec);
            QCOMPARE(stream[u"tags"][u"language"].toString(), language);
            QCOMPARE(stream[u"tags"][u"title"].toString(), title);
        };
        checkTrack(1, QStringLiteral("audio"), QStringLiteral("aac"), QStringLiteral("tur"), QStringLiteral("Türkçe"));
        checkTrack(2, QStringLiteral("audio"), QStringLiteral("aac"), QStringLiteral("eng"), QStringLiteral("English"));
        checkTrack(3, QStringLiteral("subtitle"), QStringLiteral("subrip"), QStringLiteral("tur"),
                   QStringLiteral("Türkçe"));
        checkTrack(4, QStringLiteral("subtitle"), QStringLiteral("subrip"), QStringLiteral("eng"),
                   QStringLiteral("English"));
    }

    void shortMp4IsFiveSeconds()
    {
        const QJsonObject probe = ffprobe(MediaFixtures::path(QStringLiteral("short_5s.mp4")));
        QVERIFY(probe[u"format"][u"format_name"].toString().contains(u"mp4"));
        const double duration = probe[u"format"][u"duration"].toString().toDouble();
        QVERIFY2(duration > 4.9 && duration < 5.2, qPrintable(QString::number(duration)));
        QCOMPARE(probe[u"streams"][0][u"codec_name"].toString(), u"h264");
    }

    void filmHasSidecarSubtitle()
    {
        const QJsonObject probe = ffprobe(MediaFixtures::path(QStringLiteral("Film.mkv")));
        QCOMPARE(probe[u"streams"][0][u"codec_type"].toString(), u"video");
        const QByteArray srt = readAll(MediaFixtures::path(QStringLiteral("Film.tr.srt")));
        QVERIFY(srt.startsWith("1\n00:00:01,000 --> "));
        QVERIFY(QString::fromUtf8(srt).contains(u"çğıİöşü"));
    }

    void brokenHasValidHeaderAndTruncatedBody()
    {
        const QString path = MediaFixtures::path(QStringLiteral("broken.mkv"));
        QVERIFY(readAll(path).startsWith(QByteArray::fromHex("1A45DFA3"))); // EBML magic
        const QJsonObject probe = ffprobe(path);                            // header parses
        QCOMPARE(probe[u"streams"][0][u"codec_type"].toString(), u"video");

        // The header promises ~5 s, but packets stop well before that.
        QProcess process;
        process.start(m_ffprobe,
                      {QStringLiteral("-v"), QStringLiteral("quiet"), QStringLiteral("-select_streams"),
                       QStringLiteral("v:0"), QStringLiteral("-show_entries"), QStringLiteral("packet=pts_time"),
                       QStringLiteral("-of"), QStringLiteral("csv=p=0"), path});
        QVERIFY(process.waitForFinished(30'000));
        const QStringList times = QString::fromUtf8(process.readAllStandardOutput()).split(u'\n', Qt::SkipEmptyParts);
        QVERIFY(!times.isEmpty());
        double last = 0;
        for (const QString &time : times) {
            last = std::max(last, time.toDouble());
        }
        QVERIFY2(last < 4.0, qPrintable(QString::number(last)));
    }

    void emptyAndNotVideo()
    {
        QCOMPARE(QFileInfo(MediaFixtures::path(QStringLiteral("empty.mkv"))).size(), 0);
        const QString notVideo = MediaFixtures::path(QStringLiteral("not_video.mkv"));
        QVERIFY(readAll(notVideo).startsWith("This is a plain text file"));
        QProcess process;
        process.start(m_ffprobe, {QStringLiteral("-v"), QStringLiteral("quiet"), notVideo});
        QVERIFY(process.waitForFinished(30'000));
        QVERIFY(process.exitCode() != 0);
    }

    void subtitlesInUtf8AndCp1254()
    {
        const QByteArray utf8 = readAll(MediaFixtures::path(QStringLiteral("sub_utf8.srt")));
        QStringDecoder utf8Decoder(QStringDecoder::Utf8);
        const QString utf8Text = utf8Decoder(utf8);
        QVERIFY(!utf8Decoder.hasError());
        QVERIFY(utf8Text.contains(u"çğıİöşü"));

        const QByteArray cp1254 = readAll(MediaFixtures::path(QStringLiteral("sub_cp1254.srt")));
        QVERIFY(cp1254.contains(QByteArray::fromHex("E7F0FDDDF6FEFC"))); // çğıİöşü in Windows-1254
        QStringDecoder strictUtf8(QStringDecoder::Utf8);
        const QString asUtf8 = strictUtf8(cp1254); // EncodedData is lazy: convert to run the decoder
        QVERIFY(!asUtf8.isEmpty());
        QVERIFY(strictUtf8.hasError()); // really not UTF-8
        const std::optional<QString> decoded = decodeCp1254(cp1254);
        QVERIFY(decoded.has_value());
        QCOMPARE(*decoded, utf8Text); // same subtitle, different encoding
    }

    void existingFilesAreNotRegenerated()
    {
        QHash<QString, QDateTime> before;
        for (const QString &name : kDefaultFixtures) {
            before.insert(name, QFileInfo(MediaFixtures::path(name)).lastModified());
        }
        const RunResult run = runScript({MediaFixtures::directory()});
        QCOMPARE(run.exitCode, 0);
        for (const QString &name : kDefaultFixtures) {
            QVERIFY2(run.out.contains(QStringLiteral("exists     ") + name), qPrintable(run.out));
            QCOMPARE(QFileInfo(MediaFixtures::path(name)).lastModified(), before.value(name));
        }
        QVERIFY(!run.out.contains(u"generated"));
    }

    void generationIsDeterministic()
    {
        const QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const RunResult run = runScript({dir.path()});
        QVERIFY2(run.exitCode == 0, qPrintable(run.err));
        for (const QString &name : kDefaultFixtures) {
            QCOMPARE(sha256(dir.filePath(name)), sha256(MediaFixtures::path(name)));
        }
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral(".complete"))));
    }

    void missingFfmpegWarnsAndMarksDirectory()
    {
        const QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("FFMPEG"), QStringLiteral("/nonexistent/ffmpeg"));
        const RunResult run = runScript({dir.path()}, environment);
        QCOMPARE(run.exitCode, 0); // a warning, not a failure: dependent tests skip instead
        QVERIFY2(run.err.contains(u"WARNING") && run.err.contains(u"ffmpeg yok"), qPrintable(run.err));
        for (const QString &name : kDefaultFixtures) {
            QCOMPARE(QFileInfo::exists(dir.filePath(name)), kTextFixtures.contains(name));
        }
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral(".ffmpeg-missing"))));
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral(".complete"))));

        const QByteArray previous = qgetenv("MAKARA_MEDIA_FIXTURES_DIR");
        qputenv("MAKARA_MEDIA_FIXTURES_DIR", QFile::encodeName(dir.path()));
        QCOMPARE(MediaFixtures::status(), MediaFixtures::Status::FfmpegMissing);
        qputenv("MAKARA_MEDIA_FIXTURES_DIR", QFile::encodeName(dir.path() + QStringLiteral("/never-generated")));
        QCOMPARE(MediaFixtures::status(), MediaFixtures::Status::NotGenerated);
        if (previous.isEmpty()) {
            qunsetenv("MAKARA_MEDIA_FIXTURES_DIR");
        } else {
            qputenv("MAKARA_MEDIA_FIXTURES_DIR", previous);
        }
        QCOMPARE(MediaFixtures::status(), MediaFixtures::Status::Ready);
    }

    void rejectsBadUsage()
    {
        QCOMPARE(runScript({}).exitCode, 2);
        QCOMPARE(runScript({QStringLiteral("--bogus"), QStringLiteral("x")}).exitCode, 2);
    }

private:
    QJsonObject ffprobe(const QString &path) const
    {
        QProcess process;
        process.start(m_ffprobe,
                      {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-print_format"),
                       QStringLiteral("json"), QStringLiteral("-show_format"), QStringLiteral("-show_streams"), path});
        if (!process.waitForFinished(30'000) || process.exitCode() != 0) {
            return {};
        }
        return QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    }

    QString m_ffprobe;
};

QTEST_GUILESS_MAIN(TestMediaFixtures)
#include "tst_media_fixtures.moc"
