// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <string_view>

// Error value of every operation that can fail (ADR-010: std::expected<T, Error>, no exceptions). `detail` is for logs
// and tests only: it is never shown to the user and never contains secrets. User-facing messages map ErrorCode to a
// translation ID (errorMessageId, added with the first screen that shows an error).
enum class ErrorCode {
    Unknown,
    InvalidArgument,
    NotFound,
    IoError,
    DatabaseOpenFailed,      // the file cannot be opened / is not a database / pragmas rejected
    DatabaseMigrationFailed, // a migration script failed; the database stays at the previous version
    DatabaseSchemaTooNew,    // user_version is newer than the newest migration this build knows
    DatabaseQueryFailed,     // any other SQL error
    ConstraintViolation,     // UNIQUE / FOREIGN KEY / CHECK / NOT NULL
    // Network (HttpClient, ADR-004). NotFound above is also used for HTTP 404.
    Offline,      // no connection: host not found, connection refused, network unreachable, TLS failure
    Timeout,      // no answer within the transfer timeout
    Unauthorized, // HTTP 401 / 403 (invalid or missing API key)
    RateLimited,  // HTTP 429 still after every retry
    ServerError,  // HTTP 5xx and any other unexpected HTTP status
    ParseError,   // the answer is not the expected JSON
};

struct Error
{
    ErrorCode code = ErrorCode::Unknown;
    QString detail;
};

// Stable name of a code, for logs and test failure messages (e.g. "DatabaseMigrationFailed").
[[nodiscard]] constexpr std::string_view errorCodeName(ErrorCode code)
{
    switch (code) {
    case ErrorCode::Unknown:
        return "Unknown";
    case ErrorCode::InvalidArgument:
        return "InvalidArgument";
    case ErrorCode::NotFound:
        return "NotFound";
    case ErrorCode::IoError:
        return "IoError";
    case ErrorCode::DatabaseOpenFailed:
        return "DatabaseOpenFailed";
    case ErrorCode::DatabaseMigrationFailed:
        return "DatabaseMigrationFailed";
    case ErrorCode::DatabaseSchemaTooNew:
        return "DatabaseSchemaTooNew";
    case ErrorCode::DatabaseQueryFailed:
        return "DatabaseQueryFailed";
    case ErrorCode::ConstraintViolation:
        return "ConstraintViolation";
    case ErrorCode::Offline:
        return "Offline";
    case ErrorCode::Timeout:
        return "Timeout";
    case ErrorCode::Unauthorized:
        return "Unauthorized";
    case ErrorCode::RateLimited:
        return "RateLimited";
    case ErrorCode::ServerError:
        return "ServerError";
    case ErrorCode::ParseError:
        return "ParseError";
    }
    return "Unknown";
}
