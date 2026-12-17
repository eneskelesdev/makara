// SPDX-License-Identifier: GPL-3.0-or-later
// T-039 (US-027): the order of the online subtitle results and the language codes the service is asked for.
#include "player/OnlineSubtitleService.h"

#include <QtTest>

using namespace Qt::StringLiterals;

namespace {

OpenSubtitlesResult result(qint64 id, const QString &language, int downloads, bool hashMatch = false)
{
    OpenSubtitlesResult row;
    row.fileId = id;
    row.language = language;
    row.downloadCount = downloads;
    row.hashMatch = hashMatch;
    return row;
}

} // namespace

class TestSubtitleResultSort : public QObject
{
    Q_OBJECT

private slots:
    void matchThenLanguageThenDownloads()
    {
        QList<OpenSubtitlesResult> results{
            result(1, u"de"_s, 99999),   result(2, u"en"_s, 500),     result(3, u"tr"_s, 10),
            result(4, u"en"_s, 9000),    result(5, u"en"_s, 1, true), result(6, u"tr"_s, 700),
            result(7, u"tr"_s, 0, true), result(8, u"pt-BR"_s, 5),    result(9, u"tr"_s, 10),
        };
        OnlineSubtitleService::sort(results, {u"tr"_s, u"en"_s, u"pt"_s});
        QList<qint64> order;
        for (const OpenSubtitlesResult &row : std::as_const(results)) {
            order.append(row.fileId);
        }
        // 3 and 9 are equal: they keep the service's order.
        QCOMPARE(order, (QList<qint64>{7, 5, 6, 3, 9, 4, 2, 8, 1}));
    }

    void regionsOfTheService()
    {
        QCOMPARE(OnlineSubtitleService::serviceLanguages({u"tr"_s, u"pt"_s, u"zh"_s}),
                 (QStringList{u"tr"_s, u"pt-pt"_s, u"pt-br"_s, u"zh-cn"_s, u"zh-tw"_s}));
        QVERIFY(OnlineSubtitleService::serviceLanguages({}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSubtitleResultSort)
#include "tst_subtitle_result_sort.moc"
