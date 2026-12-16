// SPDX-License-Identifier: GPL-3.0-or-later
#include "AboutInfo.h"

#include "AppInfo.h"
#include "ui/UiLog.h"

#include <QFile>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QStringList cellsOf(const QString &line)
{
    QStringList cells;
    if (line.startsWith(u'|') && line.endsWith(u'|') && line.size() > 1) {
        static const QRegularExpression remark(u"\\s*\\([^)]*\\)"_s);
        for (QString cell : line.sliced(1, line.size() - 2).split(u'|')) {
            cells.append(cell.remove(remark).trimmed());
        }
    }
    return cells;
}

} // namespace

AboutInfo::AboutInfo(QObject *parent)
    : QObject(parent)
{
    QFile file(u":/about/THIRD_PARTY.md"_s);
    if (file.open(QIODevice::ReadOnly)) {
        m_components = parse(QString::fromUtf8(file.readAll()));
    }
    if (m_components.isEmpty()) {
        qCWarning(lcUi) << "the list of third-party components is missing";
    }
}

QString AboutInfo::version()
{
    return AppInfo::kVersion.toString();
}

QString AboutInfo::license()
{
    return u"GPL-3.0-or-later"_s;
}

QUrl AboutInfo::licenseUrl()
{
    return QUrl(u"https://www.gnu.org/licenses/gpl-3.0.html"_s);
}

bool AboutInfo::openSubtitles()
{
    return AppInfo::kOpenSubtitles;
}

QList<ThirdPartyComponent> AboutInfo::parse(const QString &markdown)
{
    QList<ThirdPartyComponent> components;
    qsizetype name = -1;
    qsizetype license = -1;
    for (const QString &line : markdown.split(u'\n')) {
        const QStringList cells = cellsOf(line.trimmed());
        if (name < 0 || license < 0) {
            name = cells.indexOf(u"Component"_s);
            license = cells.indexOf(u"License"_s);
        } else if (cells.isEmpty()) {
            break; // the table ends
        } else if (cells.size() > std::max(name, license) && !cells.at(name).startsWith(u"--"_s)) {
            components.append({.name = cells.at(name), .license = cells.at(license)});
        }
    }
    return components;
}
