// SPDX-License-Identifier: GPL-3.0-or-later
// T-018: the system's reduce-motion choice (QML singleton `Motion`): portal values of GNOME's enable-animations,
// `reduced` change notification, and the QML singleton without an installed instance (never touches D-Bus).
#include "platform/MotionPreference.h"

#include <QDBusVariant>
#include <QSignalSpy>
#include <QtTest>

class TestMotionPreference : public QObject
{
    Q_OBJECT

private slots:
    void portalValues_data()
    {
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<int>("expected"); // -1 = not a value, 0 = motion on, 1 = reduced

        QTest::newRow("animations on") << QVariant(true) << 0;
        QTest::newRow("animations off") << QVariant(false) << 1;
        // ReadOne answers with one variant, Read (portal version 1) with a variant in a variant.
        QTest::newRow("ReadOne") << QVariant::fromValue(QDBusVariant(false)) << 1;
        QTest::newRow("Read") << QVariant::fromValue(QDBusVariant(QVariant::fromValue(QDBusVariant(true)))) << 0;
        QTest::newRow("string") << QVariant(QStringLiteral("false")) << -1;
        QTest::newRow("int") << QVariant(0) << -1;
        QTest::newRow("empty") << QVariant() << -1;
    }

    void portalValues()
    {
        QFETCH(QVariant, value);
        QFETCH(int, expected);
        const std::optional<bool> reduced = MotionPreference::reducedFromPortalValue(value);
        if (expected < 0) {
            QVERIFY(!reduced.has_value());
        } else {
            QVERIFY(reduced.has_value());
            QCOMPARE(*reduced, expected == 1);
        }
    }

    void reducedNotifiesChangesOnly()
    {
        MotionPreference motion;
        QVERIFY(!motion.reduced());
        QSignalSpy changed(&motion, &MotionPreference::reducedChanged);
        motion.setReduced(false);
        QCOMPARE(changed.size(), 0);
        motion.setReduced(true);
        QCOMPARE(changed.size(), 1);
        QVERIFY(motion.reduced());
        motion.setReduced(true);
        QCOMPARE(changed.size(), 1);
        motion.setReduced(false);
        QCOMPARE(changed.size(), 2);
    }

    void singletonUsesTheInstalledInstance()
    {
        QCOMPARE(MotionPreference::current(), nullptr);
        // No installed instance: a fresh one per engine, motion on.
        std::unique_ptr<MotionPreference> own(MotionPreference::create(nullptr, nullptr));
        QVERIFY(own != nullptr);
        QVERIFY(!own->reduced());
        MotionPreference installed;
        installed.setReduced(true);
        MotionPreference::setCurrent(&installed);
        QCOMPARE(MotionPreference::create(nullptr, nullptr), &installed);
        MotionPreference::setCurrent(nullptr);
    }
};

QTEST_GUILESS_MAIN(TestMotionPreference)
#include "tst_motion_preference.moc"
