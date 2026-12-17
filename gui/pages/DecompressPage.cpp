#include "DecompressPage.h"

#include "DropZone.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "AppSettings.h"
#include "OutputNaming.h"
#include "Theme.h"

namespace {

// samples/tiny.huf -> samples/tiny.txt
QString outputPathFor(const QString& input) {
    const QFileInfo info(input);
    if (info.suffix().compare("huf", Qt::CaseInsensitive) == 0) {
        return info.dir().filePath(info.completeBaseName() + ".txt");
    }
    return input + ".restored";
}

QString group(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

QLabel* makeKey(QWidget* parent, const QString& text) {
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "key");
    return label;
}

}  // namespace

// The window is the only drop target: it looks at the dropped file and sends
// it here when it is an archive.
DecompressPage::DecompressPage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Decompress", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "A .huf file made by this program carries its own code table in the header, "
        "so the bits can be turned back into the original bytes without guessing.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    dropLabel_ = new DropZone(this);
    dropLabel_->setObjectName("dropZone");
    dropLabel_->setText(
        "<div style='font-size:13px'>Drop a .huf file here</div>"
        "<div style='font-size:11px'>or press Browse to choose one</div>");

    browseButton_ = new QPushButton("Browse...", this);
    browseButton_->setCursor(Qt::PointingHandCursor);

    decompressButton_ = new QPushButton("Decompress", this);
    decompressButton_->setProperty("primary", true);
    decompressButton_->setCursor(Qt::PointingHandCursor);
    decompressButton_->setEnabled(false);

    fileLabel_ = new QLabel("No file chosen.", this);
    fileLabel_->setWordWrap(true);
    fileLabel_->setObjectName("fileLabel");
    messageLabel_ = new QLabel("", this);
    messageLabel_->setWordWrap(true);
    messageLabel_->setObjectName("messageLabel");

    // Output row: the name the bytes are restored to.
    outputEdit_ = new QLineEdit(this);
    outputEdit_->setObjectName("decompressOutputEdit");
    outputEdit_->setPlaceholderText("Same folder as the archive");
    outputEdit_->setToolTip("Where the restored file is written");

    saveAsButton_ = new QPushButton("Save as...", this);
    saveAsButton_->setObjectName("saveAsOutputButton");
    saveAsButton_->setCursor(Qt::PointingHandCursor);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    buttons->addWidget(browseButton_);
    buttons->addWidget(fileLabel_, 1);
    buttons->addWidget(decompressButton_);

    auto* outputRow = new QHBoxLayout();
    outputRow->setSpacing(8);
    outputRow->addWidget(makeKey(this, "Restore to"));
    outputRow->addWidget(outputEdit_, 1);
    outputRow->addWidget(saveAsButton_);

    // Result card, filled in after a successful run.
    reportBox_ = new QFrame(this);
    reportBox_->setObjectName("reportBox");
    auto* reportLayout = new QVBoxLayout(reportBox_);
    reportLayout->setContentsMargins(16, 12, 16, 14);
    reportLayout->setSpacing(8);

    auto* reportTitle = new QLabel("RESTORED FILE", reportBox_);
    reportTitle->setObjectName("cardTitle");

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(5);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    struct Field {
        const char* label;
        QLabel** target;
        const char* objectName;
        int row;
        int column;
    };

    const Field fields[] = {
        {"Output file", &outputValue_, "decompressOutput", 0, 0},
        {"Header", &headerValue_, "decompressHeader", 0, 2},
        {"Packed payload", &payloadValue_, "decompressPayload", 1, 0},
        {"Restored", &writtenValue_, "decompressWritten", 1, 2},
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
    reportBox_->setVisible(false);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addWidget(dropLabel_, 2);
    layout->addLayout(buttons);
    layout->addLayout(outputRow);
    layout->addWidget(messageLabel_);
    layout->addWidget(reportBox_);
    layout->addStretch(3);

    connect(browseButton_, &QPushButton::clicked, this, &DecompressPage::browse);
    connect(saveAsButton_, &QPushButton::clicked, this, &DecompressPage::browseOutput);
    connect(decompressButton_, &QPushButton::clicked, this, &DecompressPage::run);
}

void DecompressPage::browse() {
    const QString path = QFileDialog::getOpenFileName(
        this, "Choose a .huf file", QString(), "Huffman files (*.huf);;All files (*)");
    if (!path.isEmpty()) {
        selectFile(path);
    }
}

void DecompressPage::browseOutput() {
    QString start = outputEdit_->text().trimmed();
    if (start.isEmpty() && !path_.isEmpty()) {
        start = outputPathFor(path_);
    }

    const QString path = QFileDialog::getSaveFileName(
        this, "Restore the file as", start, "Text files (*.txt);;All files (*)");
    if (!path.isEmpty()) {
        outputEdit_->setText(path);
    }
}

void DecompressPage::selectFile(const QString& path) {
    path_ = path;
    const QFileInfo info(path);

    fileLabel_->setText(info.fileName() + "  —  " + path);
    outputEdit_->setText(outputPathFor(path));
    decompressButton_->setEnabled(true);
    showMessage("");

    // The box says "drop a file here", and one already is here.
    dropLabel_->setVisible(false);

    // Same rule as the compress page: an old result next to a new file name is
    // a screenshot waiting to lie.
    reportBox_->setVisible(false);

    if (info.suffix().compare("huf", Qt::CaseInsensitive) != 0) {
        showMessage("\"" + info.fileName() +
                        "\" does not end in .huf. If it was not written by this "
                        "program it will be rejected when you try.",
                    Theme::Tone::Warn);
    }
}

void DecompressPage::run() {
    if (path_.isEmpty()) {
        return;
    }

    const QString typed = outputEdit_->text().trimmed();
    QString output = QDir::cleanPath(typed.isEmpty() ? outputPathFor(path_) : typed);

    if (QFileInfo(output).absoluteFilePath() == QFileInfo(path_).absoluteFilePath()) {
        showMessage("The output cannot be the archive being read. Choose another name.",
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
    }

    const DecompressResult result = decompressFile(path_.toStdString(), output.toStdString());
    last_ = result;

    if (!result.ok) {
        showMessage(QString::fromStdString(result.error) +
                        " Choose a .huf file this program created.",
                    Theme::Tone::Error);
        reportBox_->setVisible(false);
        emit decompressed();
        return;
    }

    outputEdit_->setText(QString::fromStdString(result.outputPath));
    outputValue_->setText(QString::fromStdString(result.outputPath));
    headerValue_->setText(group(result.headerBytes) + " bytes");
    payloadValue_->setText(group(result.payloadBytes) + " bytes");
    writtenValue_->setText(group(result.writtenBytes) + " bytes");
    reportBox_->setVisible(true);

    showMessage("Done. " + group(result.writtenBytes) + " bytes restored to " +
                    QFileInfo(output).fileName() + " (" + group(result.headerBytes) +
                    "-byte header, " + group(result.payloadBytes) +
                    " bytes of packed bits).",
                Theme::Tone::Good);
    emit decompressed();
}

void DecompressPage::showMessage(const QString& text, Theme::Tone tone) {
    Theme::setTone(messageLabel_, tone);
    messageLabel_->setText(text);
}
