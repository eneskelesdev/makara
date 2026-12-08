// SPDX-License-Identifier: GPL-3.0-or-later
// T-046: LanguageManager and Fmt are makara_services classes (ADR-010 update). This test links makara_services only,
// never the Makara QML module: a service (Fmt) uses LanguageManager without a target cycle, and the classes do not
// register themselves with QML (only the QML_FOREIGN structs in makara_qml do).
#include "TempDataDir.h"
#include "platform/Fmt.h"
#include "platform/LanguageManager.h"

#include <QQmlEngine>
#include <QtTest>

#include <memory>

class TestServicesLayering : public QObject
{
    Q_OBJECT

private slots:
    void serviceUsesLanguageManagerWithoutQmlModule()
    {
        const TempDataDir dir;
        LanguageManager languages({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf"))});
        const Fmt fmt(&languages);

        languages.setLanguage(QStringLiteral("tr"));
        QCOMPARE(fmt.decimal(23.976, 2), QStringLiteral("23,98"));
        languages.setLanguage(QStringLiteral("en"));
        QCOMPARE(fmt.decimal(23.976, 2), QStringLiteral("23.98"));
    }

    void classesDoNotSelfRegisterWithQml()
    {
        QCOMPARE(qmlTypeId("Makara", 1, 0, "LanguageManager"), -1);
        QCOMPARE(qmlTypeId("Makara", 1, 0, "Fmt"), -1);
    }
};

QTEST_GUILESS_MAIN(TestServicesLayering)
#include "tst_services_layering.moc"
