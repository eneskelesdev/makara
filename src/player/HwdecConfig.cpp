// SPDX-License-Identifier: GPL-3.0-or-later
#include "HwdecConfig.h"

#include <QtGlobal>

namespace HwdecConfig {

namespace {

QString &storedCommandLineValue()
{
    static QString value;
    return value;
}

} // namespace

QString resolve(const QString &commandLineValue, const QString &environmentValue)
{
    for (const QString &candidate : {commandLineValue, environmentValue}) {
        const QString trimmed = candidate.trimmed();
        if (!trimmed.isEmpty()) {
            return trimmed;
        }
    }
    return QString(kDefault);
}

void setCommandLineValue(const QString &value)
{
    storedCommandLineValue() = value;
}

QString commandLineValue()
{
    return storedCommandLineValue();
}

QString effective()
{
    return resolve(commandLineValue(), qEnvironmentVariable(kEnvironmentVariable.data()));
}

} // namespace HwdecConfig
