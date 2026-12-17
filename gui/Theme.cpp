#include "Theme.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>

namespace {

const char* const kOrganisation = "HuffmanCompressor";
const char* const kApplication = "HuffmanCompressor";
const char* const kKey = "theme";

// One place for every colour, so the palette and the stylesheet cannot drift
// apart. Dark is the look the window is designed around; light is the same
// layout with the lights on.
struct Colors {
    const char* window;
    const char* windowBg;
    const char* surface;
    const char* cardBg;
    const char* base;
    const char* raised;
    const char* border;
    const char* borderStrong;
    const char* text;
    const char* muted;
    const char* accent;
    const char* accentHover;
    const char* accentText;
    const char* primaryBg;
    const char* primaryHoverBg;
    const char* navActiveBg;
    const char* selection;
    const char* green;
    const char* amber;
    const char* red;
    const char* overlay;
};

const Colors kDark = {
    "#0a0f1c",   // window (palette fallback)
    "qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #070b14, stop:0.55 #0d1426, stop:1 #181028)",
    "#0d1323",   // surface: sidebar, status bar
    "rgba(16, 24, 44, 215)",   // cardBg: translucent telemetry cards
    "#080d18",   // base: tables, progress track
    "#162038",   // raised: secondary buttons, chips
    "#1f2e4d",   // border
    "#2e4570",   // border strong: dashed drop zone, scroll handles
    "#f1f5f9",   // text
    "#8a9bb8",   // muted text
    "#38bdf8",   // accent (cyan)
    "#67d3ff",   // accent hover
    "#ffffff",   // text on the accent
    "qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #22b8ff, stop:1 #0088ee)",
    "qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #4dc8ff, stop:1 #1aa0ff)",
    "rgba(56, 189, 248, 28)",  // navActiveBg
    "#153459",   // selection
    "#34d399",   // green
    "#fbbf24",   // amber
    "#fb7185",   // red / coral
    "rgba(8, 12, 22, 225)",   // drop overlay
};

const Colors kLight = {
    "#f4f5f8", "#f4f5f8", "#ffffff", "#ffffff", "#ffffff", "#ecedf1",
    "#d9dce2", "#c2c7d0", "#1b1c20", "#676b76", "#2f7fd1", "#1f6cb8",
    "#ffffff", "#2f7fd1", "#1f6cb8", "#ecedf1", "#d6e7f8",
    "#1e8449", "#b9770e", "#c0392b",
    "rgba(244, 245, 248, 235)",   // overlay
};

const Colors& colorsFor(Theme::Mode mode) {
    return mode == Theme::Mode::Dark ? kDark : kLight;
}

QPalette paletteFor(const Colors& c) {
    QPalette palette;
    const QColor window(c.window);
    const QColor text(c.text);
    const QColor muted(c.muted);
    const QColor accent(c.accent);

    palette.setColor(QPalette::Window, window);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, QColor(c.base));
    palette.setColor(QPalette::AlternateBase, window);
    palette.setColor(QPalette::ToolTipBase, QColor(c.raised));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor(c.raised));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::BrightText, QColor(c.red));
    palette.setColor(QPalette::Link, accent);
    palette.setColor(QPalette::Highlight, accent);
    palette.setColor(QPalette::HighlightedText, QColor(c.accentText));
    palette.setColor(QPalette::PlaceholderText, muted);

    palette.setColor(QPalette::Disabled, QPalette::Text, muted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, muted);

    return palette;
}

QString styleSheetFor(const Colors& c) {
    QString qss = QString::fromUtf8(R"QSS(
QMainWindow, QWidget#rootArea { background: %windowBg%; }

QWidget#sidebar {
    background: %surface%;
    border-right: 1px solid %border%;
}
QWidget#sidebarHeader { border-bottom: 1px solid %border%; }
QWidget#sidebarFooter { border-top: 1px solid %border%; }
QLabel#brandTitle {
    color: %text%;
    font-size: 13px;
    font-weight: 600;
}

/* A checked screen keeps the accent bar on its left, so the active page is
   visible at a glance even when the rail is folded down. */
QPushButton#navItem {
    background: transparent;
    color: %muted%;
    border: 0 solid transparent;
    border-left: 3px solid transparent;
    border-radius: 0;
    padding: 9px 12px;
    text-align: left;
    font-size: 12px;
}
QPushButton#navItem:hover { background: %raised%; color: %text%; }
/* The symbol and the screen name are separate labels inside the button, so the
   symbol can be drawn larger without enlarging the words next to it. */
QLabel#navGlyph { font-size: 16px; color: %muted%; }
QLabel#navText { color: %muted%; }
QLabel#navGlyph[active="true"], QLabel#navText[active="true"] { color: %text%; }
QLabel#navText[active="true"] { font-weight: 600; }
QPushButton#navItem:checked {
    background: %navActiveBg%;
    color: %text%;
    border-left: 3px solid %accent%;
    font-weight: 600;
}
QPushButton#collapseButton {
    background: transparent;
    color: %muted%;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 0;
    font-size: 13px;
}
QPushButton#collapseButton:hover {
    background: %raised%;
    color: %text%;
    border-color: %border%;
}
QPushButton#themeButton, QPushButton#sampleButton {
    background: %raised%;
    color: %muted%;
    border: 1px solid %border%;
    border-radius: 8px;
    padding: 6px 13px;
    font-size: 12px;
}
QPushButton#themeButton:hover, QPushButton#sampleButton:hover {
    color: %text%;
    border-color: %borderStrong%;
}

QPushButton {
    background: %raised%;
    color: %text%;
    border: 1px solid %border%;
    border-radius: 8px;
    padding: 7px 16px;
    font-size: 12px;
}
QPushButton:hover { border-color: %borderStrong%; }
QPushButton:focus { border-color: %accent%; }
QPushButton:disabled {
    color: %muted%;
    background: %surface%;
    border-color: %border%;
}
QPushButton[primary="true"] {
    background: %primaryBg%;
    color: %accentText%;
    border: 1px solid %accent%;
    font-weight: 600;
}
QPushButton[primary="true"]:hover {
    background: %primaryHoverBg%;
    border-color: %accentHover%;
}
QPushButton[primary="true"]:disabled {
    background: %raised%;
    color: %muted%;
    border: 1px solid %border%;
}

QLineEdit {
    background: %base%;
    color: %text%;
    border: 1px solid %border%;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
    selection-background-color: %selection%;
    selection-color: %text%;
}
QLineEdit:hover { border-color: %borderStrong%; }
QLineEdit:focus { border-color: %accent%; }

QComboBox {
    background: %base%;
    color: %text%;
    border: 1px solid %border%;
    border-radius: 8px;
    padding: 5px 10px;
    font-size: 12px;
}
QComboBox:hover { border-color: %borderStrong%; }
QComboBox:focus { border-color: %accent%; }
QComboBox QAbstractItemView {
    background: %surface%;
    color: %text%;
    border: 1px solid %border%;
    selection-background-color: %selection%;
    selection-color: %text%;
    outline: none;
}

QLabel#pageTitle { color: %text%; font-size: 20px; font-weight: 600; }
QLabel#pageHint { color: %muted%; font-size: 12px; }
QLabel#mutedLabel { color: %muted%; font-size: 11px; }
QLabel#fileLabel { color: %text%; font-size: 12px; }
QLabel#messageLabel { font-size: 12px; }

/* The drop box paints its own dashed outline (gui/pages/DropZone.h): a
   stylesheet border is too short-dashed to look like anything but dots. */
QLabel#dropZone {
    background: %surface%;
    border: none;
    border-radius: 14px;
    color: %muted%;
    padding: 26px;
}

QFrame#reportBox {
    background: %cardBg%;
    border: 1px solid %border%;
    border-radius: 14px;
}
QFrame#kpiAccentCard {
    background: %cardBg%;
    border: 1px solid %border%;
    border-left: 3px solid %accent%;
    border-radius: 12px;
}
QFrame#kpiAccentCard[tone="pink"] {
    border-left: 3px solid %red%;
}
QLabel#cardTitle { color: %muted%; font-size: 10px; font-weight: 700; }
QLabel[role="key"] { color: %muted%; font-size: 12px; }
QLabel[role="value"] { color: %text%; font-size: 12px; }
QLabel[role="big"] { color: %text%; font-size: 15px; font-weight: 600; }
/* A dashboard counter: the one number on the card, read from across the room. */
QLabel[role="kpi"] { color: %text%; font-size: 22px; font-weight: 600; }
QLabel#pipelineLabel { font-size: 11px; }
QFrame#feedRow {
    background: %base%;
    border: 1px solid %border%;
    border-radius: 8px;
}
/* Tone rules come after the role rules, so a summary label that is both a
   value and a result takes the result colour. */
QLabel[tone="good"] { color: %green%; }
QLabel[tone="warn"] { color: %amber%; }
QLabel[tone="error"] { color: %red%; }

QTableWidget {
    background: %base%;
    alternate-background-color: %window%;
    color: %text%;
    border: 1px solid %border%;
    border-radius: 10px;
    gridline-color: transparent;
    font-size: 12px;
    selection-background-color: %selection%;
    selection-color: %text%;
}
QTableWidget::item { padding: 5px 8px; border: none; }
QHeaderView::section {
    background: %surface%;
    color: %muted%;
    border: none;
    border-bottom: 1px solid %border%;
    padding: 7px 8px;
    font-size: 11px;
    font-weight: 600;
}
QTableCornerButton::section { background: %surface%; border: none; }

/* The tree canvas: a card like the tables, so the two halves of the explorer
   look like they belong to the same page. */
QGraphicsView {
    background: %base%;
    border: 1px solid %border%;
    border-radius: 10px;
}

QProgressBar {
    background: %base%;
    border: 1px solid %border%;
    border-radius: 6px;
    height: 13px;
    text-align: center;
    color: %muted%;
    font-size: 10px;
}
QProgressBar::chunk { background: %primaryBg%; border-radius: 5px; }

QStatusBar { background: %surface%; border-top: 1px solid %border%; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: %muted%; font-size: 11px; }
QLabel#statusChip, QLabel#metricChip {
    background: %raised%;
    color: %muted%;
    border: 1px solid %border%;
    border-radius: 5px;
    padding: 2px 7px;
    font-size: 10px;
    font-weight: 700;
}
QLabel#metricChip[state="good"] { color: %green%; border-color: %green%; }
QLabel#metricChip[state="bad"] { color: %amber%; border-color: %amber%; }
QLabel#metricChip[state="error"] { color: %red%; border-color: %red%; }

/* The strip's two shortcuts sit beside the chips, so they wear the same small
   type instead of the page-sized button padding. */
QStatusBar QPushButton {
    background: transparent;
    color: %muted%;
    border: 1px solid %border%;
    border-radius: 5px;
    padding: 1px 8px;
    font-size: 10px;
}
QStatusBar QPushButton:hover { color: %text%; border-color: %borderStrong%; }
QStatusBar QPushButton:disabled {
    color: %muted%;
    background: transparent;
    border-color: %border%;
}

QLabel#versionPill {
    color: %muted%;
    font-size: 10px;
    font-weight: 600;
}

QLabel#dropOverlay {
    background: %overlay%;
    border: 2px dashed %accent%;
    border-radius: 16px;
    color: %text%;
    font-size: 16px;
    font-weight: 600;
}

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical {
    background: %borderStrong%;
    border-radius: 5px;
    min-height: 24px;
}
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal {
    background: %borderStrong%;
    border-radius: 5px;
    min-width: 24px;
}
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QToolTip {
    background: %raised%;
    color: %text%;
    border: 1px solid %border%;
    padding: 4px;
}
QMessageBox { background: %surface%; }
)QSS");

    const struct {
        const char* token;
        const char* value;
    } tokens[] = {
        {"%window%", c.window},         {"%windowBg%", c.windowBg},
        {"%surface%", c.surface},       {"%cardBg%", c.cardBg},
        {"%base%", c.base},             {"%raised%", c.raised},
        {"%border%", c.border},         {"%borderStrong%", c.borderStrong},
        {"%text%", c.text},             {"%muted%", c.muted},
        {"%accent%", c.accent},         {"%accentHover%", c.accentHover},
        {"%accentText%", c.accentText}, {"%primaryBg%", c.primaryBg},
        {"%primaryHoverBg%", c.primaryHoverBg},
        {"%navActiveBg%", c.navActiveBg},
        {"%selection%", c.selection},   {"%green%", c.green},
        {"%amber%", c.amber},           {"%red%", c.red},
        {"%overlay%", c.overlay},
    };

    for (const auto& token : tokens) {
        qss.replace(token.token, token.value);
    }

    return qss;
}

}  // namespace

namespace Theme {

Mode load() {
    QSettings settings(kOrganisation, kApplication);
    const QString value = settings.value(kKey, "dark").toString();
    return value == "light" ? Mode::Light : Mode::Dark;
}

void save(Mode mode) {
    QSettings settings(kOrganisation, kApplication);
    settings.setValue(kKey, mode == Mode::Dark ? "dark" : "light");
}

void apply(Mode mode) {
    // Fusion is the one built-in style that follows a palette and a stylesheet
    // everywhere; the native Windows style ignores half of both.
    if (QStyleFactory::keys().contains("Fusion")) {
        QApplication::setStyle(QStyleFactory::create("Fusion"));
    }

    const Colors& colors = colorsFor(mode);
    qApp->setPalette(paletteFor(colors));
    qApp->setStyleSheet(styleSheetFor(colors));
}

void setTone(QWidget* widget, Tone tone) {
    const char* value = "";
    switch (tone) {
        case Tone::Good: value = "good"; break;
        case Tone::Warn: value = "warn"; break;
        case Tone::Error: value = "error"; break;
        case Tone::None: break;
    }

    widget->setProperty("tone", value);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

}  // namespace Theme
