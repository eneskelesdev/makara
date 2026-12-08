// SPDX-License-Identifier: GPL-3.0-or-later
// Every token in docs/design/tokens.css must exist in qml/Theme.qml under its camelCase name, with the same value.
#include <QColor>
#include <QFile>
#include <QGuiApplication>
#include <QMetaProperty>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QRegularExpression>
#include <QtTest>

#include <cmath>
#include <optional>

namespace {

struct Token
{
    QString cssName; // e.g. "color-bg-surface-2"
    QString value;   // raw CSS value, e.g. "#1D222D", "rgba(244, 184, 96, 0.14)", "56px"
};

QString toCamelCase(const QString &cssName)
{
    const QStringList parts = cssName.split(QLatin1Char('-'), Qt::SkipEmptyParts);
    QString result = parts.value(0);
    for (qsizetype i = 1; i < parts.size(); ++i) {
        QString part = parts.at(i);
        part[0] = part.at(0).toUpper();
        result += part;
    }
    return result;
}

// Parses the first :root block (the reduced-motion override block is intentionally ignored).
QList<Token> readTokens(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    QString css = QString::fromUtf8(file.readAll());
    css.remove(QRegularExpression(QStringLiteral(R"(/\*.*?\*/)"), QRegularExpression::DotMatchesEverythingOption));
    const qsizetype rootStart = css.indexOf(QStringLiteral(":root"));
    const qsizetype rootEnd = css.indexOf(QLatin1Char('}'), rootStart);
    const QString root = css.mid(rootStart, rootEnd - rootStart);

    QList<Token> tokens;
    static const QRegularExpression declaration(QStringLiteral(R"(--([a-z0-9-]+)\s*:\s*([^;]+);)"));
    for (auto it = declaration.globalMatch(root); it.hasNext();) {
        const auto match = it.next();
        tokens.append({.cssName = match.captured(1), .value = match.captured(2).simplified()});
    }
    return tokens;
}

std::optional<QColor> parseCssColor(const QString &value)
{
    static const QRegularExpression hex(QStringLiteral(R"(^#[0-9A-Fa-f]{6}$)"));
    static const QRegularExpression rgba(
        QStringLiteral(R"(^rgba\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*([0-9.]+)\s*\)$)"));
    if (hex.match(value).hasMatch()) {
        return QColor(value);
    }
    if (const auto m = rgba.match(value); m.hasMatch()) {
        const int alpha = static_cast<int>(std::lround(m.captured(4).toDouble() * 255.0));
        return QColor(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt(), alpha);
    }
    return std::nullopt;
}

std::optional<double> parseCssNumber(const QString &value)
{
    static const QRegularExpression number(QStringLiteral(R"(^(-?[0-9.]+)(px|ms)?$)"));
    if (const auto m = number.match(value); m.hasMatch()) {
        return m.captured(1).toDouble();
    }
    return std::nullopt;
}

bool hasPropertyWithPrefix(const QObject *object, const QString &prefix)
{
    const QMetaObject *meta = object->metaObject();
    for (int i = 0; i < meta->propertyCount(); ++i) {
        if (QString::fromLatin1(meta->property(i).name()).startsWith(prefix)) {
            return true;
        }
    }
    return false;
}

} // namespace

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestThemeTokens : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_theme = m_engine.singletonInstance<QObject *>("Makara", "Theme");
        QVERIFY2(m_theme != nullptr, "Theme singleton could not be created");
        m_tokens = readTokens(QStringLiteral(MAKARA_TOKENS_CSS));
        QVERIFY2(m_tokens.size() > 100, "tokens.css could not be parsed");
    }

    void camelCaseConversion()
    {
        QCOMPARE(toCamelCase(QStringLiteral("color-bg-base")), QStringLiteral("colorBgBase"));
        QCOMPARE(toCamelCase(QStringLiteral("color-bg-surface-2")), QStringLiteral("colorBgSurface2"));
        QCOMPARE(toCamelCase(QStringLiteral("space-4")), QStringLiteral("space4"));
        QCOMPARE(toCamelCase(QStringLiteral("type-hero-size-sm")), QStringLiteral("typeHeroSizeSm"));
    }

    void everyTokenExists_data()
    {
        QTest::addColumn<QString>("cssName");
        for (const Token &token : std::as_const(m_tokens)) {
            QTest::newRow(qPrintable(token.cssName)) << token.cssName;
        }
    }

    void everyTokenExists()
    {
        QFETCH(QString, cssName);
        const QString name = toCamelCase(cssName);
        // Composite tokens (shadows) are split into <name>Color/<name>Blur/<name>VerticalOffset.
        QVERIFY2(m_theme->property(qPrintable(name)).isValid() || hasPropertyWithPrefix(m_theme, name),
                 qPrintable(QStringLiteral("Theme.%1 missing for --%2").arg(name, cssName)));
    }

    void tokenValuesMatch_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("value");
        for (const Token &token : std::as_const(m_tokens)) {
            const QString value = resolvedValue(token);
            if (parseCssColor(value) || parseCssNumber(value)) {
                QTest::newRow(qPrintable(token.cssName)) << toCamelCase(token.cssName) << value;
            }
        }
    }

    void tokenValuesMatch()
    {
        QFETCH(QString, name);
        QFETCH(QString, value);
        const QVariant actual = m_theme->property(qPrintable(name));
        QVERIFY2(actual.isValid(), qPrintable(QStringLiteral("Theme.%1 missing").arg(name)));
        if (const auto color = parseCssColor(value)) {
            QCOMPARE(actual.value<QColor>(), *color);
        } else if (const auto number = parseCssNumber(value)) {
            QCOMPARE(actual.toDouble(), *number);
        } else {
            QFAIL("row is neither a color nor a number");
        }
    }

    // Tokens whose CSS value is not a plain color or number; each one is verified explicitly below. A new
    // composite token in tokens.css fails here until Theme.qml and this test are extended.
    void compositeTokenListIsKnown()
    {
        QStringList composite;
        for (const Token &token : std::as_const(m_tokens)) {
            const QString value = resolvedValue(token);
            if (!parseCssColor(value) && !parseCssNumber(value)) {
                composite.append(token.cssName);
            }
        }
        const QStringList expected{
            QStringLiteral("scrim-left"),       QStringLiteral("scrim-bottom"),
            QStringLiteral("scrim-player-top"), QStringLiteral("scrim-player-bottom"),
            QStringLiteral("font-family-ui"),   QStringLiteral("font-family-mono"),
            QStringLiteral("shadow-1"),         QStringLiteral("shadow-2"),
            QStringLiteral("ease-out"),         QStringLiteral("ease-in-out"),
        };
        QCOMPARE(composite, expected);
    }

    void compositeTokens()
    {
        QCOMPARE(m_theme->property("fontFamilyUi").toString(), QStringLiteral("Ubuntu Sans"));
        QCOMPARE(m_theme->property("fontFamilyUiFallback").toString(), QStringLiteral("Noto Sans"));
        QCOMPARE(m_theme->property("fontFamilyMono").toString(), QStringLiteral("Ubuntu Sans Mono"));
        QCOMPARE(m_theme->property("easeOut").toInt(), static_cast<int>(QEasingCurve::OutCubic));
        QCOMPARE(m_theme->property("easeInOut").toInt(), static_cast<int>(QEasingCurve::InOutCubic));
        QCOMPARE(m_theme->property("shadow1Color").value<QColor>(), QColor(0, 0, 0, 102));
        QCOMPARE(m_theme->property("shadow2Color").value<QColor>(), QColor(0, 0, 0, 140));
        QCOMPARE(m_theme->property("shadow1VerticalOffset").toInt(), 2);
        QCOMPARE(m_theme->property("shadow2VerticalOffset").toInt(), 12);
        for (const char *gradient : {"scrimLeft", "scrimBottom", "scrimPlayerTop", "scrimPlayerBottom"}) {
            QVERIFY2(m_theme->property(gradient).value<QObject *>() != nullptr, gradient);
        }
    }

private:
    QString resolvedValue(const Token &token) const
    {
        static const QRegularExpression reference(QStringLiteral(R"(^var\(--([a-z0-9-]+)\)$)"));
        if (const auto m = reference.match(token.value); m.hasMatch()) {
            for (const Token &other : m_tokens) {
                if (other.cssName == m.captured(1)) {
                    return other.value;
                }
            }
        }
        return token.value;
    }

    QQmlEngine m_engine;
    QObject *m_theme = nullptr;
    QList<Token> m_tokens;
};

QTEST_MAIN(TestThemeTokens)
#include "tst_theme_tokens.moc"
