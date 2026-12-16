// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

// A row of THIRD_PARTY.md. QML value type `thirdPartyComponent`.
struct ThirdPartyComponent
{
    Q_GADGET
    Q_PROPERTY(QString name MEMBER name FINAL)
    Q_PROPERTY(QString license MEMBER license FINAL)

public:
    QString name;
    QString license;

    friend bool operator==(const ThirdPartyComponent &, const ThirdPartyComponent &) = default;
};

// Facts of Settings > About (US-025; QML singleton `About`). The components come from THIRD_PARTY.md itself, which is
// embedded as a resource (qml/CMakeLists.txt): the screen and the file cannot differ.
class AboutInfo : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString version READ version CONSTANT FINAL)
    Q_PROPERTY(QString license READ license CONSTANT FINAL) // SPDX identifier of Makara's own licence
    Q_PROPERTY(QUrl licenseUrl READ licenseUrl CONSTANT FINAL)
    Q_PROPERTY(QList<ThirdPartyComponent> components READ components CONSTANT FINAL)
    // This build has the OpenSubtitles features (AppInfo::kOpenSubtitles): their attribution is shown.
    Q_PROPERTY(bool openSubtitles READ openSubtitles CONSTANT FINAL)

public:
    explicit AboutInfo(QObject *parent = nullptr);

    [[nodiscard]] static QString version();
    [[nodiscard]] static QString license();
    [[nodiscard]] static QUrl licenseUrl();
    [[nodiscard]] QList<ThirdPartyComponent> components() const { return m_components; }
    [[nodiscard]] static bool openSubtitles();

    // The component table (first one with the columns "Component" and "License") without the remarks in parentheses.
    [[nodiscard]] static QList<ThirdPartyComponent> parse(const QString &markdown);

private:
    QList<ThirdPartyComponent> m_components;
};
