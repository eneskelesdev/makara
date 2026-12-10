// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>
#include <QUrl>

// Masking of secrets for logs and error details (CLAUDE.md "Gizli bilgiler", US-001, ADR-007): a secret never appears
// in full; at most its last 4 characters are shown, after an ellipsis ("…1234").

// "…" + the last 4 characters; a secret of 4 characters or fewer becomes just "…" (showing it would show all of it).
// An empty string stays empty.
[[nodiscard]] QString redactSecret(QStringView secret);

// The URL as text with the value of every query item named in `secretParams` replaced by redactSecret(value), e.g.
// "https://api.themoviedb.org/3/movie/27205?api_key=…0000&language=tr-TR". User info (user:password@) is dropped.
[[nodiscard]] QString redactUrl(const QUrl &url, const QStringList &secretParams = {QStringLiteral("api_key")});

// `text` with every occurrence of every secret (plain and percent-encoded) replaced by redactSecret(secret). Use it
// on text that may echo a secret back, such as QNetworkReply::errorString() (it contains the full request URL).
[[nodiscard]] QString scrubSecrets(QString text, const QStringList &secrets);
