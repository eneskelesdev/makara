// SPDX-License-Identifier: GPL-3.0-or-later
// SqlScript::splitStatements: migration scripts are executed statement by statement (QSQLITE runs only the first).
#include "SqlScript.h"

#include <QtTest>

class TestSqlScript : public QObject
{
    Q_OBJECT

private slots:
    void splitsOnSemicolons()
    {
        const QStringList statements = SqlScript::splitStatements(
            QStringLiteral("CREATE TABLE a (x INTEGER);\nCREATE INDEX i ON a(x);\n\nINSERT INTO a VALUES (1)"));
        QCOMPARE(statements,
                 QStringList({QStringLiteral("CREATE TABLE a (x INTEGER)"), QStringLiteral("CREATE INDEX i ON a(x)"),
                              QStringLiteral("INSERT INTO a VALUES (1)")}));
    }

    void dropsCommentsAndEmptyStatements()
    {
        const QStringList statements = SqlScript::splitStatements(
            QStringLiteral("-- header; with a semicolon\n;;\nCREATE TABLE a (x /* inline; */ INTEGER); -- tail;\n"
                           "/* block\n comment; */"));
        QCOMPARE(statements.size(), 1);
        QVERIFY(statements.at(0).startsWith(QStringLiteral("CREATE TABLE a (x")));
        QVERIFY(!statements.at(0).contains(QStringLiteral("inline")));
    }

    void keepsSemicolonsInsideLiteralsAndIdentifiers()
    {
        const QStringList statements =
            SqlScript::splitStatements(QStringLiteral("INSERT INTO t VALUES ('a;b', 'it''s; fine');SELECT \"we;ird\", "
                                                      "[x;y], `z;w` FROM t;SELECT '--not a comment'"));
        QCOMPARE(statements.size(), 3);
        QCOMPARE(statements.at(0), QStringLiteral("INSERT INTO t VALUES ('a;b', 'it''s; fine')"));
        QCOMPARE(statements.at(1), QStringLiteral("SELECT \"we;ird\", [x;y], `z;w` FROM t"));
        QCOMPARE(statements.at(2), QStringLiteral("SELECT '--not a comment'"));
    }

    void keepsTriggerBodiesTogether()
    {
        const QStringList statements = SqlScript::splitStatements(
            QStringLiteral("CREATE TRIGGER trg AFTER INSERT ON a BEGIN\n  UPDATE b SET n = n + 1;\n  DELETE FROM c;\n"
                           "END;\nCREATE TABLE d (x)"));
        QCOMPARE(statements.size(), 2);
        QVERIFY(statements.at(0).endsWith(QStringLiteral("END")));
        QVERIFY(statements.at(0).contains(QStringLiteral("DELETE FROM c;")));
        QCOMPARE(statements.at(1), QStringLiteral("CREATE TABLE d (x)"));
    }

    void emptyScript()
    {
        QVERIFY(SqlScript::splitStatements(QString()).isEmpty());
        QVERIFY(SqlScript::splitStatements(QStringLiteral("  -- only a comment\n")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSqlScript)
#include "tst_sql_script.moc"
