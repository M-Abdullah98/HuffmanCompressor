#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

class QButtonGroup;
class QLabel;
class QMenu;
class QPushButton;
class QVBoxLayout;

// The navigation rail down the left side.
//
// It holds the mark and the name at the top, one button per screen in the
// middle, and the theme switch and engine version at the bottom. Pressing the
// little arrow in the header folds it down to a narrow strip of symbols, so the
// pages get the width back on a small screen without losing the way around.
class Sidebar : public QWidget {
    Q_OBJECT

public:
    explicit Sidebar(QWidget* parent = nullptr);

    // Adds one screen and returns its index, which is also the button id and
    // the page index in the window's stack.
    int addItem(const QString& glyph, const QString& text, const QString& tip);

    void setCollapsed(bool collapsed);
    bool isCollapsed() const { return collapsed_; }

    void setActive(int index);
    void setThemeText(const QString& text, const QString& tip);

    // One menu entry per sample file, label first and full path second. An
    // entry only hands its path over; the window decides which page opens it.
    void setSamples(const QList<QPair<QString, QString>>& samples);

signals:
    void navigation(int index);
    void themeRequested();
    void sampleRequested(const QString& path);
    void collapseToggled(bool collapsed);

private:
    QButtonGroup* group_;
    QVBoxLayout* itemsLayout_;
    QPushButton* collapseButton_;
    QPushButton* sampleButton_;
    QMenu* sampleMenu_;
    QPushButton* themeButton_;
    QLabel* titleLabel_;
    QLabel* versionLabel_;

    QList<QPushButton*> items_;
    QList<QLabel*> glyphLabels_;
    QList<QLabel*> nameLabels_;

    QString themeText_;
    QString sampleText_;
    bool collapsed_;
};
