#include "Sidebar.h"

#include <QAction>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include "Logo.h"

namespace {

// Wide enough for the longest screen name, narrow enough to sit out of the way.
constexpr int kExpandedWidth = 208;
constexpr int kCollapsedWidth = 72;

// The symbol sits in a narrow column while the names are showing. Folded down
// the names are gone, so the column takes the whole content area and the symbol
// lands in the middle of the narrow rail: 12 px of padding on each side plus
// the 3 px accent bar the checked row draws.
constexpr int kGlyphColumn = 18;
constexpr int kFoldedColumn = kCollapsedWidth - 2 * 12 - 3;

}  // namespace

Sidebar::Sidebar(QWidget* parent) : QWidget(parent), collapsed_(false) {
    setObjectName("sidebar");
    setFixedWidth(kExpandedWidth);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ---- Header: the mark, the name, the fold button ------------------------
    auto* header = new QWidget(this);
    header->setObjectName("sidebarHeader");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(10, 8, 6, 8);
    headerLayout->setSpacing(6);

    auto* logo = new Logo::Widget(26, header);
    logo->setObjectName("brandLogo");
    logo->setToolTip("Huffman Suite");

    titleLabel_ = new QLabel("Huffman Suite", header);
    titleLabel_->setObjectName("brandTitle");

    collapseButton_ = new QPushButton("\u2039", header);
    collapseButton_->setObjectName("collapseButton");
    collapseButton_->setCursor(Qt::PointingHandCursor);
    collapseButton_->setToolTip("Collapse the sidebar");
    collapseButton_->setFixedSize(24, 24);

    headerLayout->addWidget(logo);
    headerLayout->addWidget(titleLabel_, 1);
    headerLayout->addWidget(collapseButton_);
    layout->addWidget(header);

    // ---- The screens --------------------------------------------------------
    auto* items = new QWidget(this);
    auto* itemsLayout = new QVBoxLayout(items);
    itemsLayout->setContentsMargins(0, 8, 0, 8);
    itemsLayout->setSpacing(2);
    itemsLayout_ = itemsLayout;

    group_ = new QButtonGroup(this);
    group_->setObjectName("navGroup");
    group_->setExclusive(true);

    layout->addWidget(items);
    layout->addStretch(1);

    // ---- Footer: samples, theme switch and the engine pill ------------------
    auto* footer = new QWidget(this);
    footer->setObjectName("sidebarFooter");
    auto* footerLayout = new QVBoxLayout(footer);
    footerLayout->setContentsMargins(10, 10, 10, 12);
    footerLayout->setSpacing(6);

    // The samples are the files the lab is marked on, so they get one press
    // instead of a trip through the file dialog. Empty until the window says
    // which files exist, hence disabled to begin with.
    sampleText_ = QStringLiteral("Load Sample \u25be");
    sampleButton_ = new QPushButton(sampleText_, footer);
    sampleButton_->setObjectName("sampleButton");
    sampleButton_->setCursor(Qt::PointingHandCursor);
    sampleButton_->setToolTip("Load one of the sample files");
    sampleButton_->setEnabled(false);

    sampleMenu_ = new QMenu(sampleButton_);
    sampleButton_->setMenu(sampleMenu_);

    themeText_ = "Switch to Light Mode";
    themeButton_ = new QPushButton(themeText_, footer);
    themeButton_->setObjectName("themeButton");
    themeButton_->setCursor(Qt::PointingHandCursor);
    themeButton_->setToolTip("Switch to the light palette (Ctrl+T)");

    versionLabel_ = new QLabel("v2.0 \u2022 HUF1", footer);
    versionLabel_->setObjectName("versionPill");
    versionLabel_->setAlignment(Qt::AlignCenter);

    footerLayout->addWidget(sampleButton_);
    footerLayout->addWidget(themeButton_);
    footerLayout->addWidget(versionLabel_);
    layout->addWidget(footer);

    connect(group_, &QButtonGroup::idClicked, this, &Sidebar::navigation);
    connect(themeButton_, &QPushButton::clicked, this, &Sidebar::themeRequested);
    connect(collapseButton_, &QPushButton::clicked, this, [this] {
        setCollapsed(!collapsed_);
        emit collapseToggled(collapsed_);
    });
}

int Sidebar::addItem(const QString& glyph, const QString& text, const QString& tip) {
    const int index = items_.size();

    auto* button = new QPushButton(this);
    button->setObjectName("navItem");
    button->setCheckable(true);
    button->setCursor(Qt::PointingHandCursor);
    button->setToolTip(tip.isEmpty() ? text : tip);

    // The symbol gets its own label so it can be drawn larger than the screen
    // name beside it. Both labels ignore the mouse, so a click anywhere on the
    // row still reaches the button underneath.
    auto* row = new QHBoxLayout(button);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);

    auto* glyphLabel = new QLabel(glyph, button);
    glyphLabel->setObjectName("navGlyph");
    glyphLabel->setAlignment(Qt::AlignCenter);
    glyphLabel->setFixedWidth(kGlyphColumn);
    glyphLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* nameLabel = new QLabel(text, button);
    nameLabel->setObjectName("navText");
    nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

    row->addWidget(glyphLabel);
    row->addWidget(nameLabel, 1);

    itemsLayout_->addWidget(button);
    group_->addButton(button, index);

    items_.append(button);
    glyphLabels_.append(glyphLabel);
    nameLabels_.append(nameLabel);

    // The labels draw the row, so they take the colour of the checked state
    // instead of the (now empty) button text.
    connect(button, &QPushButton::toggled, this, [glyphLabel, nameLabel](bool on) {
        for (QLabel* label : {glyphLabel, nameLabel}) {
            label->setProperty("active", on);
            label->style()->unpolish(label);
            label->style()->polish(label);
        }
    });

    return index;
}

void Sidebar::setCollapsed(bool collapsed) {
    collapsed_ = collapsed;
    setFixedWidth(collapsed ? kCollapsedWidth : kExpandedWidth);

    titleLabel_->setVisible(!collapsed);
    versionLabel_->setVisible(!collapsed);

    collapseButton_->setText(collapsed ? "\u203a" : "\u2039");
    collapseButton_->setToolTip(collapsed ? "Expand the sidebar" : "Collapse the sidebar");

    // Folded down there is no room for words, so each button keeps its symbol
    // and its tooltip carries the name and the shortcut.
    for (int index = 0; index < items_.size(); ++index) {
        nameLabels_[index]->setVisible(!collapsed);
        glyphLabels_[index]->setFixedWidth(collapsed ? kFoldedColumn : kGlyphColumn);
    }

    themeButton_->setText(collapsed ? "\u25d0" : themeText_);
    sampleButton_->setText(collapsed ? QStringLiteral("\u21e9") : sampleText_);
}

void Sidebar::setSamples(const QList<QPair<QString, QString>>& samples) {
    sampleMenu_->clear();
    for (const QPair<QString, QString>& sample : samples) {
        QAction* action = sampleMenu_->addAction(sample.first);
        const QString path = sample.second;
        connect(action, &QAction::triggered, this,
                [this, path] { emit sampleRequested(path); });
    }
    sampleButton_->setEnabled(!samples.isEmpty());
}

void Sidebar::setActive(int index) {
    if (auto* button = group_->button(index)) {
        button->setChecked(true);
    }
}

void Sidebar::setThemeText(const QString& text, const QString& tip) {
    themeText_ = text;
    themeButton_->setToolTip(tip);
    themeButton_->setText(collapsed_ ? QString("\u25d0") : text);
}
