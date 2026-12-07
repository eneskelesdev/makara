// SPDX-License-Identifier: GPL-3.0-or-later
// T-004: MpvEngine's pure parts: startup options (ADR-002), track-list mapping, truncated-file rule (US-010).
#include "player/MpvEngine.h"

#include <QtTest>

class TestMpvEngineMapping : public QObject
{
    Q_OBJECT

private slots:
    void startupOptionsFollowAdr002()
    {
        const QList<MpvEngine::Option> expected{
            {QStringLiteral("hwdec"), QStringLiteral("vaapi")},
            {QStringLiteral("keep-open"), QStringLiteral("no")},
            {QStringLiteral("audio-pitch-correction"), QStringLiteral("yes")},
            {QStringLiteral("sub-auto"), QStringLiteral("exact")},
            {QStringLiteral("sub-codepage"), QStringLiteral("cp1254")},
            {QStringLiteral("subs-fallback"), QStringLiteral("no")},
            {QStringLiteral("input-default-bindings"), QStringLiteral("no")},
            {QStringLiteral("osc"), QStringLiteral("no")},
            {QStringLiteral("ytdl"), QStringLiteral("no")},
            {QStringLiteral("load-scripts"), QStringLiteral("no")},
        };
        QCOMPARE(MpvEngine::startupOptions(QStringLiteral("vaapi")), expected);
    }

    void tracksFromNode()
    {
        const QVariantList node{
            QVariantMap{{"id", 1}, {"type", "video"}, {"codec", "h264"}},
            QVariantMap{{"id", 1},
                        {"type", "audio"},
                        {"lang", "tur"},
                        {"title", QStringLiteral("Türkçe")},
                        {"codec", "aac"},
                        {"demux-channel-count", 2},
                        {"default", true},
                        {"external", false}},
            QVariantMap{{"id", 2}, {"type", "audio"}, {"lang", "eng"}, {"codec", "ac3"}, {"demux-channel-count", 6}},
            QVariantMap{{"id", 1}, {"type", "sub"}, {"lang", "tur"}, {"codec", "subrip"}},
            QVariantMap{{"id", 2},
                        {"type", "sub"},
                        {"codec", "subrip"},
                        {"external", true},
                        {"external-filename", "/media/x/Film.tr.srt"}},
        };

        const QList<TrackInfo> tracks = MpvEngine::tracksFromNode(node);
        QCOMPARE(tracks.size(), 4); // the video track is not listed

        const TrackInfo turAudio{.id = 1,
                                 .type = TrackInfo::Audio,
                                 .lang = QStringLiteral("tur"),
                                 .title = QStringLiteral("Türkçe"),
                                 .codec = QStringLiteral("aac"),
                                 .channels = 2,
                                 .external = false,
                                 .isDefault = true,
                                 .externalPath = {}};
        QCOMPARE(tracks.at(0), turAudio);
        QCOMPARE(tracks.at(1).id, 2);
        QCOMPARE(tracks.at(1).channels, 6);
        QCOMPARE(tracks.at(1).isDefault, false);
        QCOMPARE(tracks.at(2).type, TrackInfo::Subtitle);
        QCOMPARE(tracks.at(2).lang, QStringLiteral("tur"));
        QCOMPARE(tracks.at(3).external, true);
        QCOMPARE(tracks.at(3).externalPath, QStringLiteral("/media/x/Film.tr.srt"));
        QVERIFY(tracks.at(3).lang.isEmpty());
    }

    void tracksFromInvalidNodeIsEmpty()
    {
        QVERIFY(MpvEngine::tracksFromNode(QVariant()).isEmpty());
        QVERIFY(MpvEngine::tracksFromNode(QStringLiteral("not a list")).isEmpty());
    }

    void prematureEof_data()
    {
        QTest::addColumn<double>("lastPosition");
        QTest::addColumn<double>("duration");
        QTest::addColumn<bool>("premature");
        QTest::newRow("truncated fixture (1.6 of 5 s)") << 1.6 << 5.0 << true;
        QTest::newRow("played to the end") << 9.96 << 10.0 << false;
        QTest::newRow("unknown duration") << 0.0 << 0.0 << false;
        QTest::newRow("nothing decoded, duration known") << 0.0 << 10.0 << true;
        QTest::newRow("less than 2 s short") << 3.5 << 5.0 << false;
        QTest::newRow("film cut at 95 %") << 5700.0 << 6000.0 << false;
        QTest::newRow("film cut at 50 %") << 3000.0 << 6000.0 << true;
    }

    void prematureEof()
    {
        QFETCH(double, lastPosition);
        QFETCH(double, duration);
        QFETCH(bool, premature);
        QCOMPARE(MpvEngine::isPrematureEof(lastPosition, duration), premature);
    }
};

QTEST_GUILESS_MAIN(TestMpvEngineMapping)
#include "tst_mpv_engine_mapping.moc"
