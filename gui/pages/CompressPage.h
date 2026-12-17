#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

#include "Compressor.h"
#include "Theme.h"

class DropZone;
class QFrame;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;

// The compress page: drop or browse a .txt file, press Compress, and read the
// size report and the code table without touching a terminal.
//
// Two modes share the page. One file is the single view: the file, the output
// name, the report and the character table. Several files are the batch queue:
// one row per file, an optional folder for the .huf files, and one button that
// works through the list in order. Dropping two or more files picks the second
// mode; pressing Browse brings the first one back.
//
// The page owns the last CompressResult, because the dashboard and the code
// table page both want to show it after the run.
class CompressPage : public QWidget {
    Q_OBJECT

public:
    explicit CompressPage(QWidget* parent = nullptr);

    const CompressResult& lastResult() const { return last_; }

    // One way in for a single file, whether the path came from the dialog, a
    // drop, or a caller.
    void selectFile(const QString& path);

    // Files dropped together land here. Existing files only; duplicates are
    // ignored so a second drop of the same file does not compress it twice.
    void addToQueue(const QStringList& paths);

    bool hasQueue() const { return !queue_.isEmpty(); }

    // How many files are waiting. The window says this in the status strip, so
    // it must be the queue's own count and not the size of the last drop.
    int queueCount() const { return static_cast<int>(queue_.size()); }

signals:
    void compressed();

private:
    void browse();
    void browseOutput();
    void browseFolder();
    void run();
    void runQueue();
    void useBatchMode(bool batch);
    void refreshDropZone();

    // Grows the queue table to the rows it holds, up to a limit, so a short
    // queue does not leave a sheet of empty rows under it.
    void fitQueueTable();
    void showReport(const CompressResult& result);
    void showMessage(const QString& text, Theme::Tone tone = Theme::Tone::None);
    void setQueueStatus(int row, const QString& status);

    // Where the .huf for a single file goes: the field on screen, or the name
    // next to the original when the field was cleared.
    QString singleOutput() const;

    // Where the .huf for one queued file goes. A queue is not watched file by
    // file, so an existing name is never overwritten: the next free name wins.
    QString queueOutput(const QString& input) const;

    // ---- single view -------------------------------------------------------
    QWidget* singleArea_;
    DropZone* dropLabel_;
    QLabel* fileLabel_;
    QLabel* messageLabel_;
    QPushButton* browseButton_;
    QPushButton* compressButton_;
    QLineEdit* outputEdit_;
    QPushButton* saveAsButton_;

    QFrame* reportBox_;
    QLabel* inputValue_;
    QLabel* outputValue_;
    QLabel* originalValue_;
    QLabel* compressedValue_;
    QLabel* ratioValue_;
    QLabel* savedValue_;
    QProgressBar* bar_;
    QTableWidget* table_;

    // ---- batch view --------------------------------------------------------
    QWidget* batchArea_;
    QTableWidget* queueTable_;
    QLineEdit* folderEdit_;
    QPushButton* folderButton_;
    QPushButton* queueButton_;
    QPushButton* stopButton_;

    QString path_;
    QStringList queue_;
    bool cancelled_;
    CompressResult last_;
};
