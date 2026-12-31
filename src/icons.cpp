#include "icons.h"

#include <QHash>
#include <QPainter>
#include <QSvgRenderer>

namespace {

// On a 24 by 24 grid, stroked 1.75 wide.
const QHash<QString, QByteArray> &shapes() {
    static const QHash<QString, QByteArray> table{
        {"folder", "<path d='M3 7a2 2 0 0 1 2-2h4l2.5 2.5H19a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/>"},
        {"folder-open", "<path d='M3 17V7a2 2 0 0 1 2-2h4l2.5 2.5H18a2 2 0 0 1 2 2V11M3.4 18.6 6 11h16l-2.6 7.1a1.4 1.4 0 0 1-1.3.9H4.5a1.2 1.2 0 0 1-1.1-.4z'/>"},
        {"file", "<path d='M6 3h8l5 5v11a2 2 0 0 1-2 2H6a2 2 0 0 1-1-2V5a2 2 0 0 1 1-2zM14 3v5h5'/>"},
        {"document", "<path d='M6 3h8l5 5v11a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V4a1 1 0 0 1 1-1zM14 3v5h5M9 13h6M9 17h4'/>"},
        {"video", "<rect x='3' y='5' width='18' height='14' rx='2'/><path d='M10 9.2v5.6l5-2.8z'/>"},
        {"image", "<rect x='3' y='4' width='18' height='16' rx='2'/><circle cx='8.5' cy='9.5' r='1.6'/><path d='m4 18 5.5-5 3.5 3 3-2.5 4.500 4'/>"},
        {"music", "<circle cx='7' cy='17.500' r='2.700'/><circle cx='17' cy='15.500' r='2.700'/><path d='M9.700 17.500V6l10-2v11.500'/>"},
        {"archive", "<rect x='3' y='4' width='18' height='5' rx='1'/><path d='M5 9v9a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V9M10 13h4'/>"},
        {"code", "<path d='m8 7-5 5 5 5M16 7l5 5-5 5M13.500 5l-3 14'/>"},
        {"package", "<path d='M12 3 4 7.200v9.600L12 21l8-4.200V7.200zM4 7.200l8 4.300 8-4.300M12 11.500V21'/>"},
        {"database", "<ellipse cx='12' cy='6' rx='7.500' ry='3'/><path d='M4.500 6v12c0 1.700 3.400 3 7.500 3s7.500-1.300 7.500-3V6M4.500 12c0 1.700 3.400 3 7.500 3s7.500-1.300 7.500-3'/>"},
        {"hammer", "<path d='m13 9-8.500 8.500a1.800 1.800 0 0 0 2.500 2.500L15.500 11.500M11 5.500 14 3l7 7-2.500 3-3-1.500L11.500 7.500z'/>"},
        {"branch", "<circle cx='7' cy='5.500' r='2.200'/><circle cx='7' cy='18.500' r='2.200'/><circle cx='17' cy='8.500' r='2.200'/><path d='M7 7.700v8.600M17 10.700c0 3.500-5 3-9 5.300'/>"},
        {"trash", "<path d='M4 7h16M9 7V4.500h6V7M6 7l1 12.500a1.500 1.500 0 0 0 1.500 1.500h7a1.500 1.500 0 0 0 1.500-1.500L18 7M10 11v6M14 11v6'/>"},
        {"bolt", "<path d='M13 3 5 13.500h6L10 21l9-11h-6.500z'/>"},
        {"game", "<path d='M7.500 7h9a5 5 0 0 1 4.900 4l.6 4.500a2.300 2.300 0 0 1-4 1.800L16 15H8l-2 2.300a2.300 2.300 0 0 1-4-1.800L2.600 11a5 5 0 0 1 4.900-4zM8 9.500v3M6.500 11h3M16.500 10v.1M15 12.300v.1'/>"},
        {"chip", "<rect x='6' y='6' width='12' height='12' rx='1.500'/><path d='M10 10h4v4h-4zM9 6V3M15 6V3M9 21v-3M15 21v-3M6 9H3M6 15H3M21 9h-3M21 15h-3'/>"},
        {"alert", "<path d='M12 4 2.800 19.500h18.400zM12 10v4.500M12 17v.1'/>"},
        {"clock", "<circle cx='12' cy='12' r='9'/><path d='M12 7v5.300l3.500 2'/>"},
        {"download", "<path d='M12 4v11M7.500 11 12 15.500 16.500 11M4 19.500h16'/>"},
        {"disk", "<path d='M6 5h12l3 9v4a1.500 1.500 0 0 1-1.500 1.500h-15A1.500 1.500 0 0 1 3 18v-4zM3 14h18M16.500 16.800h.1M13.500 16.800h.1'/>"},
        {"home", "<path d='M3.500 11.500 12 4l8.500 7.500M6 9.500V20h4.500v-5.500h3V20H18V9.500'/>"},
        {"lock", "<rect x='5' y='11' width='14' height='9.500' rx='2'/><path d='M8 11V8a4 4 0 0 1 8 0v3'/>"},
        {"link", "<path d='M10 14a4 4 0 0 0 6 .4l3-3a4 4 0 0 0-5.700-5.700l-1.200 1.200M14 10a4 4 0 0 0-6-.4l-3 3a4 4 0 0 0 5.700 5.700l1.200-1.200'/>"},
        {"copy", "<rect x='9' y='9' width='11.500' height='11.500' rx='2'/><path d='M5.500 15H5a1.500 1.500 0 0 1-1.500-1.500V5A1.500 1.500 0 0 1 5 3.500h8.500A1.500 1.500 0 0 1 15 5v.5'/>"},
        {"settings", "<path d='M4 7h9M17 7h3M4 17h3M11 17h9'/><circle cx='15' cy='7' r='2'/><circle cx='9' cy='17' r='2'/>"},
        {"search", "<circle cx='10.500' cy='10.500' r='6.500'/><path d='m15.500 15.500 5 5'/>"},
        {"refresh", "<path d='M20 11.500A8 8 0 0 0 5.500 7.500L4 9.500M4 5v4.500h4.500M4 12.500a8 8 0 0 0 14.500 4L20 14.500M20 19v-4.500h-4.500'/>"},
        {"terminal", "<rect x='3' y='4.500' width='18' height='15' rx='2'/><path d='m7 9 3 3-3 3M12.500 15H17'/>"},
        {"tiles", "<rect x='3.500' y='4' width='9' height='16' rx='1'/><rect x='15' y='4' width='5.500' height='7' rx='1'/><rect x='15' y='13.500' width='5.500' height='6.500' rx='1'/>"},
        {"rings", "<circle cx='12' cy='12' r='9'/><circle cx='12' cy='12' r='4'/><path d='M12 3v5M20 16l-4.500-2M4 16l4.500-2'/>"},
        {"question", "<circle cx='12' cy='12' r='9'/><path d='M9.500 9.500a2.500 2.500 0 1 1 3.700 2.200c-.8.4-1.200.9-1.200 1.800M12 16.700v.1'/>"},
        {"up", "<path d='M12 19V5M6 11l6-6 6 6'/>"},
        {"right", "<path d='m9 5 7 7-7 7'/>"},
        {"close", "<path d='m6 6 12 12M18 6 6 18'/>"},
        {"check", "<path d='m4.500 12.500 5 5 10-11'/>"},
        {"shield", "<path d='M12 3 5 5.500V11c0 4.700 2.900 8.200 7 10 4.100-1.800 7-5.300 7-10V5.500z'/>"},
        {"open", "<path d='M14 4h6v6M20 4l-9 9M18 13.500V18a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h4.500'/>"},
        {"bulb", "<path d='M9 17.500h6M10 20.500h4M12 3.500a6 6 0 0 0-3.500 10.900c.4.400.5 1 .5 1.600h6c0-.6.1-1.200.5-1.600A6 6 0 0 0 12 3.500z'/>"},
    };
    return table;
}

} // namespace

QImage Icons::requestImage(const QString &id, QSize *size, const QSize &requested) {
    const int slash = int(id.indexOf('/'));
    const QByteArray color = QByteArray::fromPercentEncoding(id.mid(slash + 1).toLatin1());
    const QSize pixels = requested.isValid() && !requested.isEmpty() ? requested : QSize(24, 24);
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const QByteArray shape = shapes().value(id.left(slash));
    if (shape.isEmpty())
        qWarning("There is no icon called %s", qPrintable(id.left(slash)));
    QSvgRenderer svg("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" + color
                     + "' stroke-width='1.75' stroke-linecap='round' stroke-linejoin='round'>" + shape + "</svg>");
    QPainter painter(&image);
    svg.render(&painter);
    if (size)
        *size = pixels;
    return image;
}
