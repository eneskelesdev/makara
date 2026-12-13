// SPDX-License-Identifier: GPL-3.0-or-later
// T-011: TextNormalize (Turkish aware case and accent folding; also used by T-041 search).
#include "TextNormalize.h"

#include <QtTest>

using namespace Qt::StringLiterals;

class TestTextNormalize : public QObject
{
    Q_OBJECT

private slots:
    void fold_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected");

        QTest::newRow("ascii") << u"Inception"_s << u"inception"_s;
        QTest::newRow("dotless i lower") << u"ışık"_s << u"isik"_s;
        QTest::newRow("dotless i upper") << u"IŞIK"_s << u"isik"_s;
        QTest::newRow("dotted I") << u"İstanbul"_s << u"istanbul"_s;
        QTest::newRow("all turkish letters") << u"ğüşıöç ĞÜŞİÖÇ"_s << u"gusioc gusioc"_s;
        QTest::newRow("mixed case") << u"Çağ ÇAĞ çağ"_s << u"cag cag cag"_s;
        QTest::newRow("accents") << u"Amélie Pokémon Señor Žižek"_s << u"amelie pokemon senor zizek"_s;
        QTest::newRow("NFD input") << u"Bölüm"_s << u"bolum"_s;
        QTest::newRow("spelled out") << u"Straße Æon Œuvre Øresund Łódź Đorđe"_s
                                     << u"strasse aeon oeuvre oresund lodz dorde"_s;
        QTest::newRow("ligature") << u"ﬁlm"_s << u"film"_s;
        QTest::newRow("punctuation kept") << u"The.Office (US)"_s << u"the.office (us)"_s;
        QTest::newRow("empty") << QString() << QString();
    }
    void fold()
    {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        QCOMPARE(TextNormalize::fold(input), expected);
    }

    void foldKey_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected");

        QTest::newRow("separators") << u"The.Office (US)"_s << u"the office us"_s;
        QTest::newRow("runs and ends") << u"  --Dizi__Adı--  "_s << u"dizi adi"_s;
        QTest::newRow("turkish") << u"DİZİ ADI"_s << u"dizi adi"_s;
        QTest::newRow("digits kept") << u"Blade Runner 2049"_s << u"blade runner 2049"_s;
        QTest::newRow("pipe dropped") << u"a|b"_s << u"a b"_s;
        QTest::newRow("only punctuation") << u"- . _"_s << QString();
        QTest::newRow("non BMP letter") << u"𠀀 x"_s << u"𠀀 x"_s;
    }
    void foldKey()
    {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        QCOMPARE(TextNormalize::foldKey(input), expected);
    }

    // T-041 example: "isik" finds "Işık", "IŞIK" finds "ışık".
    void searchEquivalence()
    {
        QCOMPARE(TextNormalize::fold(u"isik"), TextNormalize::fold(u"Işık"));
        QCOMPARE(TextNormalize::fold(u"IŞIK"), TextNormalize::fold(u"ışık"));
        QCOMPARE(TextNormalize::fold(u"inception"), TextNormalize::fold(u"Inception"));
        QCOMPARE(TextNormalize::fold(u"Dizi Adı"_s.normalized(QString::NormalizationForm_D)),
                 TextNormalize::fold(u"dizi adi"));
    }
};

QTEST_GUILESS_MAIN(TestTextNormalize)
#include "tst_text_normalize.moc"
