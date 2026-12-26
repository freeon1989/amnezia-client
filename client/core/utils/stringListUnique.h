#ifndef STRINGLISTUNIQUE_H
#define STRINGLISTUNIQUE_H

#include <QSet>
#include <QString>
#include <QStringList>

inline QStringList uniquePreservingOrder(const QStringList &values)
{
    QStringList result;
    QSet<QString> seen;
    result.reserve(values.size());
    seen.reserve(values.size());
    for (const QString &value : values) {
        if (seen.contains(value))
            continue;
        seen.insert(value);
        result.append(value);
    }
    return result;
}

#endif
