#pragma once

#include <QQuickImageProvider>

// Line icons drawn in whatever color the theme asks for:
// "image://icon/folder/%23ff8800".
class Icons : public QQuickImageProvider {
public:
    Icons() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;
};
