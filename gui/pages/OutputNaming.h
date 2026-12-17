#pragma once

#include <QFileInfo>
#include <QString>

// name.huf, then name-1.huf, name-2.huf and so on: the first name that is not
// taken yet. Used when the user asked to keep both files instead of overwriting
// or answering a question.
inline QString nextFreeName(const QString& path) {
    const QFileInfo info(path);
    const QString stem = info.dir().filePath(info.completeBaseName());
    const QString suffix = info.suffix().isEmpty() ? QString() : "." + info.suffix();

    QString candidate = path;
    int number = 1;
    while (QFileInfo::exists(candidate)) {
        candidate = stem + "-" + QString::number(number++) + suffix;
    }
    return candidate;
}
