#pragma once

#include <QMap>
#include <QString>
#include <QVector>

// A layout references groups by ID, often before the group is defined.
// Keep their declarations until the bitmap sizes are known.
struct SkinElement {
    QString tag;
    QMap<QString, QString> attributes;
    QString get(const QString &key) const { return attributes.value(key); }
    QString id() const { return get("id").toLower(); }
    int number(const QString &key, int fallback = 0) const {
        bool ok = false;
        int n = get(key).toInt(&ok);
        return ok ? qBound(-8192, n, 8192) : fallback;
    }
};

struct SkinGroup {
    SkinElement root;
    QVector<SkinElement> children;
};
