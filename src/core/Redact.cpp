// SPDX-License-Identifier: GPL-3.0-or-later
#include "Redact.h"

#include <QUrlQuery>

namespace {
constexpr qsizetype kVisibleTail = 4;
const QString kEllipsis = QStringLiteral("…");
} // namespace

QString redactSecret(QStringView secret)
{
    if (secret.isEmpty()) {
        return {};
    }
    if (secret.size() <= kVisibleTail) {
        return kEllipsis;
    }
    return kEllipsis + secret.right(kVisibleTail).toString();
}

QString redactUrl(const QUrl &url, const QStringList &secretParams)
{
    QUrl copy = url.adjusted(QUrl::RemoveUserInfo);
    if (copy.hasQuery()) {
        QUrlQuery query(copy);
        auto items = query.queryItems(QUrl::FullyDecoded);
        for (auto &[name, value] : items) {
            if (secretParams.contains(name)) {
                value = redactSecret(value);
            }
        }
        QUrlQuery redacted;
        redacted.setQueryItems(items);
        copy.setQuery(redacted);
    }
    return copy.toString(QUrl::PrettyDecoded);
}

QString scrubSecrets(QString text, const QStringList &secrets)
{
    for (const QString &secret : secrets) {
        if (secret.isEmpty()) {
            continue;
        }
        const QString masked = redactSecret(secret);
        text.replace(secret, masked);
        const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(secret));
        if (encoded != secret) {
            text.replace(encoded, masked);
        }
    }
    return text;
}
