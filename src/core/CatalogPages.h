// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QPointer>
#include <QSet>
#include <QUrlQuery>

// A refresh owns one reply at a time. Only the complete snapshot reaches the model.
struct CatalogPages {
    enum class Result { More, Complete, Invalid };
    QPointer<QNetworkReply> active;
    QJsonArray rows;

    QUrl nextUrl(QUrl base) const
    {
        if (page > 1) {
            QUrlQuery query(base);
            query.addQueryItem(QStringLiteral("page"), QString::number(page));
            base.setQuery(query);
        }
        return base;
    }

    bool cancel()
    {
        if (!active) return false;
        auto reply = active;
        *this = CatalogPages{};
        reply->abort();
        return true;
    }

    Result append(const QJsonObject &document, qsizetype bytes)
    {
        received += bytes;
        if (received > 8 * 1024 * 1024 || !document.value(QStringLiteral("data")).isArray())
            return Result::Invalid;
        const auto data = document.value(QStringLiteral("data")).toArray();
        const auto meta = document.value(QStringLiteral("meta")).toObject();
        const bool paginated = meta.contains(QStringLiteral("page")) || meta.contains(QStringLiteral("pages"));
        if (paginated) {
            const int pages = meta.value(QStringLiteral("pages")).toInt(-1);
            const int total = meta.value(QStringLiteral("total")).toInt(-1);
            if (meta.value(QStringLiteral("page")).toInt(-1) != page || pages < page || pages > 20
                || total < 0 || total > 2000 || data.size() > 100
                || (page > 1 && (pages != lastPage || total != expected)))
                return Result::Invalid;
            lastPage = pages;
            expected = total;
        } else if (page != 1 || data.size() > 2000) {
            return Result::Invalid;
        }

        QSet<QString> local;
        const auto before = rows.size();
        for (const auto &value : data) {
            const auto item = value.toObject();
            const auto id = item.value(QStringLiteral("id")).toString();
            if (id.isEmpty() || id.size() > 128 || local.contains(id)) return Result::Invalid;
            local.insert(id);
            const auto found = positions.constFind(id);
            if (found != positions.cend()) {
                if (rows.at(*found) != value) return Result::Invalid;
                continue;
            }
            positions.insert(id, rows.size());
            rows.append(value);
        }
        if (!paginated) return Result::Complete;
        if (rows.size() > expected || (lastPage > 1 && rows.size() == before)) return Result::Invalid;
        if (page == lastPage) return rows.size() == expected ? Result::Complete : Result::Invalid;
        ++page;
        return Result::More;
    }

private:
    int page = 1;
    int lastPage = 1;
    int expected = 0;
    qsizetype received = 0;
    QHash<QString, qsizetype> positions;
};
