// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppInfo.h"

#include <QtTest>

class TestAppInfo : public QObject
{
    Q_OBJECT

private slots:
    void nameIsMakara()
    {
        QCOMPARE(AppInfo::kName, QLatin1StringView("Makara"));
        QCOMPARE(AppInfo::kExecutableName, QLatin1StringView("makara"));
        QCOMPARE(AppInfo::kOrganizationDomain, QLatin1StringView("makara.local"));
        QCOMPARE(AppInfo::kQmlUri, QLatin1StringView("Makara"));
    }

    void versionComesFromCMakeProject()
    {
        QCOMPARE(AppInfo::kVersion, QLatin1StringView(MAKARA_EXPECTED_VERSION));
        QCOMPARE(AppInfo::kVersion, QLatin1StringView("0.1.0"));
    }
};

QTEST_GUILESS_MAIN(TestAppInfo)
#include "tst_app_info.moc"
