#pragma once

#include <QImage>
#include <QPainterPath>
#include <QQuickPaintedItem>

#include "backend.h"

// The folder on screen as a picture, where area is size: nested tiles, or
// rings around the middle. A tile or arc is a file or folder that can be
// pointed at, picked and entered.
class SpaceMap : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool rings MEMBER m_rings NOTIFY looksChanged)
    Q_PROPERTY(bool light MEMBER m_light NOTIFY looksChanged)
    Q_PROPERTY(QColor background MEMBER m_background NOTIFY looksChanged)
    Q_PROPERTY(QColor ink MEMBER m_ink NOTIFY looksChanged)
    Q_PROPERTY(int radius MEMBER m_radius NOTIFY looksChanged)
    Q_PROPERTY(int hoveredId READ hoveredId WRITE setHoveredId NOTIFY hoveredChanged)

public:
    explicit SpaceMap(QQuickItem *parent = nullptr);

    Backend *source() const { return m_source; }
    void setSource(Backend *source);
    int hoveredId() const { return m_hovered; }
    void setHoveredId(int id);

    Q_INVOKABLE int nodeAt(double x, double y) const;
    // Somewhere inside the node's tile, for a test to point at.
    Q_INVOKABLE QPointF centerOf(int id) const;

    void paint(QPainter *painter) override;

signals:
    void sourceChanged();
    void looksChanged();
    void hoveredChanged();

protected:
    void geometryChange(const QRectF &now, const QRectF &before) override;

private:
    struct Tile {
        quint32 id;
        QRectF rect;
        bool frame; // A folder drawn as a box around its contents.
        int depth;
    };
    struct Arc {
        quint32 id;
        double inner, outer, start, span; // Degrees, clockwise from the top.
        int depth;
    };

    void rebuild();
    void layTiles(quint32 folder, const QRectF &area, int depth);
    void layArcs(quint32 folder, double start, double span, int depth);
    void render();
    void renderTiles(QPainter &painter) const;
    void renderArcs(QPainter &painter) const;
    QPainterPath outline(quint32 id) const;
    QPainterPath arcPath(const Arc &arc) const;
    QColor fill(quint32 id, int depth) const;

    Backend *m_source = nullptr;
    bool m_rings = false, m_light = false, m_stale = true;
    QColor m_background = Qt::black, m_ink = Qt::white;
    int m_radius = 0;
    int m_hovered = -1;
    std::vector<Tile> m_tiles;
    std::vector<Arc> m_arcs;
    QImage m_image;
};
