#include "gui/Logo.h"

#include <QPainter>
#include <QPainterPath>

QPixmap securoServLogo(int sizePx)
{
    QPixmap pm(sizePx, sizePx);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(sizePx / 64.0, sizePx / 64.0);   // Draw on a 64 x 64 grid

    // Tile
    QPainterPath tile;
    tile.addRoundedRect(QRectF(1, 1, 62, 62), 14, 14);
    p.fillPath(tile, QColor("#0b0b0c"));
    p.setPen(QPen(QColor("#e10600"), 2));
    p.drawPath(tile);

    const QPointF top(32, 16), left(15, 46), right(49, 46);

    // Links
    p.setPen(QPen(QColor("#8a8a92"), 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(top, left);
    p.drawLine(top, right);
    p.setPen(QPen(QColor("#e10600"), 4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(left, right);

    // Endpoints
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ececec"));
    p.drawEllipse(top, 5, 5);
    p.drawEllipse(left, 5, 5);
    p.setBrush(QColor("#e10600"));
    p.drawEllipse(right, 6.5, 6.5);
    return pm;
}
