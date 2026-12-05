// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-002): the QML test hook (TestAppContext) registers itself as current for its engine, owns an isolated
// data/config directory while alive and restores the previous context and environment afterwards.
#include "TestAppContext.h"

#include <QFileInfo>
#include <QQmlEngine>
#include <QtTest>

#include <memory>

class TestTestAppContext : public QObject
{
    Q_OBJECT

private slots:
    void noContextOutsideATest() { QCOMPARE(TestAppContext::current(), nullptr); }

    void becomesCurrentAndOwnsAnIsolatedProfile()
    {
        QQmlEngine engine;
        const QByteArray outerData = qgetenv("MAKARA_DATA_DIR");
        QString root;
        {
            TestAppContext context(&engine);
            QCOMPARE(TestAppContext::current(), &context);
            QCOMPARE(context.engine(), &engine);
            QVERIFY(context.dataDir().isValid());
            root = context.dataDir().path();
            QVERIFY(QFileInfo(context.dataDir().dataPath()).isDir());
            QCOMPARE(qEnvironmentVariable("MAKARA_DATA_DIR"), context.dataDir().dataPath());
            QCOMPARE(qEnvironmentVariable("MAKARA_CONFIG_DIR"), context.dataDir().configPath());
        }
        QCOMPARE(TestAppContext::current(), nullptr);
        QVERIFY(!QFileInfo::exists(root));
        QCOMPARE(qgetenv("MAKARA_DATA_DIR"), outerData);
    }

    // qml_test_main.cpp replaces the context once per engine (reset, then create).
    void replacingTheContextLeavesNoStalePointer()
    {
        QQmlEngine first;
        QQmlEngine second;
        std::unique_ptr<TestAppContext> context = std::make_unique<TestAppContext>(&first);
        context.reset();
        context = std::make_unique<TestAppContext>(&second);
        QCOMPARE(TestAppContext::current(), context.get());
        QCOMPARE(TestAppContext::current()->engine(), &second);
        context.reset();
        QCOMPARE(TestAppContext::current(), nullptr);
    }

    void nestedContextsRestoreTheOuterOne()
    {
        QQmlEngine engine;
        TestAppContext outer(&engine);
        {
            TestAppContext inner(&engine);
            QCOMPARE(TestAppContext::current(), &inner);
        }
        QCOMPARE(TestAppContext::current(), &outer);
        QCOMPARE(qEnvironmentVariable("MAKARA_DATA_DIR"), outer.dataDir().dataPath());
    }
};

QTEST_GUILESS_MAIN(TestTestAppContext)
#include "tst_test_app_context.moc"
