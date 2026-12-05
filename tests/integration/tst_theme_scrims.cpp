// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-001): composite Theme tokens that tst_theme_tokens only checks for existence. The scrim gradients must
// reproduce the stops of docs/design/tokens.css (CSS "0deg" = bottom-to-top, mirrored to QML positions), and the
// shadow / font-fallback tokens must carry the QML equivalents documented in tokens.css comments.
#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQmlListReference>
#include <QtTest>

#include <utility>
#include <vector>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

namespace {

constexpr int kVertical = 2;   // QQuickGradient::Vertical (= Qt::Vertical)
constexpr int kHorizontal = 1; // QQuickGradient::Horizontal (= Qt::Horizontal)

using Stops = std::vector<std::pair<double, QColor>>;

} // namespace

class TestThemeScrims : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_theme = m_engine.singletonInstance<QObject *>("Makara", "Theme");
        QVERIFY(m_theme != nullptr);
    }

    void scrimStops_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<int>("orientation");
        QTest::addColumn<Stops>("expected");

        // --scrim-left: linear-gradient(90deg, #0B0D12 0%, rgba(11,13,18,0.92) 28%, rgba(11,13,18,0.55) 55%,
        //               rgba(11,13,18,0) 80%) -> left to right
        QTest::newRow("scrimLeft") << QStringLiteral("scrimLeft") << kHorizontal
                                   << Stops{{0.0, QColor(11, 13, 18, 255)},
                                            {0.28, QColor(11, 13, 18, 235)},
                                            {0.55, QColor(11, 13, 18, 140)},
                                            {0.80, QColor(11, 13, 18, 0)}};
        // --scrim-bottom: linear-gradient(0deg, #0B0D12 0%, rgba(..,0.75) 22%, rgba(..,0) 55%) -> from the bottom
        QTest::newRow("scrimBottom") << QStringLiteral("scrimBottom") << kVertical
                                     << Stops{{0.45, QColor(11, 13, 18, 0)},
                                              {0.78, QColor(11, 13, 18, 191)},
                                              {1.0, QColor(11, 13, 18, 255)}};
        // --scrim-player-top: linear-gradient(180deg, rgba(0,0,0,0.70) 0%, rgba(0,0,0,0) 100%) -> top to bottom
        QTest::newRow("scrimPlayerTop") << QStringLiteral("scrimPlayerTop") << kVertical
                                        << Stops{{0.0, QColor(0, 0, 0, 179)}, {1.0, QColor(0, 0, 0, 0)}};
        // --scrim-player-bottom: linear-gradient(0deg, rgba(0,0,0,0.80) 0%, rgba(0,0,0,0) 100%) -> from the bottom
        QTest::newRow("scrimPlayerBottom") << QStringLiteral("scrimPlayerBottom") << kVertical
                                           << Stops{{0.0, QColor(0, 0, 0, 0)}, {1.0, QColor(0, 0, 0, 204)}};
    }

    void scrimStops()
    {
        QFETCH(QString, name);
        QFETCH(int, orientation);
        QFETCH(Stops, expected);

        auto *gradient = m_theme->property(qPrintable(name)).value<QObject *>();
        QVERIFY2(gradient != nullptr, qPrintable(name));
        QCOMPARE(gradient->property("orientation").toInt(), orientation);

        QQmlListReference stops(gradient, "stops");
        QVERIFY(stops.isValid());
        QCOMPARE(static_cast<size_t>(stops.count()), expected.size());
        for (qsizetype i = 0; i < stops.count(); ++i) {
            const QObject *stop = stops.at(i);
            QVERIFY(qFuzzyCompare(stop->property("position").toDouble() + 1.0, expected[i].first + 1.0));
            QCOMPARE(stop->property("color").value<QColor>(), expected[i].second);
        }
    }

    // tokens.css comments: shadow-1 -> shadowBlur 0.3, shadow-2 -> shadowBlur 0.8 (MultiEffect).
    void shadowBlur()
    {
        QCOMPARE(m_theme->property("shadow1Blur").toDouble(), 0.3);
        QCOMPARE(m_theme->property("shadow2Blur").toDouble(), 0.8);
    }

    // --font-family-mono: "Ubuntu Sans Mono", "Ubuntu Mono", ... -> first fallback kept.
    void monoFallback()
    {
        QCOMPARE(m_theme->property("fontFamilyMonoFallback").toString(), QStringLiteral("Ubuntu Mono"));
    }

    // tokens.css comments: font weights map to QML Font enum values.
    void fontWeights()
    {
        QCOMPARE(m_theme->property("fontWeightRegular").toInt(), static_cast<int>(QFont::Normal));
        QCOMPARE(m_theme->property("fontWeightMedium").toInt(), static_cast<int>(QFont::Medium));
        QCOMPARE(m_theme->property("fontWeightSemibold").toInt(), static_cast<int>(QFont::DemiBold));
        QCOMPARE(m_theme->property("fontWeightBold").toInt(), static_cast<int>(QFont::Bold));
        QCOMPARE(m_theme->property("fontWeightBlack").toInt(), static_cast<int>(QFont::ExtraBold));
    }

    // --focus-ring-color: var(--color-accent) must stay a binding to the accent, not a copy.
    void focusRingFollowsAccent()
    {
        QCOMPARE(m_theme->property("focusRingColor").value<QColor>(), m_theme->property("colorAccent").value<QColor>());
    }

private:
    QQmlEngine m_engine;
    QObject *m_theme = nullptr;
};

QTEST_MAIN(TestThemeScrims)
#include "tst_theme_scrims.moc"
