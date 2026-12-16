// SPDX-License-Identifier: GPL-3.0-or-later
// T-035 (US-025): AboutInfo reads the component table of THIRD_PARTY.md.
#include "ui/AboutInfo.h"

#include <QFile>
#include <QTest>

using namespace Qt::StringLiterals;

class TestAboutInfo : public QObject
{
    Q_OBJECT

private slots:
    void parsesTheTable()
    {
        const QString text = u"# Title\n\n| Other | Table |\n|---|---|\n| a | b |\n\n"
                             "| Component | Version | License |\n|---|---|---|\n"
                             "| Qt (Core, Gui) | 6 | LGPL-3.0-only / GPL-3.0-only |\n"
                             "| libx (y) | 1 | ISC (`file.txt`) |\n\n| Late | 1 | MIT |\n"_s;
        const QList<ThirdPartyComponent> expected{{u"Qt"_s, u"LGPL-3.0-only / GPL-3.0-only"_s}, {u"libx"_s, u"ISC"_s}};
        QCOMPARE(AboutInfo::parse(text), expected);
        QVERIFY(AboutInfo::parse({}).isEmpty());
        QVERIFY(AboutInfo::parse(u"no table"_s).isEmpty());
    }

    void theRealFileNamesEveryMainComponent()
    {
        QFile file(QStringLiteral(MAKARA_SOURCE_DIR "/THIRD_PARTY.md"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QStringList names;
        for (const ThirdPartyComponent &component : AboutInfo::parse(QString::fromUtf8(file.readAll()))) {
            QVERIFY2(!component.license.isEmpty(), qPrintable(component.name));
            names.append(component.name);
        }
        for (const QString &name : {u"Qt"_s, u"libmpv"_s, u"FFmpeg"_s, u"MpvQt"_s, u"QtKeychain"_s, u"SQLite"_s,
                                    u"libudev"_s, u"Lucide icons"_s}) {
            QVERIFY2(names.contains(name), qPrintable(name));
        }
    }
};

QTEST_GUILESS_MAIN(TestAboutInfo)
#include "tst_about_info.moc"
