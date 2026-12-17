#include "ArchiveInspectorPage.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cmath>
#include <fstream>

#include "CharNames.h"
#include "Frequency.h"
#include "HuffmanHeader.h"
#include "HuffmanTree.h"
#include "Theme.h"

namespace {

QString group(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

QLabel* makeKey(QWidget* parent, const QString& text) {
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "key");
    return label;
}

QLabel* makeValue(QWidget* parent, const QString& name) {
    auto* label = new QLabel("-", parent);
    label->setProperty("role", "value");
    label->setObjectName(name);
    return label;
}

}  // namespace

ArchiveInspectorPage::ArchiveInspectorPage(QWidget* parent)
    : QWidget(parent), valid_(false) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Inspector", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "An archive carries its own code table in the header, so it can be read "
        "without extracting a byte. This page only looks.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    browseButton_ = new QPushButton("Open archive...", this);
    browseButton_->setObjectName("inspectButton");
    browseButton_->setCursor(Qt::PointingHandCursor);

    fileLabel_ = new QLabel("No archive opened.", this);
    fileLabel_->setObjectName("fileLabel");
    fileLabel_->setWordWrap(true);

    decompressButton_ = new QPushButton("Decompress this archive \u2192", this);
    decompressButton_->setObjectName("inspectDecompressButton");
    decompressButton_->setProperty("primary", true);
    decompressButton_->setCursor(Qt::PointingHandCursor);
    decompressButton_->setEnabled(false);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(8);
    topRow->addWidget(browseButton_);
    topRow->addWidget(fileLabel_, 1);
    topRow->addWidget(decompressButton_);

    messageLabel_ = new QLabel("", this);
    messageLabel_->setObjectName("messageLabel");
    messageLabel_->setWordWrap(true);

    // ---- Left: the header, in words and numbers ----------------------------
    auto* auditBox = new QFrame(this);
    auditBox->setObjectName("reportBox");
    auto* auditLayout = new QVBoxLayout(auditBox);
    auditLayout->setContentsMargins(16, 12, 16, 14);
    auditLayout->setSpacing(8);

    auto* auditTitle = new QLabel("HEADER AUDIT", auditBox);
    auditTitle->setObjectName("cardTitle");

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(5);
    grid->setColumnStretch(1, 1);

    auto addField = [auditBox, grid](int row, const QString& label, const QString& name) {
        grid->addWidget(makeKey(auditBox, label), row, 0);
        QLabel* value = makeValue(auditBox, name);
        grid->addWidget(value, row, 1);
        return value;
    };

    signatureValue_ = addField(0, "Signature", "inspectorSignature");
    formatValue_ = addField(1, "Format", "inspectorStatus");
    originalValue_ = addField(2, "Original size", "inspectorOriginal");
    archiveValue_ = addField(3, "Archive size", "inspectorArchive");
    headerValue_ = addField(4, "Header overhead", "inspectorHeader");
    payloadValue_ = addField(5, "Packed payload", "inspectorPayload");
    symbolsValue_ = addField(6, "Distinct symbols", "inspectorSymbols");
    entropyValue_ = addField(7, "Shannon entropy", "inspectorEntropy");
    rateValue_ = addField(8, "Huffman rate", "inspectorRate");

    auto* note = new QLabel(
        "Entropy is the floor for this distribution. The Huffman rate is what "
        "this particular tree used, and it can never be below the floor.",
        auditBox);
    note->setProperty("role", "key");
    note->setWordWrap(true);

    auditLayout->addWidget(auditTitle);
    auditLayout->addLayout(grid);
    auditLayout->addWidget(note);
    auditLayout->addStretch(1);

    // ---- Right: every symbol the header lists ------------------------------
    auto* tableBox = new QFrame(this);
    tableBox->setObjectName("reportBox");
    auto* tableLayout = new QVBoxLayout(tableBox);
    tableLayout->setContentsMargins(16, 12, 16, 14);
    tableLayout->setSpacing(8);

    auto* tableTitle = new QLabel("SYMBOL TABLE", tableBox);
    tableTitle->setObjectName("cardTitle");

    table_ = new QTableWidget(0, 5, tableBox);
    table_->setHorizontalHeaderLabels({"Character", "Hex", "Frequency", "Share", "Code"});
    table_->verticalHeader()->setVisible(false);
    table_->setShowGrid(false);
    table_->setAlternatingRowColors(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setObjectName("inspectorTable");

    auto* header = table_->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    header->setSectionResizeMode(4, QHeaderView::Stretch);
    table_->setColumnWidth(0, 110);
    table_->setColumnWidth(1, 60);
    table_->setColumnWidth(2, 100);
    table_->setColumnWidth(3, 80);

    tableLayout->addWidget(tableTitle);
    tableLayout->addWidget(table_, 1);

    auto* split = new QHBoxLayout();
    split->setSpacing(10);
    split->addWidget(auditBox, 2);
    split->addWidget(tableBox, 3);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addLayout(topRow);
    layout->addWidget(messageLabel_);
    layout->addLayout(split, 1);

    connect(browseButton_, &QPushButton::clicked, this, &ArchiveInspectorPage::browse);
    connect(decompressButton_, &QPushButton::clicked, this, [this] {
        if (valid_) {
            emit openDecompress(path_);
        }
    });
}

void ArchiveInspectorPage::browse() {
    const QString path = QFileDialog::getOpenFileName(
        this, "Open an archive to inspect", QString(), "Huffman files (*.huf)");
    if (!path.isEmpty()) {
        inspectFile(path);
    }
}

void ArchiveInspectorPage::clearFields() {
    formatValue_->setText("-");
    Theme::setTone(formatValue_, Theme::Tone::None);
    signatureValue_->setText("-");
    originalValue_->setText("-");
    archiveValue_->setText("-");
    headerValue_->setText("-");
    payloadValue_->setText("-");
    symbolsValue_->setText("-");
    entropyValue_->setText("-");
    rateValue_->setText("-");
    table_->setRowCount(0);
}

void ArchiveInspectorPage::inspectFile(const QString& path) {
    path_ = path;
    valid_ = false;
    clearFields();
    decompressButton_->setEnabled(false);

    const QFileInfo info(path);
    fileLabel_->setText(info.fileName() + "  \u2014  " + path);
    showMessage("");

    std::ifstream in(path.toStdString(), std::ios::binary);
    HuffHeader headerData;
    std::string error;

    if (!in) {
        showMessage("That file could not be opened.", Theme::Tone::Error);
        formatValue_->setText("Could not open");
        Theme::setTone(formatValue_, Theme::Tone::Error);
        return;
    }

    // The same reader the decompressor uses, so the inspector cannot call a
    // file valid that the decoder would reject.
    if (!readHeader(in, headerData, error)) {
        showMessage(QString::fromStdString(error), Theme::Tone::Error);
        formatValue_->setText("Not a valid archive");
        Theme::setTone(formatValue_, Theme::Tone::Error);
        return;
    }

    const qint64 archiveBytes = static_cast<qint64>(info.size());
    const qint64 headerBytes =
        kFixedHeaderSize + static_cast<qint64>(kPairSize) * headerData.distinctCount;
    const qint64 payloadBytes = archiveBytes - headerBytes;

    signatureValue_->setText("HUF1");
    originalValue_->setText(group(static_cast<long long>(headerData.originalSize)) + " bytes");
    archiveValue_->setText(group(archiveBytes) + " bytes");
    headerValue_->setText(group(headerBytes) + " bytes");
    symbolsValue_->setText(QString::number(headerData.distinctCount));

    if (payloadBytes < 0) {
        showMessage("The file is shorter than the header it claims to have.",
                    Theme::Tone::Error);
        formatValue_->setText("Truncated");
        Theme::setTone(formatValue_, Theme::Tone::Error);
        payloadValue_->setText("-");
        return;
    }

    payloadValue_->setText(group(payloadBytes) + " bytes");
    formatValue_->setText("Valid");
    Theme::setTone(formatValue_, Theme::Tone::Good);
    valid_ = true;
    decompressButton_->setEnabled(true);

    // Entropy of the distribution the header carries. Every probability comes
    // from the same counts, so this needs no payload at all.
    const double total = static_cast<double>(headerData.originalSize);
    double entropy = 0.0;
    for (int c = 0; c < kCharCount; ++c) {
        if (headerData.freq[c] <= 0) {
            continue;
        }
        const double p = static_cast<double>(headerData.freq[c]) / total;
        entropy -= p * std::log2(p);
    }
    entropyValue_->setText(QString::number(entropy, 'f', 2) + " bits per byte");

    // The tree from the header, then the codes it produces. Same heap and same
    // merges as the compressor, so these are the codes the file was written
    // with, not a guess.
    HuffmanNode* root = buildTree(headerData.freq);
    std::string codes[kCharCount];
    if (root != nullptr) {
        generateCodes(root, codes);

        long long bits = 0;
        for (int c = 0; c < kCharCount; ++c) {
            bits += headerData.freq[c] * static_cast<long long>(codes[c].size());
        }
        const double rate = total > 0 ? static_cast<double>(bits) / total : 0.0;
        rateValue_->setText(QString::number(rate, 'f', 2) + " bits per byte");
    } else {
        rateValue_->setText("No symbols");
    }

    table_->setRowCount(0);
    for (int c = 0; c < kCharCount; ++c) {
        if (headerData.freq[c] <= 0) {
            continue;
        }
        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(describeChar(c)));
        table_->setItem(row, 1, new QTableWidgetItem(hexByte(c)));
        table_->setItem(row, 2, new QTableWidgetItem(group(headerData.freq[c])));

        const double share = total > 0
                                 ? 100.0 * static_cast<double>(headerData.freq[c]) / total
                                 : 0.0;
        table_->setItem(row, 3,
                        new QTableWidgetItem(QString::number(share, 'f', 1) + " %"));
        table_->setItem(row, 4,
                        new QTableWidgetItem(QString::fromStdString(codes[c])));
    }

    freeTree(root);

    if (payloadBytes == 0) {
        showMessage("Header only: this archive holds no payload, so the original "
                    "file was empty.",
                    Theme::Tone::Warn);
    }
}

void ArchiveInspectorPage::showMessage(const QString& text, Theme::Tone tone) {
    Theme::setTone(messageLabel_, tone);
    messageLabel_->setText(text);
}
