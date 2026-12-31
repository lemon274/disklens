#include "spacemap.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QQuickWindow>
#include <QtMath>
#include <algorithm>

namespace {

constexpr double Header = 20;
constexpr double Hole = 0.24; // The rings' empty middle, as a share of the radius.
constexpr int Rings = 5;

QColor mix(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}

double luminance(const QColor &color) {
    auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

QColor inkOn(const QColor &fill) {
    // White or near-black, whichever stands out more.
    const double l = luminance(fill);
    return 1.05 / (l + 0.05) > (l + 0.05) / 0.053 ? QColor("#ffffff") : QColor("#0b0b0b");
}

} // namespace

SpaceMap::SpaceMap(QQuickItem *parent) : QQuickPaintedItem(parent) {
    connect(this, &SpaceMap::looksChanged, this, &SpaceMap::rebuild);
}

void SpaceMap::setSource(Backend *source) {
    if (source == m_source)
        return;
    if (m_source)
        m_source->disconnect(this);
    m_source = source;
    if (source) {
        connect(source, &Backend::treeChanged, this, &SpaceMap::rebuild);
        connect(source, &Backend::currentChanged, this, &SpaceMap::rebuild);
        connect(source, &Backend::selectionChanged, this, [this] { update(); });
    }
    rebuild();
    emit sourceChanged();
}

void SpaceMap::setHoveredId(int id) {
    if (id == m_hovered)
        return;
    m_hovered = id;
    emit hoveredChanged();
    update();
}

void SpaceMap::geometryChange(const QRectF &now, const QRectF &before) {
    QQuickPaintedItem::geometryChange(now, before);
    if (now.size() != before.size())
        rebuild();
}

void SpaceMap::rebuild() {
    m_tiles.clear();
    m_arcs.clear();
    if (m_source && m_source->tree() && width() > 8 && height() > 8) {
        const quint32 current = quint32(m_source->currentId());
        if (m_rings)
            layArcs(current, 0, 360, 0);
        else
            layTiles(current, boundingRect(), 0);
    }
    setHoveredId(-1);
    m_stale = true;
    update();
}

// Squarified tiles (Bruls, Huizing and van Wijk): rows are filled along the
// shorter side for as long as that makes the tiles squarer.
void SpaceMap::layTiles(quint32 folder, const QRectF &area, int depth) {
    const FileTree &tree = *m_source->tree();
    const std::vector<quint32> ids = tree.children(folder);
    double total = 0;
    for (quint32 id : ids)
        total += double(tree.bytes(id));
    if (total <= 0)
        return;
    const double scale = area.width() * area.height() / total;
    QRectF rest = area;
    size_t at = 0;
    while (at < ids.size() && rest.width() > 1 && rest.height() > 1) {
        const double side = std::min(rest.width(), rest.height());
        auto worst = [side](double sum, double largest, double smallest) {
            return std::max(side * side * largest / (sum * sum), sum * sum / (side * side * smallest));
        };
        const double largest = double(tree.bytes(ids[at])) * scale;
        // Largest first, so nothing after this one can be seen or hit either.
        if (largest < 6)
            break;
        double sum = largest;
        size_t end = at + 1;
        double ratio = worst(sum, largest, largest);
        while (end < ids.size()) {
            const double next = double(tree.bytes(ids[end])) * scale;
            if (next <= 0 || worst(sum + next, largest, next) > ratio)
                break;
            sum += next;
            ratio = worst(sum, largest, next);
            ++end;
        }
        const double thick = sum / side;
        const bool across = rest.width() >= rest.height();
        double along = across ? rest.top() : rest.left();
        for (; at < end; ++at) {
            const double length = double(tree.bytes(ids[at])) * scale / thick;
            const QRectF cell = across ? QRectF(rest.left(), along, thick, length) : QRectF(along, rest.top(), length, thick);
            along += length;
            // A gap of the background keeps neighbors apart, not an outline.
            const QRectF tile = cell.adjusted(1, 1, -1, -1);
            if (tile.width() < 1 || tile.height() < 1)
                continue;
            const Node &node = tree.node(ids[at]);
            const bool frame = node.folder() && node.children && depth < 7 && tile.width() > 56 && tile.height() > 48;
            m_tiles.push_back({ids[at], tile, frame, depth});
            if (frame)
                layTiles(ids[at], tile.adjusted(3, Header, -3, -3), depth + 1);
        }
        if (across)
            rest.setLeft(rest.left() + thick);
        else
            rest.setTop(rest.top() + thick);
    }
}

void SpaceMap::layArcs(quint32 folder, double start, double span, int depth) {
    const FileTree &tree = *m_source->tree();
    const double total = double(tree.bytes(folder));
    if (total <= 0 || depth >= Rings)
        return;
    const double radius = std::min(width(), height()) / 2 - 4;
    // Each ring is a little thinner than the one inside it.
    auto edge = [radius](int ring) {
        double share = Hole;
        for (int i = 0; i < ring; ++i)
            share += (1 - Hole) * (0.27 - 0.035 * i);
        return radius * share;
    };
    for (quint32 id : tree.children(folder)) {
        const double part = double(tree.bytes(id)) / total * span;
        if (part < 0.5)
            break;
        m_arcs.push_back({id, edge(depth), edge(depth + 1), start, part, depth});
        if (tree.node(id).folder())
            layArcs(id, start, part, depth + 1);
        start += part;
    }
}

int SpaceMap::nodeAt(double x, double y) const {
    if (m_rings) {
        const double dx = x - width() / 2, dy = y - height() / 2;
        const double distance = std::hypot(dx, dy);
        double angle = qRadiansToDegrees(std::atan2(dx, -dy));
        if (angle < 0)
            angle += 360;
        for (const Arc &arc : m_arcs)
            if (distance >= arc.inner && distance < arc.outer && angle >= arc.start && angle < arc.start + arc.span)
                return int(arc.id);
        return -1;
    }
    // Contents come after their folder, so the last hit is the innermost.
    for (auto it = m_tiles.rbegin(); it != m_tiles.rend(); ++it)
        if (it->rect.adjusted(-1, -1, 1, 1).contains(x, y))
            return int(it->id);
    return -1;
}

QPointF SpaceMap::centerOf(int id) const {
    for (const Tile &tile : m_tiles)
        if (int(tile.id) == id)
            return tile.frame ? QPointF(tile.rect.center().x(), tile.rect.top() + Header / 2) : tile.rect.center();
    for (const Arc &arc : m_arcs) {
        if (int(arc.id) != id)
            continue;
        const double angle = qDegreesToRadians(arc.start + arc.span / 2), radius = (arc.inner + arc.outer) / 2;
        return {width() / 2 + std::sin(angle) * radius, height() / 2 - std::cos(angle) * radius};
    }
    return {-1, -1};
}

QColor SpaceMap::fill(quint32 id, int depth) const {
    const QColor color = Category::color(Category::Id(m_source->tree()->node(id).category), m_light);
    return mix(color, m_background, m_rings ? std::min(0.42, depth * 0.11) : 0.06);
}

void SpaceMap::render() {
    const double ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    m_image = QImage((QSizeF(width(), height()) * ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
    m_image.setDevicePixelRatio(ratio);
    m_image.fill(Qt::transparent);
    QPainter painter(&m_image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    if (m_rings)
        renderArcs(painter);
    else
        renderTiles(painter);
    m_stale = false;
}

void SpaceMap::renderTiles(QPainter &painter) const {
    const FileTree &tree = *m_source->tree();
    QFont small = QGuiApplication::font();
    small.setPixelSize(11);
    QFont strong = small;
    strong.setPixelSize(12);
    strong.setWeight(QFont::DemiBold);
    const QFontMetricsF smallMetrics(small), strongMetrics(strong);
    for (const Tile &tile : m_tiles) {
        const QRectF &r = tile.rect;
        const double corner = std::min({double(m_radius), 6.0, r.width() / 4, r.height() / 4});
        const QColor color = tile.frame ? mix(m_background, m_ink, 0.07 + 0.035 * tile.depth) : fill(tile.id, tile.depth);
        painter.setBrush(color);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(r, corner, corner);
        const QString name = tree.displayName(tile.id);
        if (tile.frame) {
            const QString size = m_source->bytes(double(tree.bytes(tile.id)));
            const double sizeWidth = smallMetrics.horizontalAdvance(size);
            const bool both = r.width() > sizeWidth + 70;
            painter.setFont(strong);
            painter.setPen(m_ink);
            painter.drawText(QRectF(r.left() + 7, r.top(), r.width() - 14 - (both ? sizeWidth + 8 : 0), Header), Qt::AlignVCenter | Qt::AlignLeft,
                             strongMetrics.elidedText(name, Qt::ElideRight, r.width() - 14 - (both ? sizeWidth + 8 : 0)));
            if (both) {
                painter.setFont(small);
                painter.setPen(mix(m_ink, m_background, 0.3));
                painter.drawText(QRectF(r.left() + 7, r.top(), r.width() - 14, Header), Qt::AlignVCenter | Qt::AlignRight, size);
            }
        } else if (r.width() > 52 && r.height() > 22) {
            const QColor ink = inkOn(color);
            painter.setFont(strong);
            painter.setPen(ink);
            painter.drawText(QRectF(r.left() + 7, r.top() + 4, r.width() - 14, 16), Qt::AlignVCenter | Qt::AlignLeft,
                             strongMetrics.elidedText(name, Qt::ElideMiddle, r.width() - 14));
            const QString size = m_source->bytes(double(tree.bytes(tile.id)));
            if (r.height() > 40 && smallMetrics.horizontalAdvance(size) < r.width() - 14) {
                painter.setFont(small);
                painter.drawText(QRectF(r.left() + 7, r.top() + 20, r.width() - 14, 15), Qt::AlignVCenter | Qt::AlignLeft, size);
            }
        }
    }
}

QPainterPath SpaceMap::arcPath(const Arc &arc) const {
    const QPointF middle(width() / 2, height() / 2);
    const QRectF outer(middle.x() - arc.outer, middle.y() - arc.outer, arc.outer * 2, arc.outer * 2);
    const QRectF inner(middle.x() - arc.inner, middle.y() - arc.inner, arc.inner * 2, arc.inner * 2);
    // Qt counts angles the other way round, from three o'clock.
    const double from = 90 - arc.start;
    QPainterPath path;
    path.arcMoveTo(outer, from);
    path.arcTo(outer, from, -arc.span);
    path.arcTo(inner, from - arc.span, arc.span);
    path.closeSubpath();
    return path;
}

void SpaceMap::renderArcs(QPainter &painter) const {
    const FileTree &tree = *m_source->tree();
    QFont font = QGuiApplication::font();
    font.setPixelSize(11);
    font.setWeight(QFont::DemiBold);
    const QFontMetricsF metrics(font);
    painter.setFont(font);
    for (const Arc &arc : m_arcs) {
        const QColor color = fill(arc.id, arc.depth);
        painter.setBrush(color);
        // Painted in the background's color, the pen is the gap.
        painter.setPen(QPen(m_background, 2));
        painter.drawPath(arcPath(arc));
        const double angle = qDegreesToRadians(arc.start + arc.span / 2), radius = (arc.inner + arc.outer) / 2;
        const QString name = tree.displayName(arc.id);
        const double room = std::min(arc.outer - arc.inner - 10, 2 * radius * std::sin(qDegreesToRadians(std::min(arc.span, 180.0)) / 2) - 8);
        if (room < 34 || 2 * radius * std::sin(qDegreesToRadians(std::min(arc.span, 180.0)) / 2) < 30)
            continue;
        const QPointF at(width() / 2 + std::sin(angle) * radius, height() / 2 - std::cos(angle) * radius);
        painter.setPen(inkOn(color));
        painter.drawText(QRectF(at.x() - room / 2, at.y() - 8, room, 16), Qt::AlignCenter, metrics.elidedText(name, Qt::ElideMiddle, room));
    }
}

QPainterPath SpaceMap::outline(quint32 id) const {
    QPainterPath path;
    for (const Tile &tile : m_tiles) {
        if (tile.id == id) {
            const double corner = std::min({double(m_radius), 6.0, tile.rect.width() / 4, tile.rect.height() / 4});
            path.addRoundedRect(tile.rect, corner, corner);
            return path;
        }
    }
    for (const Arc &arc : m_arcs)
        if (arc.id == id)
            return arcPath(arc);
    return path;
}

void SpaceMap::paint(QPainter *painter) {
    if (!m_source || !m_source->tree())
        return;
    if (m_stale)
        render();
    painter->drawImage(QPointF(0, 0), m_image);
    painter->setRenderHint(QPainter::Antialiasing);
    if (m_hovered >= 0) {
        QColor wash = m_ink;
        wash.setAlphaF(0.16f);
        painter->fillPath(outline(quint32(m_hovered)), wash);
    }
    if (m_source->selectedId() >= 0) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(m_background, 5));
        const QPainterPath path = outline(quint32(m_source->selectedId()));
        painter->drawPath(path);
        painter->setPen(QPen(m_ink, 2.5));
        painter->drawPath(path);
    }
}
