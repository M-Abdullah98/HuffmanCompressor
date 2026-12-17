#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QWidget>

#include "Compressor.h"

class QGraphicsItem;
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QPushButton;
class QTableWidget;

class TreeCanvasNode;
class TreeCanvasEdge;

// The code table on the left and the tree it came from on the right.
//
// Pressing a row lights up the path from the root to that character, which is
// where the bits of its code actually come from: left turns are 0, right turns
// are 1. The canvas follows the theme by redrawing itself, because the nodes
// and lines are painted by hand and cannot read a stylesheet.
class CodeExplorerPage : public QWidget {
    Q_OBJECT

public:
    explicit CodeExplorerPage(QWidget* parent = nullptr);

    void showCodes(const CompressResult& result);

    // Writes the whole tree, or the path from the root down to one character,
    // as an SVG. Both return false when there is nothing to draw. They are
    // public because the buttons call them behind a file dialog and the window
    // test calls them directly, without a dialog in the way.
    bool saveTreeSvg(const QString& path);
    bool savePathSvg(const QString& path, int byte);

protected:
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void rebuildScene();
    void highlight(int byte);
    void resetView();
    void fitView();
    void exportTree();
    void exportPath();

    QLabel* summaryLabel_;
    QTableWidget* table_;
    QGraphicsView* view_;
    QGraphicsScene* scene_;
    QPushButton* pathButton_;

    QList<TreeCanvasNode*> nodes_;
    QList<TreeCanvasEdge*> edges_;
    QHash<int, QList<QGraphicsItem*>> paths_;

    CompressResult last_;
    int highlightedByte_;
    bool pendingFit_;
};
