#include "Logo.h"

#include <QColor>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPixmap>
#include <QRectF>

namespace {

void paintMark(QPainter& painter, const QRectF& box) {
    const qreal s = box.width();
    const QPointF origin = box.topLeft();

    // Brand colours, not palette colours: a logo keeps its own blue in light
    // mode as well as dark.
    QLinearGradient gradient(origin, origin + QPointF(s, s));
    gradient.setColorAt(0.0, QColor("#74bcf7"));
    gradient.setColorAt(0.55, QColor("#3f92e6"));
    gradient.setColorAt(1.0, QColor("#1f5fa8"));

    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(QRectF(origin, QSizeF(s, s)), s * 0.27, s * 0.27);

    const QPointF root(origin.x() + s * 0.50, origin.y() + s * 0.26);
    const QPointF left(origin.x() + s * 0.25, origin.y() + s * 0.74);
    const QPointF right(origin.x() + s * 0.75, origin.y() + s * 0.74);

    QPen pen(QColor("#ffffff"));
    pen.setWidthF(s * 0.062);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawLine(root, left);
    painter.drawLine(root, right);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#ffffff"));
    painter.drawEllipse(root, s * 0.082, s * 0.082);
    painter.drawEllipse(left, s * 0.076, s * 0.076);
    painter.drawEllipse(right, s * 0.076, s * 0.076);
}

QPixmap markPixmap(int size) {
    QPixmap canvas(size, size);
    canvas.fill(Qt::transparent);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    // A sliver of padding so the rounded corners do not touch the edge.
    const qreal pad = size * 0.03;
    paintMark(painter, QRectF(pad, pad, size - 2 * pad, size - 2 * pad));
    painter.end();

    return canvas;
}

}  // namespace

namespace Logo {

QIcon icon() {
    QIcon result;
    for (int size : {16, 24, 32, 48, 64, 128, 256}) {
        result.addPixmap(markPixmap(size));
    }
    return result;
}

Widget::Widget(int size, QWidget* parent) : QWidget(parent) {
    setFixedSize(size, size);
}

void Widget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    paintMark(painter, QRectF(0, 0, width(), height()));
}

}  // namespace Logo
