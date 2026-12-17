#pragma once

#include <QIcon>
#include <QWidget>

// The application mark: a blue chip with a small Huffman tree on it, root at the
// top and two branches down to the leaves. It is drawn in code instead of being
// shipped as a .png, so there is one source of truth and it stays sharp at every
// icon size.
namespace Logo {

QIcon icon();

// The same mark as a widget, for the top bar.
class Widget : public QWidget {
public:
    explicit Widget(int size, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
};

}  // namespace Logo
