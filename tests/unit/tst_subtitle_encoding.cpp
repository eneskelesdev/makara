// SPDX-License-Identifier: GPL-3.0-or-later
// T-025: text encoding, kind and language of subtitle files.
#include "SubtitleEncoding.h"

#include <QtTest>

using namespace Qt::StringLiterals;

class TestSubtitleEncoding : public QObject
{
    Q_OBJECT

private slots:
    void toUtf8_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<QByteArray>("expected");
        const QByteArray turkish = u"çğıİöşü ÇĞÖŞÜ"_s.toUtf8();
        QTest::newRow("utf-8") << turkish + "\r\n" << turkish + "\r\n";
        QTest::newRow("utf-8 with mark") << QByteArray("\xEF\xBB\xBF") + turkish << turkish;
        QTest::newRow("windows-1254") << QByteArray("\xE7\xF0\xFD\xDD\xF6\xFE\xFC \xC7\xD0\xD6\xDE\xDC") << turkish;
        QTest::newRow("windows-1254 punctuation")
            << QByteArray("\x93\xFE\x94 \x85") << u"\u201Cş\u201D \u2026"_s.toUtf8();
        QTest::newRow("utf-16le") << QByteArray("\xFF\xFE\x5F\x01\x61\x00", 6) << u"şa"_s.toUtf8();
        QTest::newRow("ass header") << QByteArray("[Script Info]\r\nTitle: \xDE\r\n")
                                    << QByteArray("[Script Info]\r\nTitle: ") + u"Ş"_s.toUtf8() + "\r\n";
        QTest::newRow("empty") << QByteArray() << QByteArray();
    }

    void toUtf8()
    {
        QFETCH(QByteArray, data);
        QFETCH(QByteArray, expected);
        QCOMPARE(SubtitleEncoding::toUtf8(data), expected);
    }

    void kind()
    {
        QVERIFY(SubtitleEncoding::hasSubtitleSuffix(u"Film.TR.SRT"_s));
        QVERIFY(SubtitleEncoding::hasSubtitleSuffix(u"a.vtt"_s));
        QVERIFY(!SubtitleEncoding::hasSubtitleSuffix(u"a.mkv"_s));
        QVERIFY(!SubtitleEncoding::hasSubtitleSuffix(u"srt"_s));
        QVERIFY(SubtitleEncoding::looksLikeSubtitle("1\n00:00:01,000 --> 00:00:02,000\nx\n"));
        QVERIFY(SubtitleEncoding::looksLikeSubtitle("[Script Info]\n"));
        QVERIFY(!SubtitleEncoding::looksLikeSubtitle("hello"));
    }

    void language()
    {
        QCOMPARE(SubtitleEncoding::languageFromFileName(u"Film.tr.srt"_s), u"tr"_s);
        QCOMPARE(SubtitleEncoding::languageFromFileName(u"Film.2010.ENG.ass"_s), u"eng"_s);
        QCOMPARE(SubtitleEncoding::languageFromFileName(u"Film.srt"_s), QString());
        QCOMPARE(SubtitleEncoding::languageFromFileName(u"Film.1080p.srt"_s), QString());
    }
};

QTEST_GUILESS_MAIN(TestSubtitleEncoding)

#include "tst_subtitle_encoding.moc"
