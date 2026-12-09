// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

// Qt's QSQLITE driver executes only the first statement of a query string, so migration scripts are split here.
// Splits on ';' outside string literals ('...'), quoted identifiers ("...", `...`, [...]) and comments (-- and /* */),
// and keeps CREATE TRIGGER ... BEGIN ... END; together. Comments are removed, empty statements dropped; the returned
// statements carry no trailing ';'.
namespace SqlScript {

[[nodiscard]] QStringList splitStatements(const QString &script);

} // namespace SqlScript
