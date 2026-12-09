// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal helpers of the repositories: optional values <-> SQL NULL. Not part of the data layer's interface.

#include <QString>
#include <QVariant>

#include <optional>

namespace SqlValues {

// std::nullopt binds as NULL.
template <typename T>
[[nodiscard]] QVariant bindOptional(const std::optional<T> &value)
{
    return value ? QVariant::fromValue(*value) : QVariant();
}

// Empty strings are stored as NULL; NULL reads back as a null QString.
[[nodiscard]] inline QVariant bindText(const QString &value)
{
    return value.isEmpty() ? QVariant() : QVariant(value);
}

[[nodiscard]] inline QString text(const QVariant &value)
{
    return value.isNull() ? QString() : value.toString();
}

[[nodiscard]] inline std::optional<int> optionalInt(const QVariant &value)
{
    return value.isNull() ? std::nullopt : std::optional<int>(value.toInt());
}

[[nodiscard]] inline std::optional<qint64> optionalInt64(const QVariant &value)
{
    return value.isNull() ? std::nullopt : std::optional<qint64>(value.toLongLong());
}

[[nodiscard]] inline std::optional<double> optionalDouble(const QVariant &value)
{
    return value.isNull() ? std::nullopt : std::optional<double>(value.toDouble());
}

} // namespace SqlValues
