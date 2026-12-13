// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

// User-facing text of an error (ADR-010): the translation ID of a short, plain-language sentence for every ErrorCode.
// Show it with qtTrId(errorMessageId(code)) (C++) or hand the translated text to QML; Error::detail is never shown.
// Every ID exists with a finished translation in i18n/makara_tr.ts and makara_en.ts.
[[nodiscard]] const char *errorMessageId(ErrorCode code);
