#pragma once

#include <QColor>
#include <QLabel>
#include <QPainter>
#include <QPen>

// The big "drop a file here" box on the compress and decompress pages.
//
// Qt's stylesheet can only draw a one-pixel dashed border, and at one pixel the
// dash pattern is short enough to read as a row of dots. So the box paints its
// own outline with a longer dash, which looks like a dashed box at any size.
// The colour comes from the palette, so it changes with the theme like every
// other line on the screen.
class DropZone : public QLabel {
public:
    explicit DropZone(QWidget* parent = nullptr) : QLabel(parent) {
        setAlignment(Qt::AlignCenter);
        setMinimumHeight(120);
        setTextFormat(Qt::RichText);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        // The label paints its own background and text; this only adds the
        // outline on top of them.
        QLabel::paintEvent(event);

        QColor border = palette().color(QPalette::PlaceholderText);
        border.setAlpha(170);

        QPen pen(border);
        pen.setWidthF(1.0);
        pen.setDashPattern({6, 4});

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
    }
};
