// SPDX-License-Identifier: GPL-3.0-or-later
// Example `live` test (excluded from the default run). Live tests talk to the real TMDB / OpenSubtitles services and
// need real credentials from the environment; they skip without them. This placeholder only checks the key setup;
// real live checks arrive with the TMDB/OpenSubtitles clients. Run with: ctest --test-dir build/dev -L live
#include <QtTest>

class TestLiveExample : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (qEnvironmentVariable("MAKARA_TMDB_API_KEY").isEmpty()) {
            QSKIP("live tests need MAKARA_TMDB_API_KEY");
        }
    }

    void usesARealKey()
    {
        // The fake key of the offline tests must never reach the real service.
        QVERIFY(qEnvironmentVariable("MAKARA_TMDB_API_KEY") != u"test-key-0000");
    }
};

QTEST_GUILESS_MAIN(TestLiveExample)
#include "tst_live_example.moc"
