#pragma once

#include <QByteArrayView>
#include <QColor>
#include <QCoreApplication>
#include <QString>

// What a file is, judged by its name alone: Disk Lens never opens a file to
// find out. The order is the chart palette's, whose neighbors stay apart for
// color-blind readers, so nothing may reorder it by size.
class Category {
    Q_DECLARE_TR_FUNCTIONS(Category)

public:
    enum Id : quint8 { Video, Archive, Code, Document, Image, App, Audio, Data, Other, Count };

    static Id of(QByteArrayView fileName);
    static QString key(Id id);
    static QString title(Id id);
    static QColor color(Id id, bool light);
};
