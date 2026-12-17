#include "CompressPage.h"

#include "DropZone.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

#include "AppSettings.h"
#include "CharNames.h"
#include "Frequency.h"
#include "OutputNaming.h"
#include "Theme.h"

namespace {

QString group(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

// samples/tiny.txt -> samples/tiny.huf
QString outputPathFor(const QString& input) {
    const QFileInfo info(input);
    const QString candidate = info.dir().filePath(info.completeBaseName() + ".huf");

    // completeBaseName() has already dropped the suffix, so a .huf input would
    // be handed back as its own output: archive.huf -> archive.huf. Compressing
    // an archive then offers to overwrite the file being read, so the second
    // name is used instead.
    if (QFileInfo(candidate).absoluteFilePath() == info.absoluteFilePath()) {
        return info.dir().filePath(info.completeBaseName() + "_compressed.huf");
    }
    return candidate;
}

QLabel* makeKey(QWidget* parent, const QString& text) {
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "key");
    return label;
}

}  // namespace

// Files are dropped on the window, which routes them here; the page itself is
// not a separate drop target, so there is one place that decides what a file
// means.
CompressPage::CompressPage(QWidget* parent) : QWidget(parent), cancelled_(false) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Compress", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "Frequent characters get short codes, rare ones get long codes. "
        "The .huf file is written next to the original unless you name it.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    // Drop zone. It goes away once there is something to work on: an empty box
    // that still says "drop a file here" reads as if nothing was chosen.
    dropLabel_ = new DropZone(this);
    dropLabel_->setObjectName("dropZone");
    dropLabel_->setText(
        "<div style='font-size:13px'>Drop a file here</div>"
        "<div style='font-size:11px'>or press Browse to choose one. Two or more "
        "files go into the queue.</div>");

    // ---- Single view --------------------------------------------------------
    singleArea_ = new QWidget(this);
    auto* singleLayout = new QVBoxLayout(singleArea_);
    singleLayout->setContentsMargins(0, 0, 0, 0);
    singleLayout->setSpacing(8);

    browseButton_ = new QPushButton("Browse...", singleArea_);
    browseButton_->setCursor(Qt::PointingHandCursor);

    compressButton_ = new QPushButton("Compress", singleArea_);
    compressButton_->setProperty("primary", true);
    compressButton_->setCursor(Qt::PointingHandCursor);
    compressButton_->setEnabled(false);

    fileLabel_ = new QLabel("No file chosen.", singleArea_);
    fileLabel_->setWordWrap(true);
    fileLabel_->setObjectName("fileLabel");

    auto* fileRow = new QHBoxLayout();
    fileRow->setSpacing(8);
    fileRow->addWidget(browseButton_);
    fileRow->addWidget(fileLabel_, 1);
    fileRow->addWidget(compressButton_);

    outputEdit_ = new QLineEdit(singleArea_);
    outputEdit_->setObjectName("compressOutputEdit");
    outputEdit_->setPlaceholderText("Same folder as the original");
    outputEdit_->setToolTip("Where the .huf file is written");

    saveAsButton_ = new QPushButton("Save as...", singleArea_);
    saveAsButton_->setObjectName("saveAsButton");
    saveAsButton_->setCursor(Qt::PointingHandCursor);

    auto* outputRow = new QHBoxLayout();
    outputRow->setSpacing(8);
    outputRow->addWidget(makeKey(singleArea_, "Save to"));
    outputRow->addWidget(outputEdit_, 1);
    outputRow->addWidget(saveAsButton_);

    singleLayout->addLayout(fileRow);
    singleLayout->addLayout(outputRow);

    messageLabel_ = new QLabel("", this);
    messageLabel_->setWordWrap(true);
    messageLabel_->setObjectName("messageLabel");

    // Size report card.
    reportBox_ = new QFrame(this);
    reportBox_->setObjectName("reportBox");
    auto* reportLayout = new QVBoxLayout(reportBox_);
    reportLayout->setContentsMargins(16, 12, 16, 14);
    reportLayout->setSpacing(8);

    auto* reportTitle = new QLabel("COMPRESSION RESULT", reportBox_);
    reportTitle->setObjectName("cardTitle");

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(5);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    // Two pairs per row, so the card stays short.
    struct Field {
        const char* label;
        QLabel** target;
        const char* objectName;
        int row;
        int column;
    };

    const Field fields[] = {
        {"Input file", &inputValue_, "inputValue", 0, 0},
        {"Output file", &outputValue_, "outputValue", 0, 2},
        {"Original size", &originalValue_, "originalValue", 1, 0},
        {"Compressed size", &compressedValue_, "compressedValue", 1, 2},
        {"Ratio", &ratioValue_, "ratioValue", 2, 0},
        {"Space saved", &savedValue_, "savedValue", 2, 2},
    };

    for (const Field& field : fields) {
        grid->addWidget(makeKey(reportBox_, field.label), field.row, field.column);
        *field.target = new QLabel("-", reportBox_);
        (*field.target)->setProperty("role", "value");
        (*field.target)->setObjectName(field.objectName);
        grid->addWidget(*field.target, field.row, field.column + 1);
    }
    reportLayout->addWidget(reportTitle);
    reportLayout->addLayout(grid);

    bar_ = new QProgressBar(reportBox_);
    bar_->setObjectName("ratioBar");
    bar_->setRange(0, 100);
    bar_->setValue(0);
    // No caption on the bar: text drawn inside a filled track sits on top of the
    // blue and reads badly. The ratio row above already states the number.
    bar_->setTextVisible(false);
    reportLayout->addWidget(bar_);

    reportBox_->setVisible(false);

    // Frequency and code table, one row per character.
    table_ = new QTableWidget(0, 4, this);
    table_->setHorizontalHeaderLabels({"Character", "Frequency", "Share", "Code"});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setShowGrid(false);
    table_->setAlternatingRowColors(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setObjectName("charTable");
    // Empty until a run fills it: a bare strip of headers over nothing reads as
    // a broken table, not as a page waiting for a file.
    table_->setVisible(false);

    auto* header = table_->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    header->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->setColumnWidth(0, 130);
    table_->setColumnWidth(1, 120);
    table_->setColumnWidth(2, 100);

    // ---- Batch view ---------------------------------------------------------
    batchArea_ = new QWidget(this);
    auto* batchLayout = new QVBoxLayout(batchArea_);
    batchLayout->setContentsMargins(0, 0, 0, 0);
    batchLayout->setSpacing(8);

    auto* addButton = new QPushButton("Add files...", batchArea_);
    addButton->setObjectName("addFilesButton");
    addButton->setCursor(Qt::PointingHandCursor);

    auto* queueTitle = new QLabel("BATCH QUEUE", batchArea_);
    queueTitle->setObjectName("cardTitle");

    queueButton_ = new QPushButton("Compress queue", batchArea_);
    queueButton_->setObjectName("queueButton");
    queueButton_->setProperty("primary", true);
    queueButton_->setCursor(Qt::PointingHandCursor);

    stopButton_ = new QPushButton("Stop", batchArea_);
    stopButton_->setObjectName("stopButton");
    stopButton_->setCursor(Qt::PointingHandCursor);
    stopButton_->setEnabled(false);
    stopButton_->setToolTip("Stop after the file that is running now");

    auto* queueButtons = new QHBoxLayout();
    queueButtons->setSpacing(8);
    queueButtons->addWidget(queueTitle);
    queueButtons->addStretch(1);
    queueButtons->addWidget(addButton);
    queueButtons->addWidget(stopButton_);
    queueButtons->addWidget(queueButton_);

    folderEdit_ = new QLineEdit(batchArea_);
    folderEdit_->setObjectName("folderEdit");
    folderEdit_->setPlaceholderText("Next to each original");

    folderButton_ = new QPushButton("Folder...", batchArea_);
    folderButton_->setObjectName("folderButton");
    folderButton_->setCursor(Qt::PointingHandCursor);

    auto* folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);
    folderRow->addWidget(makeKey(batchArea_, "Save to folder"));
    folderRow->addWidget(folderEdit_, 1);
    folderRow->addWidget(folderButton_);

    queueTable_ = new QTableWidget(0, 3, batchArea_);
    queueTable_->setHorizontalHeaderLabels({"File", "Size", "Status"});
    queueTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    queueTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    // Status is a sentence, not a column to share: the file name is what needs
    // the room, so Status keeps the width its longest line actually uses.
    queueTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    queueTable_->verticalHeader()->setVisible(false);
    queueTable_->setShowGrid(false);
    queueTable_->setAlternatingRowColors(true);
    queueTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    queueTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    queueTable_->setObjectName("queueTable");
    queueTable_->setColumnWidth(1, 110);
    queueTable_->setColumnWidth(2, 260);

    batchLayout->addLayout(queueButtons);
    batchLayout->addLayout(folderRow);
    batchLayout->addWidget(queueTable_);
    // The slack goes under the table, so the summary line stays right below the
    // last row instead of sinking to the bottom of the page.
    batchLayout->addStretch(1);

    batchArea_->setVisible(false);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addWidget(dropLabel_, 2);
    layout->addWidget(singleArea_);
    layout->addWidget(batchArea_, 3);
    layout->addWidget(messageLabel_);
    layout->addWidget(reportBox_);
    layout->addWidget(table_, 3);

    connect(browseButton_, &QPushButton::clicked, this, &CompressPage::browse);
    connect(saveAsButton_, &QPushButton::clicked, this, &CompressPage::browseOutput);
    connect(folderButton_, &QPushButton::clicked, this, &CompressPage::browseFolder);
    connect(compressButton_, &QPushButton::clicked, this, &CompressPage::run);
    connect(queueButton_, &QPushButton::clicked, this, &CompressPage::runQueue);
    connect(stopButton_, &QPushButton::clicked, this, [this] { cancelled_ = true; });

    // "Add files..." uses the same queue the drop router fills.
    connect(addButton, &QPushButton::clicked, this, [this] {
        const QStringList paths = QFileDialog::getOpenFileNames(
            this, "Add files to the queue", QString(), "All files (*)");
        if (!paths.isEmpty()) {
            addToQueue(paths);
        }
    });
}

void CompressPage::browse() {
    const QString path = QFileDialog::getOpenFileName(
        this, "Choose a file to compress", QString(), "All files (*)");
    if (!path.isEmpty()) {
        selectFile(path);
    }
}

void CompressPage::browseOutput() {
    QString start = outputEdit_->text().trimmed();
    if (start.isEmpty() && !path_.isEmpty()) {
        start = outputPathFor(path_);
    }

    const QString path = QFileDialog::getSaveFileName(
        this, "Save the compressed file as", start, "Huffman files (*.huf)");
    if (!path.isEmpty()) {
        outputEdit_->setText(path);
    }
}

void CompressPage::browseFolder() {
    const QString folder = QFileDialog::getExistingDirectory(
        this, "Choose the folder for the .huf files", folderEdit_->text());
    if (!folder.isEmpty()) {
        folderEdit_->setText(folder);
    }
}

void CompressPage::selectFile(const QString& path) {
    path_ = path;

    // Choosing one file is the single view, so any queue that was on screen is
    // cleared rather than left behind to run by accident.
    queue_.clear();
    queueTable_->setRowCount(0);
    fitQueueTable();
    useBatchMode(false);

    const QFileInfo info(path);

    fileLabel_->setText(info.fileName() + "  —  " + path);
    // The settings page can point new archives at one folder. An empty setting
    // means the name next to the original, which is the default.
    const QString folder = AppSettings::outputDirectory();
    outputEdit_->setText(folder.isEmpty()
                             ? outputPathFor(path)
                             : QDir(folder).filePath(info.completeBaseName() + ".huf"));
    compressButton_->setEnabled(true);
    showMessage("");

    // The old report described the old file. Leaving it up next to a new file
    // name is how a screenshot ends up showing the wrong numbers.
    reportBox_->setVisible(false);
    table_->setRowCount(0);
    table_->setVisible(false);

    refreshDropZone();

    // The count is cheap, so the window can say what it found before the run.
    const qint64 bytes = info.size();
    if (bytes == 0) {
        showMessage("\"" + info.fileName() +
                        "\" is 0 bytes. A .huf file of 13 bytes will be written, which "
                        "is larger than the original.",
                    Theme::Tone::Warn);
    }
}

void CompressPage::addToQueue(const QStringList& paths) {
    int added = 0;

    for (const QString& path : paths) {
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile() || queue_.contains(path)) {
            continue;
        }

        queue_.append(path);
        const int row = queueTable_->rowCount();
        queueTable_->insertRow(row);

        auto* name = new QTableWidgetItem(info.fileName());
        name->setToolTip(path);
        queueTable_->setItem(row, 0, name);
        queueTable_->setItem(row, 1, new QTableWidgetItem(group(info.size()) + " B"));
        queueTable_->setItem(row, 2, new QTableWidgetItem("Queued"));
        ++added;
    }

    if (queue_.isEmpty()) {
        fitQueueTable();
        return;
    }

    // A queue on screen means the single view is not on screen; two sets of
    // buttons for two meanings of "compress" would be a quiz.
    fitQueueTable();
    path_.clear();
    useBatchMode(true);
    refreshDropZone();

    const QString kept = added == paths.size()
                             ? QString("%1 file%2 queued. Press Compress queue to run them.")
                                   .arg(queue_.size())
                                   .arg(queue_.size() == 1 ? "" : "s")
                             : QString("%1 file%2 queued; %3 could not be added.")
                                   .arg(queue_.size())
                                   .arg(queue_.size() == 1 ? "" : "s")
                                   .arg(paths.size() - added);
    showMessage(kept);
}

void CompressPage::run() {
    if (path_.isEmpty()) {
        return;
    }

    QString output = QDir::cleanPath(singleOutput());

    if (output.isEmpty()) {
        showMessage("Give the .huf file a name first.", Theme::Tone::Warn);
        return;
    }
    if (QFileInfo(output).absoluteFilePath() == QFileInfo(path_).absoluteFilePath()) {
        showMessage("The output cannot be the file being read. Choose another name.",
                    Theme::Tone::Warn);
        return;
    }

    if (QFile::exists(output)) {
        const AppSettings::Collision policy = AppSettings::collisionPolicy();
        if (policy == AppSettings::Collision::Ask) {
            const auto answer = QMessageBox::question(
                this, "Overwrite?",
                "\"" + QFileInfo(output).fileName() + "\" already exists. Overwrite it?",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) {
                showMessage("Nothing was written. Choose another file or another name.",
                            Theme::Tone::Warn);
                return;
            }
        } else if (policy == AppSettings::Collision::Rename) {
            output = nextFreeName(output);
        }
        // Overwrite simply carries on: the compressor replaces the file.
    }

    const CompressResult result = compressFile(path_.toStdString(), output.toStdString());
    last_ = result;

    if (!result.ok) {
        showMessage(QString::fromStdString(result.error) +
                        " Check the file is not open in another program, then try again.",
                    Theme::Tone::Error);
        reportBox_->setVisible(false);
        table_->setRowCount(0);
        table_->setVisible(false);
        emit compressed();
        return;
    }

    outputEdit_->setText(QString::fromStdString(result.outputPath));
    showReport(result);
    emit compressed();
}

void CompressPage::runQueue() {
    if (queue_.isEmpty()) {
        return;
    }

    cancelled_ = false;
    queueButton_->setEnabled(false);
    stopButton_->setEnabled(true);

    int done = 0;
    int failed = 0;
    int grew = 0;
    QString stoppedAt;

    for (int row = 0; row < queue_.size(); ++row) {
        if (cancelled_) {
            break;
        }

        const QString input = queue_.at(row);
        const QString output = queueOutput(input);
        setQueueStatus(row, "Working...");
        QApplication::processEvents();

        const CompressResult result =
            compressFile(input.toStdString(), output.toStdString());
        last_ = result;

        if (!result.ok) {
            ++failed;
            setQueueStatus(row, "Failed  |  " + QString::fromStdString(result.error));
        } else {
            ++done;
            if (result.savedBytes() < 0) {
                ++grew;
            }
            setQueueStatus(row,
                           QString("Done  |  %1 bytes  |  %2% saved")
                               .arg(group(result.totalBytes))
                               .arg(QString::number(result.percentSaved(), 'f', 1)));
        }

        // The dashboard and the status strip hear about every file, not just
        // the last one: a queue is several runs and the feed should say so.
        emit compressed();
        QApplication::processEvents();

        // The settings page can ask for a queue that stops at the first
        // failure, for someone who would rather fix the file than read a list.
        if (!result.ok && AppSettings::stopBatchOnError()) {
            stoppedAt = QFileInfo(input).fileName();
            break;
        }
    }

    queueButton_->setEnabled(true);
    stopButton_->setEnabled(false);

    if (cancelled_) {
        showMessage(QString("Stopped. %1 of %2 files were written. The rest are still "
                            "queued.")
                        .arg(done)
                        .arg(queue_.size()),
                    Theme::Tone::Warn);
        return;
    }

    if (!stoppedAt.isEmpty()) {
        showMessage(QString("Stopped at %1. %2 of %3 files were written; fix that file "
                            "and run the queue again.")
                        .arg(stoppedAt)
                        .arg(done)
                        .arg(queue_.size()),
                    Theme::Tone::Error);
        return;
    }

    QString summary = QString("%1 of %2 files compressed").arg(done).arg(queue_.size());
    if (grew > 0) {
        summary += QString("; %1 grew because the header costs more than the file saves")
                       .arg(grew);
    }
    if (failed > 0) {
        summary += QString("; %1 failed").arg(failed);
    }
    summary += ".";

    showMessage(summary, failed > 0 ? Theme::Tone::Warn : Theme::Tone::Good);
}

void CompressPage::useBatchMode(bool batch) {
    batchArea_->setVisible(batch);
    singleArea_->setVisible(!batch);
    if (batch) {
        // The single report and character table describe one file; leaving them
        // under a queue invites reading the wrong numbers.
        reportBox_->setVisible(false);
        table_->setRowCount(0);
        table_->setVisible(false);
    }
}

void CompressPage::refreshDropZone() {
    dropLabel_->setVisible(path_.isEmpty() && queue_.isEmpty());
}

void CompressPage::fitQueueTable() {
    const int headerHeight =
        std::max(queueTable_->horizontalHeader()->sizeHint().height(),
                 queueTable_->horizontalHeader()->height());

    int rowHeight = queueTable_->verticalHeader()->defaultSectionSize();
    if (queueTable_->rowCount() > 0) {
        rowHeight = std::max(rowHeight, queueTable_->rowHeight(0));
    }

    // Ten rows is a list you can still read at a glance. Past that the table
    // keeps its height and scrolls, rather than pushing the page around.
    const int rows = std::min(std::max(queueTable_->rowCount(), 1), 10);
    queueTable_->setFixedHeight(headerHeight + rows * rowHeight +
                                2 * queueTable_->frameWidth() + 2);
}

QString CompressPage::singleOutput() const {
    const QString typed = outputEdit_->text().trimmed();
    return typed.isEmpty() ? outputPathFor(path_) : typed;
}

QString CompressPage::queueOutput(const QString& input) const {
    const QFileInfo info(input);
    QString target = folderEdit_->text().trimmed();
    if (target.isEmpty()) {
        target = AppSettings::outputDirectory();
    }
    const QDir folder = target.isEmpty() ? info.dir() : QDir(target);

    QString candidate = folder.filePath(info.completeBaseName() + ".huf");
    if (QFileInfo(candidate).absoluteFilePath() == info.absoluteFilePath()) {
        candidate = folder.filePath(info.completeBaseName() + "_compressed.huf");
    }

    // Nothing is overwritten from the queue: the user is not watching each
    // file, so a name that is taken gets a number instead.
    return nextFreeName(candidate);
}

void CompressPage::setQueueStatus(int row, const QString& status) {
    if (QTableWidgetItem* item = queueTable_->item(row, 2)) {
        item->setText(status);
    }
}

void CompressPage::showReport(const CompressResult& result) {
    inputValue_->setText(QString::fromStdString(result.inputPath));
    outputValue_->setText(QString::fromStdString(result.outputPath));
    originalValue_->setText(group(result.originalBytes) + " bytes");
    compressedValue_->setText(group(result.totalBytes) + " bytes");

    const double ratio = result.originalBytes == 0
                             ? 0.0
                             : static_cast<double>(result.totalBytes) /
                                   static_cast<double>(result.originalBytes);
    ratioValue_->setText(QString::number(ratio, 'f', 3) + "  (" +
                         QString::number(ratio * 100.0, 'f', 1) + "% of original)");

    savedValue_->setText(group(result.savedBytes()) + " bytes  (" +
                         QString::number(result.percentSaved(), 'f', 1) + "%)");

    bar_->setValue(static_cast<int>(qBound(0.0, ratio * 100.0, 100.0)));
    reportBox_->setVisible(true);
    table_->setVisible(true);

    // Most frequent first, ties by character. Sorted here rather than with
    // sortItems(), because the frequency column is displayed with thousands
    // separators and Qt would compare "1,234" with "9" as text.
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

    table_->setRowCount(0);
    for (int c : order) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(describeChar(c)));
        table_->setItem(row, 1, new QTableWidgetItem(group(result.freq[c])));

        const double share = result.originalBytes == 0
                                 ? 0.0
                                 : 100.0 * static_cast<double>(result.freq[c]) /
                                       static_cast<double>(result.originalBytes);
        table_->setItem(row, 2,
                        new QTableWidgetItem(QString::number(share, 'f', 1) + " %"));
        table_->setItem(row, 3,
                        new QTableWidgetItem(QString::fromStdString(result.codes[c])));
    }

    if (result.distinctCount == 1) {
        showMessage("Single-character file. Compression cannot save space here, "
                    "because one bit per character is the smallest a code can be.",
                    Theme::Tone::Warn);
    } else if (result.savedBytes() < 0) {
        showMessage("Done. " + group(result.totalBytes) + " bytes written to " +
                        QFileInfo(QString::fromStdString(result.outputPath)).fileName() +
                        " — larger than the original, because the header costs 13 + 5k "
                        "bytes and this file is too short to pay it back.",
                    Theme::Tone::Warn);
    } else {
        showMessage("Done. " + group(result.totalBytes) + " bytes written to " +
                        QFileInfo(QString::fromStdString(result.outputPath)).fileName() +
                        ", " + QString::number(result.percentSaved(), 'f', 1) + "% smaller.",
                    Theme::Tone::Good);
    }
}

void CompressPage::showMessage(const QString& text, Theme::Tone tone) {
    Theme::setTone(messageLabel_, tone);
    messageLabel_->setText(text);
}
