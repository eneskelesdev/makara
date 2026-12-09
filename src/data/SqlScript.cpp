// SPDX-License-Identifier: GPL-3.0-or-later
#include "SqlScript.h"

#include <QRegularExpression>

namespace SqlScript {

namespace {

bool isTrigger(const QString &statement)
{
    static const QRegularExpression pattern(QStringLiteral(R"(^\s*CREATE\s+(TEMP\s+|TEMPORARY\s+)?TRIGGER\b)"),
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(statement).hasMatch();
}

bool endsWithEnd(const QString &statement)
{
    static const QRegularExpression pattern(QStringLiteral(R"(\bEND\s*$)"), QRegularExpression::CaseInsensitiveOption);
    return pattern.match(statement).hasMatch();
}

void flush(QString &current, QStringList &statements)
{
    const QString trimmed = current.trimmed();
    if (!trimmed.isEmpty()) {
        statements.append(trimmed);
    }
    current.clear();
}

} // namespace

QStringList splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    const qsizetype length = script.size();
    qsizetype i = 0;
    while (i < length) {
        const QChar c = script.at(i);
        const QChar next = i + 1 < length ? script.at(i + 1) : QChar();
        if (c == u'-' && next == u'-') { // line comment
            while (i < length && script.at(i) != u'\n') {
                ++i;
            }
            current.append(u' ');
            continue;
        }
        if (c == u'/' && next == u'*') { // block comment
            const qsizetype end = script.indexOf(QStringLiteral("*/"), i + 2);
            i = end < 0 ? length : end + 2;
            current.append(u' ');
            continue;
        }
        if (c == u'\'' || c == u'"' || c == u'`' || c == u'[') {
            const QChar close = c == u'[' ? QChar(u']') : c;
            current.append(c);
            ++i;
            while (i < length) {
                const QChar inner = script.at(i);
                current.append(inner);
                ++i;
                if (inner == close) {
                    // A doubled quote ('' or "") is an escaped quote inside the literal.
                    if (close != u']' && i < length && script.at(i) == close) {
                        current.append(close);
                        ++i;
                        continue;
                    }
                    break;
                }
            }
            continue;
        }
        if (c == u';') {
            if (isTrigger(current) && !endsWithEnd(current)) {
                current.append(c); // a ';' inside the trigger body
            } else {
                flush(current, statements);
            }
            ++i;
            continue;
        }
        current.append(c);
        ++i;
    }
    flush(current, statements);
    return statements;
}

} // namespace SqlScript
