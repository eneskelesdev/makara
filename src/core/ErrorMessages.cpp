// SPDX-License-Identifier: GPL-3.0-or-later
#include "ErrorMessages.h"

#include <QtGlobal>

const char *errorMessageId(ErrorCode code)
{
    switch (code) {
    case ErrorCode::Unknown:
    case ErrorCode::InvalidArgument:
        break;
    case ErrorCode::NotFound:
        //% "The file or folder wasn’t found."
        return QT_TRID_NOOP("err_not_found");
    case ErrorCode::IoError:
        //% "A folder or file couldn’t be created or read. Check the permissions and the free disk space."
        return QT_TRID_NOOP("err_io");
    case ErrorCode::DatabaseOpenFailed:
        //% "The database is damaged or can’t be read."
        return QT_TRID_NOOP("err_db_open");
    case ErrorCode::DatabaseMigrationFailed:
        //% "The database couldn’t be upgraded to this version of Makara. Your library data was not deleted."
        return QT_TRID_NOOP("err_db_migration");
    case ErrorCode::DatabaseSchemaTooNew:
        //% "The database was created by a newer version of Makara. Update Makara to open it."
        return QT_TRID_NOOP("err_db_too_new");
    case ErrorCode::DatabaseQueryFailed:
    case ErrorCode::ConstraintViolation:
        //% "A database operation failed."
        return QT_TRID_NOOP("err_db_query");
    case ErrorCode::Offline:
        //% "No connection. Check your internet connection and try again."
        return QT_TRID_NOOP("err_offline");
    case ErrorCode::Timeout:
        //% "The server didn’t answer in time. Try again later."
        return QT_TRID_NOOP("err_timeout");
    case ErrorCode::Unauthorized:
        //% "The API key or the sign-in details are invalid."
        return QT_TRID_NOOP("err_unauthorized");
    case ErrorCode::RateLimited:
        //% "Too many requests. Try again in a little while."
        return QT_TRID_NOOP("err_rate_limited");
    case ErrorCode::ServerError:
        //% "The server reported an error. Try again later."
        return QT_TRID_NOOP("err_server");
    case ErrorCode::ParseError:
        //% "The server sent an unexpected answer."
        return QT_TRID_NOOP("err_parse");
    }
    //% "An unexpected error occurred."
    return QT_TRID_NOOP("err_unknown");
}
