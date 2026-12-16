// SPDX-License-Identifier: GPL-3.0-or-later
// T-037: OsHash. The published vectors need large video files (breakdance.avi, 12 MB: 8e245d9679d31e12), so that one
// runs only with MAKARA_OSHASH_SAMPLE=<breakdance.avi>; the others are computed by hand from the definition.
#include "OsHash.h"

#include <QBuffer>
#include <QTemporaryDir>
#include <QtConcurrentRun>
#include <QtTest>

using namespace Qt::StringLiterals;

namespace {

QString hashOf(QByteArray data)
{
    QBuffer buffer(&data);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }
    return OsHash::compute(buffer).value_or(u"error"_s);
}

// `size` zero bytes with the byte `value` at each of `offsets`.
QByteArray zerosWith(qsizetype size, std::initializer_list<qsizetype> offsets, char value)
{
    QByteArray data(size, '\0');
    for (const qsizetype offset : offsets) {
        data[offset] = value;
    }
    return data;
}

} // namespace

class TestOsHash : public QObject
{
    Q_OBJECT

private slots:
    void vectors_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<QString>("hash");
        constexpr qsizetype kMin = 131072;
        QTest::newRow("zeros: the size only, 16 digits") << QByteArray(kMin, '\0') << u"0000000000020000"_s;
        QTest::newRow("first byte is the lowest") << zerosWith(kMin, {0}, '\x05') << u"0000000000020005"_s;
        QTest::newRow("eighth byte is the highest") << zerosWith(kMin, {7}, '\x7f') << u"7f00000000020000"_s;
        QTest::newRow("head and tail are added") << zerosWith(kMin, {0, kMin - 8}, '\x05') << u"000000000002000a"_s;
        QTest::newRow("the middle does not count")
            << zerosWith(kMin + 1000, {65536, kMin + 1000 - 65537}, '\x05') << u"00000000000203e8"_s;
        // 16384 words of 2^64 - 1 are -16384; plus 131072.
        QTest::newRow("overflow wraps") << QByteArray(kMin, '\xff') << u"000000000001c000"_s;
    }
    void vectors()
    {
        QFETCH(QByteArray, data);
        QTEST(hashOf(data), "hash");
    }

    void smallFilesHaveNoHash()
    {
        for (const qsizetype size : {0, 65536, 131071}) {
            QByteArray data(size, 'x');
            QBuffer buffer(&data);
            QVERIFY(buffer.open(QIODevice::ReadOnly));
            const auto hash = OsHash::compute(buffer);
            QVERIFY(!hash);
            QCOMPARE(hash.error().code, ErrorCode::InvalidArgument);
        }
    }

    void filesOnAWorkerThread()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"film ğ.mkv"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(zerosWith(131072, {0}, '\x05')), 131072);
        file.close();
        auto hash = QtConcurrent::run([path] { return OsHash::compute(path); });
        QCOMPARE(hash.result().value_or(QString()), u"0000000000020005"_s);

        const auto missing = OsHash::compute(dir.filePath(u"yok.mkv"_s));
        QVERIFY(!missing);
        QCOMPARE(missing.error().code, ErrorCode::IoError);
    }

    void publishedVector()
    {
        const QString sample = qEnvironmentVariable("MAKARA_OSHASH_SAMPLE");
        if (sample.isEmpty()) {
            QSKIP("set MAKARA_OSHASH_SAMPLE to OpenSubtitles' breakdance.avi");
        }
        QCOMPARE(OsHash::compute(sample).value_or(QString()), u"8e245d9679d31e12"_s);
    }
};

QTEST_GUILESS_MAIN(TestOsHash)
#include "tst_os_hash.moc"
