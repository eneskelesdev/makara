// SPDX-License-Identifier: GPL-3.0-or-later
// T-047: errorMessageId(ErrorCode) (ADR-010): every code has a user-facing translation ID with a finished translation
// in both catalogs; the start-up error kinds (profile folder, damaged database, newer database) read differently.
#include "ErrorMessages.h"

#include <QFile>
#include <QSet>
#include <QXmlStreamReader>
#include <QtTest>

#include <vector>

namespace {

const std::vector<ErrorCode> &allCodes()
{
    static const std::vector<ErrorCode> codes{
        ErrorCode::Unknown,
        ErrorCode::InvalidArgument,
        ErrorCode::NotFound,
        ErrorCode::IoError,
        ErrorCode::DatabaseOpenFailed,
        ErrorCode::DatabaseMigrationFailed,
        ErrorCode::DatabaseSchemaTooNew,
        ErrorCode::DatabaseQueryFailed,
        ErrorCode::ConstraintViolation,
        ErrorCode::Offline,
        ErrorCode::Timeout,
        ErrorCode::Unauthorized,
        ErrorCode::RateLimited,
        ErrorCode::ServerError,
        ErrorCode::ParseError,
    };
    return codes;
}

// IDs of the messages of a .ts file that have a non-empty, finished translation.
QSet<QString> finishedIds(const QString &path)
{
    QSet<QString> ids;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return ids;
    }
    QXmlStreamReader xml(&file);
    QString currentId;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == u"message") {
            currentId = xml.attributes().value(u"id").toString();
        } else if (xml.isStartElement() && xml.name() == u"translation") {
            const bool unfinished = xml.attributes().hasAttribute(u"type");
            const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            if (!unfinished && !text.isEmpty() && !currentId.isEmpty()) {
                ids.insert(currentId);
            }
        }
    }
    if (xml.hasError()) {
        ids.clear(); // a catalog that does not parse fails the test
    }
    return ids;
}

} // namespace

class TestErrorMessages : public QObject
{
    Q_OBJECT

private slots:
    void mapsTheStartupErrors_data()
    {
        QTest::addColumn<ErrorCode>("code");
        QTest::addColumn<QString>("id");
        QTest::newRow("profile folder") << ErrorCode::IoError << QStringLiteral("err_io");
        QTest::newRow("damaged database") << ErrorCode::DatabaseOpenFailed << QStringLiteral("err_db_open");
        QTest::newRow("migration") << ErrorCode::DatabaseMigrationFailed << QStringLiteral("err_db_migration");
        QTest::newRow("newer database") << ErrorCode::DatabaseSchemaTooNew << QStringLiteral("err_db_too_new");
        QTest::newRow("query") << ErrorCode::DatabaseQueryFailed << QStringLiteral("err_db_query");
        QTest::newRow("constraint") << ErrorCode::ConstraintViolation << QStringLiteral("err_db_query");
        QTest::newRow("unknown") << ErrorCode::Unknown << QStringLiteral("err_unknown");
        QTest::newRow("invalid argument") << ErrorCode::InvalidArgument << QStringLiteral("err_unknown");
        QTest::newRow("not found") << ErrorCode::NotFound << QStringLiteral("err_not_found");
        QTest::newRow("offline") << ErrorCode::Offline << QStringLiteral("err_offline");
        QTest::newRow("timeout") << ErrorCode::Timeout << QStringLiteral("err_timeout");
        QTest::newRow("unauthorized") << ErrorCode::Unauthorized << QStringLiteral("err_unauthorized");
        QTest::newRow("rate limited") << ErrorCode::RateLimited << QStringLiteral("err_rate_limited");
        QTest::newRow("server") << ErrorCode::ServerError << QStringLiteral("err_server");
        QTest::newRow("parse") << ErrorCode::ParseError << QStringLiteral("err_parse");
    }

    void mapsTheStartupErrors()
    {
        QFETCH(ErrorCode, code);
        QFETCH(QString, id);
        QCOMPARE(QString::fromLatin1(errorMessageId(code)), id);
    }

    // The three start-up failures the window explains must not share a sentence.
    void startupKindsAreDistinct()
    {
        const QSet<QString> ids{
            QString::fromLatin1(errorMessageId(ErrorCode::IoError)),
            QString::fromLatin1(errorMessageId(ErrorCode::DatabaseOpenFailed)),
            QString::fromLatin1(errorMessageId(ErrorCode::DatabaseSchemaTooNew)),
        };
        QCOMPARE(ids.size(), 3);
    }

    void everyIdIsTranslatedInBothCatalogs_data()
    {
        QTest::addColumn<QString>("language");
        QTest::newRow("tr") << QStringLiteral("tr");
        QTest::newRow("en") << QStringLiteral("en");
    }

    void everyIdIsTranslatedInBothCatalogs()
    {
        QFETCH(QString, language);
        const QSet<QString> finished =
            finishedIds(QStringLiteral(MAKARA_SOURCE_DIR "/i18n/makara_%1.ts").arg(language));
        QVERIFY(!finished.isEmpty());
        for (const ErrorCode code : allCodes()) {
            const char *id = errorMessageId(code);
            QVERIFY(id != nullptr);
            QVERIFY2(finished.contains(QString::fromLatin1(id)),
                     qPrintable(
                         QStringLiteral("%1 -> %2 missing in makara_%3.ts")
                             .arg(QString::fromLatin1(errorCodeName(code).data()), QString::fromLatin1(id), language)));
        }
    }
};

QTEST_GUILESS_MAIN(TestErrorMessages)
#include "tst_error_messages.moc"
