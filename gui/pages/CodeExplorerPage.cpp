#include "CodeExplorerPage.h"

#include <QApplication>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QPainter>
#include <QPushButton>
#include <QShowEvent>
#include <QSvgGenerator>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <vector>

#include "CharNames.h"
#include "Frequency.h"
#include "HuffmanTree.h"
#include "Theme.h"

namespace {

// Room for one node plus the gap that keeps two sibling labels apart.
constexpr double kStepX = 96.0;
constexpr double kStepY = 78.0;
constexpr double kNodeWidth = 82.0;
constexpr double kNodeHeight = 42.0;

// How far the exported path steps sideways for each bit. Smaller than the tree
// canvas because the path only ever has one node per row.
constexpr double kPathStepX = 52.0;

QString group(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

// Draws a scene into a vector file. The view box and the page are the same
// rectangle, so one scene unit is one SVG unit and the drawing stays sharp at
// any zoom. The background is painted first because an SVG is transparent by
// default and the tree is drawn in the window colour.
bool writeSvg(QGraphicsScene* scene, const QString& path, const QColor& background,
              const QString& title) {
    const QRectF area = scene->itemsBoundingRect().adjusted(-24, -24, 24, 24);
    if (area.isEmpty()) {
        return false;
    }

    QSvgGenerator generator;
    generator.setFileName(path);
    generator.setSize(area.size().toSize());
    generator.setViewBox(QRectF(0, 0, area.width(), area.height()));
    generator.setTitle(title);
    generator.setDescription("Drawn by Huffman Suite");

    QPainter painter;
    if (!painter.begin(&generator)) {
        return false;
    }
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(QRectF(0, 0, area.width(), area.height()), background);
    scene->render(&painter, QRectF(0, 0, area.width(), area.height()), area);
    painter.end();

    return QFileInfo::exists(path);
}

}  // namespace

// ---- The two kinds of shape on the canvas ---------------------------------
//
// Both read their colours from the application palette while they paint, so a
// theme switch only has to ask for a repaint - the same item turns light without
// being rebuilt from a hex value.

class TreeCanvasNode : public QGraphicsItem {
public:
    TreeCanvasNode(const QString& symbol, const QString& weight, bool leaf)
        : symbol_(symbol), weight_(weight), leaf_(leaf), highlighted_(false) {}

    QRectF boundingRect() const override {
        return QRectF(-kNodeWidth / 2, -kNodeHeight / 2, kNodeWidth, kNodeHeight);
    }

    void setHighlighted(bool on) {
        if (highlighted_ == on) {
            return;
        }
        highlighted_ = on;
        update();
    }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
        const QPalette palette = QApplication::palette();
        const QColor muted = palette.color(QPalette::PlaceholderText);
        const QColor ink = palette.color(QPalette::WindowText);
        const QColor accent = palette.color(QPalette::Highlight);

        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setBrush(highlighted_ ? accent : palette.color(QPalette::Base));
        painter->setPen(QPen(highlighted_ ? accent : (leaf_ ? muted : ink), 1.2));
        painter->drawRoundedRect(boundingRect(), 7, 7);

        const QColor text = highlighted_ ? palette.color(QPalette::HighlightedText) : ink;

        QFont font = painter->font();
        if (leaf_) {
            // A leaf is the character and how often it occurs.
            font.setPointSizeF(9.0);
            painter->setFont(font);
            painter->setPen(text);
            painter->drawText(QRectF(-kNodeWidth / 2, -14, kNodeWidth, 18),
                              Qt::AlignCenter, symbol_);

            font.setPointSizeF(7.5);
            painter->setFont(font);
            painter->setPen(highlighted_ ? text : muted);
            painter->drawText(QRectF(-kNodeWidth / 2, 2, kNodeWidth, 16),
                              Qt::AlignCenter, weight_);
        } else {
            // An inner node has no character, only the sum of its children.
            font.setPointSizeF(8.5);
            painter->setFont(font);
            painter->setPen(highlighted_ ? text : muted);
            painter->drawText(boundingRect(), Qt::AlignCenter, weight_);
        }
    }

private:
    QString symbol_;
    QString weight_;
    bool leaf_;
    bool highlighted_;
};

class TreeCanvasEdge : public QGraphicsItem {
public:
    TreeCanvasEdge(const QPointF& from, const QPointF& to, const QString& bit)
        : from_(from), to_(to), bit_(bit), highlighted_(false) {}

    QRectF boundingRect() const override {
        return QRectF(from_, to_).normalized().adjusted(-14, -18, 14, 18);
    }

    void setHighlighted(bool on) {
        if (highlighted_ == on) {
            return;
        }
        highlighted_ = on;
        update();
    }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
        const QPalette palette = QApplication::palette();
        const QColor colour = highlighted_ ? palette.color(QPalette::Highlight)
                                           : palette.color(QPalette::PlaceholderText);

        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(QPen(colour, highlighted_ ? 2.0 : 1.2));
        painter->drawLine(from_, to_);

        // The bit belongs where the branch leaves the parent, not halfway down,
        // so it reads as a label on the turn rather than a number in the air.
        QFont font = painter->font();
        font.setPointSizeF(7.0);
        painter->setFont(font);
        painter->setPen(colour);
        const QPointF label((from_.x() + to_.x()) / 2.0, from_.y() + 9.0);
        painter->drawText(QRectF(label.x() - 12, label.y() - 12, 24, 14),
                          Qt::AlignCenter, bit_);
    }

private:
    QPointF from_;
    QPointF to_;
    QString bit_;
    bool highlighted_;
};

// ---- The page --------------------------------------------------------------

CodeExplorerPage::CodeExplorerPage(QWidget* parent)
    : QWidget(parent), pathButton_(nullptr), highlightedByte_(-1), pendingFit_(false) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Code explorer", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "Every code is a walk from the root: left is 0, right is 1. No code is "
        "the start of another, which is why the bits need no separators.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    summaryLabel_ = new QLabel(
        "No tree yet. Compress a file first: the tree comes from its character "
        "counts, and the codes come from the tree.",
        this);
    summaryLabel_->setObjectName("codeSummary");
    summaryLabel_->setProperty("role", "value");
    summaryLabel_->setWordWrap(true);

    // ---- Left: the table ---------------------------------------------------
    table_ = new QTableWidget(0, 5, this);
    table_->setHorizontalHeaderLabels({"Character", "Hex", "Frequency", "Bits", "Code"});
    table_->verticalHeader()->setVisible(false);
    table_->setShowGrid(false);
    table_->setAlternatingRowColors(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setObjectName("codeTable");

    auto* header = table_->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    header->setSectionResizeMode(4, QHeaderView::Stretch);
    table_->setColumnWidth(0, 100);
    table_->setColumnWidth(1, 55);
    table_->setColumnWidth(2, 90);
    table_->setColumnWidth(3, 60);

    // ---- Right: the tree ---------------------------------------------------
    auto* treeTitle = new QLabel("TREE", this);
    treeTitle->setObjectName("cardTitle");

    auto* zoomIn = new QPushButton("Zoom +", this);
    zoomIn->setObjectName("zoomInButton");
    zoomIn->setCursor(Qt::PointingHandCursor);

    auto* zoomOut = new QPushButton("Zoom -", this);
    zoomOut->setObjectName("zoomOutButton");
    zoomOut->setCursor(Qt::PointingHandCursor);

    auto* fitButton = new QPushButton("Fit", this);
    fitButton->setObjectName("fitButton");
    fitButton->setCursor(Qt::PointingHandCursor);
    fitButton->setToolTip("Frame the whole tree in the canvas");

    auto* exportButton = new QPushButton("Save tree...", this);
    exportButton->setObjectName("exportTreeButton");
    exportButton->setCursor(Qt::PointingHandCursor);
    exportButton->setToolTip("Write the whole tree as an SVG");

    pathButton_ = new QPushButton("Save path...", this);
    pathButton_->setObjectName("exportPathButton");
    pathButton_->setCursor(Qt::PointingHandCursor);
    pathButton_->setToolTip("Write the selected character's root-to-leaf path as an SVG");
    pathButton_->setEnabled(false);

    auto* controls = new QHBoxLayout();
    controls->setSpacing(6);
    controls->addWidget(treeTitle);
    controls->addStretch(1);
    controls->addWidget(zoomOut);
    controls->addWidget(zoomIn);
    controls->addWidget(fitButton);
    controls->addWidget(exportButton);
    controls->addWidget(pathButton_);

    scene_ = new QGraphicsScene(this);
    scene_->setObjectName("treeScene");

    view_ = new QGraphicsView(scene_, this);
    view_->setObjectName("treeView");
    view_->setRenderHint(QPainter::Antialiasing, true);
    view_->setDragMode(QGraphicsView::ScrollHandDrag);
    view_->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    view_->setMinimumHeight(220);

    auto* treeSide = new QVBoxLayout();
    treeSide->setSpacing(8);
    treeSide->addLayout(controls);
    treeSide->addWidget(view_, 1);

    // Half and half: the table needs room for a Code column, and the tree is
    // scrolled sideways when it is wide rather than squeezed to fit.
    auto* split = new QHBoxLayout();
    split->setSpacing(10);
    split->addWidget(table_, 2);
    split->addLayout(treeSide, 2);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addWidget(summaryLabel_);
    layout->addLayout(split, 1);

    connect(zoomIn, &QPushButton::clicked, this, [this] { view_->scale(1.25, 1.25); });
    connect(zoomOut, &QPushButton::clicked, this, [this] { view_->scale(0.8, 0.8); });
    connect(fitButton, &QPushButton::clicked, this, &CodeExplorerPage::fitView);
    connect(exportButton, &QPushButton::clicked, this, &CodeExplorerPage::exportTree);
    connect(pathButton_, &QPushButton::clicked, this, &CodeExplorerPage::exportPath);
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        const QModelIndexList rows = table_->selectionModel()
                                         ? table_->selectionModel()->selectedRows()
                                         : QModelIndexList();
        if (rows.isEmpty()) {
            highlight(-1);
            return;
        }
        const QTableWidgetItem* item = table_->item(rows.first().row(), 0);
        highlight(item ? item->data(Qt::UserRole).toInt() : -1);
    });

    rebuildScene();
}

void CodeExplorerPage::showCodes(const CompressResult& result) {
    last_ = result;
    table_->setRowCount(0);

    if (result.distinctCount == 0) {
        summaryLabel_->setText(
            "The last file was empty, so it has no characters, no tree and no codes.");
        rebuildScene();
        return;
    }

    int deepest = 0;
    for (int c = 0; c < kCharCount; ++c) {
        deepest = std::max(deepest, static_cast<int>(result.codes[c].size()));
    }

    summaryLabel_->setText(
        QString("%1 distinct characters in %2. The deepest code is %3 bits; a raw "
                "byte is always 8.")
            .arg(result.distinctCount)
            .arg(QString::fromStdString(result.inputPath))
            .arg(deepest));

    // Most frequent first, so the table opens on the characters that matter.
    std::vector<int> order;
    for (int c = 0; c < kCharCount; ++c) {
        if (result.freq[c] > 0) {
            order.push_back(c);
        }
    }
    std::sort(order.begin(), order.end(), [&result](int a, int b) {
        if (result.freq[a] != result.freq[b]) return result.freq[a] > result.freq[b];
        return a < b;
    });

    for (int c : order) {
        const int row = table_->rowCount();
        table_->insertRow(row);

        auto* symbol = new QTableWidgetItem(describeChar(c));
        // The row remembers which byte it stands for, so pressing it can find
        // the same character in the tree.
        symbol->setData(Qt::UserRole, c);
        table_->setItem(row, 0, symbol);

        table_->setItem(row, 1, new QTableWidgetItem(hexByte(c)));
        table_->setItem(row, 2, new QTableWidgetItem(group(result.freq[c])));
        table_->setItem(row, 3,
                        new QTableWidgetItem(QString::number(result.codes[c].size())));
        table_->setItem(row, 4,
                        new QTableWidgetItem(QString::fromStdString(result.codes[c])));
    }

    rebuildScene();
}

void CodeExplorerPage::rebuildScene() {
    scene_->clear();
    nodes_.clear();
    edges_.clear();
    paths_.clear();
    scene_->setProperty("highlightedCode", QString());

    view_->setBackgroundBrush(palette().color(QPalette::Base));

    HuffmanNode* root = buildTree(last_.freq);
    if (root == nullptr) {
        QGraphicsSimpleTextItem* note = scene_->addSimpleText(
            "No tree yet. Compress a file and its tree appears here.");
        note->setBrush(palette().color(QPalette::PlaceholderText));
        scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 40));
        pendingFit_ = true;
        return;
    }

    // ---- Where each node sits ----------------------------------------------
    // Leaves take the next free column, left to right; every parent sits over
    // the middle of its two children, which is what keeps the lines from
    // crossing.
    QMap<const HuffmanNode*, QPointF> positions;
    double nextLeafX = 0.0;

    std::function<double(HuffmanNode*, int)> place = [&](HuffmanNode* node, int depth) {
        if (node->isLeaf()) {
            const double x = nextLeafX;
            nextLeafX += kStepX;
            positions.insert(node, QPointF(x, depth * kStepY));
            return x;
        }
        const double leftX = place(node->left, depth + 1);
        const double rightX = place(node->right, depth + 1);
        const double x = (leftX + rightX) / 2.0;
        positions.insert(node, QPointF(x, depth * kStepY));
        return x;
    };
    place(root, 0);

    // ---- The shapes --------------------------------------------------------
    QMap<const HuffmanNode*, TreeCanvasNode*> nodeInto;

    std::function<void(HuffmanNode*)> makeNodes = [&](HuffmanNode* node) {
        const bool leaf = node->isLeaf();
        auto* item = new TreeCanvasNode(leaf ? describeChar(node->charValue) : QString(),
                                        group(node->freq), leaf);
        item->setPos(positions.value(node));
        scene_->addItem(item);
        nodes_.append(item);
        nodeInto.insert(node, item);

        if (!leaf) {
            makeNodes(node->left);
            makeNodes(node->right);
        }
    };
    makeNodes(root);

    QMap<const HuffmanNode*, QGraphicsItem*> edgeInto;

    std::function<void(HuffmanNode*)> makeEdges = [&](HuffmanNode* node) {
        if (node->isLeaf()) {
            return;
        }
        const QPointF from = positions.value(node) + QPointF(0, kNodeHeight / 2);
        for (int side = 0; side < 2; ++side) {
            HuffmanNode* child = (side == 0) ? node->left : node->right;
            const QPointF to = positions.value(child) - QPointF(0, kNodeHeight / 2);
            auto* edge = new TreeCanvasEdge(from, to, side == 0 ? "0" : "1");
            scene_->addItem(edge);
            edges_.append(edge);
            edgeInto.insert(child, edge);
        }
        makeEdges(node->left);
        makeEdges(node->right);
    };
    makeEdges(root);

    // ---- Which shapes belong to each character -----------------------------
    std::function<void(HuffmanNode*, QList<QGraphicsItem*>)> walk =
        [&](HuffmanNode* node, QList<QGraphicsItem*> path) {
            path.append(nodeInto.value(node));

            if (node->isLeaf()) {
                paths_.insert(node->charValue, path);
                return;
            }

            for (int side = 0; side < 2; ++side) {
                HuffmanNode* child = (side == 0) ? node->left : node->right;
                QList<QGraphicsItem*> next = path;
                next.append(edgeInto.value(child));
                walk(child, next);
            }
        };
    walk(root, {});

    freeTree(root);

    scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-30, -30, 30, 30));
    pendingFit_ = true;
}

void CodeExplorerPage::highlight(int byte) {
    for (TreeCanvasNode* node : nodes_) {
        node->setHighlighted(false);
    }
    for (TreeCanvasEdge* edge : edges_) {
        edge->setHighlighted(false);
    }

    if (byte >= 0) {
        for (QGraphicsItem* item : paths_.value(byte)) {
            if (auto* node = dynamic_cast<TreeCanvasNode*>(item)) {
                node->setHighlighted(true);
            } else if (auto* edge = dynamic_cast<TreeCanvasEdge*>(item)) {
                edge->setHighlighted(true);
            }
        }
    }

    highlightedByte_ = byte;
    if (pathButton_ != nullptr) {
        // There is nothing to export until a row with a code is selected.
        pathButton_->setEnabled(byte >= 0 && byte < kCharCount &&
                                !last_.codes[byte].empty());
    }

    scene_->setProperty("highlightedCode", byte < 0 ? QString() : QString::number(byte));
}

// The size the tree is drawn at. A small tree looks odd blown up, and a wide
// one is unreadable squeezed down, so the canvas opens at real size and the Fit
// button is there for the overview.
void CodeExplorerPage::resetView() {
    view_->resetTransform();
    if (scene_->items().isEmpty()) {
        return;
    }

    const QRectF area = scene_->itemsBoundingRect();

    // A tree that only just overflows is worth framing whole: shrinking it a
    // little loses nothing. A wide tree is not, because the same fit would make
    // the labels unreadable.
    const double fit = qMin(view_->viewport()->width() / area.width(),
                            view_->viewport()->height() / area.height());
    if (fit < 1.0 && fit >= 0.8) {
        view_->fitInView(area, Qt::KeepAspectRatio);
        return;
    }

    // The root is at the top of the drawing. Opening halfway down a deep tree
    // shows a couple of inner nodes and no idea where you are, so a tall tree
    // starts at the top and a short one sits in the middle of the canvas.
    const double viewportHeight = view_->viewport()->height();
    const double y = area.height() < viewportHeight
                         ? area.center().y()
                         : area.top() + viewportHeight / 2.0;
    view_->centerOn(area.center().x(), y);
}

void CodeExplorerPage::fitView() {
    if (scene_->items().isEmpty()) {
        return;
    }

    view_->fitInView(scene_->itemsBoundingRect().adjusted(-20, -20, 20, 20),
                     Qt::KeepAspectRatio);

    // Fit only ever shrinks: three characters should not become three billboards.
    if (view_->transform().m11() > 1.0) {
        resetView();
    }
}

void CodeExplorerPage::exportTree() {
    if (scene_->items().isEmpty()) {
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, "Save the tree as an SVG", "huffman-tree.svg", "SVG images (*.svg)");
    if (path.isEmpty()) {
        return;
    }

    saveTreeSvg(path);
}

bool CodeExplorerPage::saveTreeSvg(const QString& path) {
    if (scene_->items().isEmpty()) {
        return false;
    }

    return writeSvg(scene_, path, palette().color(QPalette::Window), "Huffman tree");
}

void CodeExplorerPage::exportPath() {
    if (highlightedByte_ < 0) {
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, "Save the path as an SVG", "huffman-path.svg", "SVG images (*.svg)");
    if (path.isEmpty()) {
        return;
    }

    savePathSvg(path, highlightedByte_);
}

// One character's walk from the root, drawn on its own: a short staircase that
// fits on a page, instead of the whole ribbon of every leaf. A node shows the
// weight it carries in the tree, which is the sum of the characters that share
// the prefix so far.
bool CodeExplorerPage::savePathSvg(const QString& path, int byte) {
    if (byte < 0 || byte >= kCharCount) {
        return false;
    }

    const std::string& code = last_.codes[byte];
    if (code.empty()) {
        return false;
    }

    long long total = 0;
    for (int c = 0; c < kCharCount; ++c) {
        total += last_.freq[c];
    }

    const int depth = static_cast<int>(code.size());
    QGraphicsScene scene;

    // A file with one distinct character has a one-node tree, so there is no
    // walk to draw: the root is already the character.
    if (last_.distinctCount <= 1) {
        auto* only = new TreeCanvasNode(describeChar(byte), group(total), true);
        only->setPos(0.0, 0.0);
        scene.addItem(only);
        return writeSvg(&scene, path, palette().color(QPalette::Window),
                        QString("Path to %1").arg(describeChar(byte)));
    }

    auto addNode = [&scene](const QPointF& centre, const QString& symbol, long long weight,
                            bool leaf) {
        auto* item = new TreeCanvasNode(symbol, group(weight), leaf);
        item->setPos(centre);
        scene.addItem(item);
    };

    addNode(QPointF(0.0, 0.0), QString(), total, false);

    QPointF previous(0.0, 0.0);
    QString prefix;
    double x = 0.0;

    for (int step = 1; step <= depth; ++step) {
        const char bit = code[static_cast<size_t>(step - 1)];
        prefix += QLatin1Char(bit);
        x += (bit == '0') ? -kPathStepX : kPathStepX;

        long long weight = 0;
        for (int c = 0; c < kCharCount; ++c) {
            const std::string& other = last_.codes[c];
            if (!other.empty() &&
                other.compare(0, static_cast<size_t>(prefix.size()), prefix.toStdString()) == 0) {
                weight += last_.freq[c];
            }
        }

        const bool leaf = (step == depth);
        const QPointF centre(x, step * kStepY);

        auto* edge = new TreeCanvasEdge(previous + QPointF(0, kNodeHeight / 2),
                                        centre - QPointF(0, kNodeHeight / 2),
                                        QString(QLatin1Char(bit)));
        scene.addItem(edge);

        addNode(centre, leaf ? describeChar(byte) : QString(), weight, leaf);
        previous = centre;
    }

    // A caption above the root, so the file explains itself once it leaves the
    // program.
    auto* caption = scene.addSimpleText(
        QString("%1  \u00b7  %2 %3  \u00b7  occurs %4 %5")
            .arg(describeChar(byte))
            .arg(depth)
            .arg(depth == 1 ? "bit" : "bits")
            .arg(group(last_.freq[byte]))
            .arg(last_.freq[byte] == 1 ? "time" : "times"));
    QFont captionFont = caption->font();
    captionFont.setPointSizeF(9.0);
    caption->setFont(captionFont);
    caption->setBrush(palette().color(QPalette::WindowText));
    caption->setPos(-kNodeWidth / 2, -kNodeHeight / 2 - 26);

    return writeSvg(&scene, path, palette().color(QPalette::Window),
                    QString("Path to %1").arg(describeChar(byte)));
}

void CodeExplorerPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);

    // The tree is usually built while another page is showing, so the canvas
    // has no real size yet. Framing it here, on the way in, is when the size is
    // finally known.
    if (pendingFit_) {
        resetView();
        pendingFit_ = false;
    }
}

void CodeExplorerPage::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);

    // Painted items do not read the stylesheet, so a new palette means a
    // redraw. Rebuilding keeps the colours in one place: whatever the palette
    // says now.
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        rebuildScene();
        if (isVisible()) {
            resetView();
            pendingFit_ = false;
        }
    }
}
