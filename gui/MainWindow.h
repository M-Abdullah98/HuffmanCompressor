#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "Theme.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class QWidget;

class ArchiveInspectorPage;
class CodeExplorerPage;
class CompressPage;
class DashboardPage;
class DecompressPage;
class HistoryPage;
class SettingsPage;
class Sidebar;

// The window shell.
//
// A collapsible sidebar on the left carries the logo, the seven screens and the
// theme switch; the pages fill the rest of the window. The whole window is one
// drop target: one dropped .huf opens Decompress, anything else opens Compress. The
// strip along the bottom holds the last run's numbers and keeps them while the
// pages are switched, because those numbers are what people come back to read.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void goTo(int index);
    void showPage(int index);
    void toggleTheme();
    void updateThemeButton();
    void setStatus(const QString& chip, const QString& detail, const QString& metric,
                   const QString& state);
    void showOverlay(const QStringList& files);
    void resizeOverlay();
    void routeDrop(const QStringList& files);
    void onSampleRequested(const QString& path);
    void openOutputFolder();
    void onCompressed();
    void onDecompressed();

    Sidebar* sidebar_;
    QWidget* workspace_;
    QStackedWidget* stack_;
    QLabel* overlay_;
    QLabel* statusChip_;
    QLabel* detailLabel_;
    QLabel* metricChip_;
    QPushButton* inspectButton_;
    QPushButton* openFolderButton_;

    // Where the last successful compress wrote. Both strip shortcuts point at
    // it, so it is remembered here rather than read back out of a page.
    QString lastOutputPath_;

    DashboardPage* dashboardPage_;
    CompressPage* compressPage_;
    DecompressPage* decompressPage_;
    ArchiveInspectorPage* inspectorPage_;
    CodeExplorerPage* explorerPage_;
    HistoryPage* historyPage_;
    SettingsPage* settingsPage_;

    Theme::Mode mode_;
};
