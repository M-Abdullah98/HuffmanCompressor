#include "HistoryPage.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

// A log longer than this is a file nobody reads, so the oldest runs fall off
// the end. Two hundred runs is several lab sessions of work.
constexpr int kLimit = 200;

QString historyFile() {
    // The smoke test points this at a scratch file, so running the checks never
    // touches the log of whoever is using the program.
    const QString override = qEnvironmentVariable("HUF_HISTORY_FILE");
    if (!override.isEmpty()) {
        return override;
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/history.json";
}

QTableWidgetItem* cell(const QString& text, int entryIndex) {
    auto* item = new QTableWidgetItem(text);
    // The row remembers which entry it stands for, so the buttons still find
    // the right file after the list has been filtered.
    item->setData(Qt::UserRole, entryIndex);
    return item;
}

}  // namespace

HistoryPage::HistoryPage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("History", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "Every compress and restore is written down here, newest first, and the "
        "list is still here after the program is closed.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    searchEdit_ = new QLineEdit(this);
    searchEdit_->setObjectName("historySearch");
    searchEdit_->setPlaceholderText("Search by file name");
    searchEdit_->setClearButtonEnabled(true);

    filterBox_ = new QComboBox(this);
    filterBox_->setObjectName("historyFilter");
    filterBox_->addItems({"All runs", "Compressed", "Restored", "Failed"});

    auto* filterRow = new QHBoxLayout();
    filterRow->setSpacing(8);
    filterRow->addWidget(searchEdit_, 1);
    filterRow->addWidget(filterBox_);

    countLabel_ = new QLabel("No runs yet.", this);
    countLabel_->setObjectName("historyCount");
    countLabel_->setProperty("role", "key");

    inspectButton_ = new QPushButton("Inspect archive", this);
    inspectButton_->setObjectName("inspectHistoryButton");
    inspectButton_->setCursor(Qt::PointingHandCursor);

    folderButton_ = new QPushButton("Open output folder", this);
    folderButton_->setObjectName("openHistoryFolderButton");
    folderButton_->setCursor(Qt::PointingHandCursor);

    clearButton_ = new QPushButton("Clear history", this);
    clearButton_->setObjectName("clearHistoryButton");
    clearButton_->setCursor(Qt::PointingHandCursor);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(8);
    actionRow->addWidget(countLabel_, 1);
    actionRow->addWidget(inspectButton_);
    actionRow->addWidget(folderButton_);
    actionRow->addWidget(clearButton_);

    emptyLabel_ = new QLabel(
        "Nothing recorded yet. Compress or restore a file and the run appears "
        "here with the sizes it produced.",
        this);
    emptyLabel_->setObjectName("historyEmpty");
    emptyLabel_->setProperty("role", "key");
    emptyLabel_->setWordWrap(true);

    table_ = new QTableWidget(0, 4, this);
    table_->setHorizontalHeaderLabels({"When", "File", "Operation", "Result"});
    table_->verticalHeader()->setVisible(false);
    table_->setShowGrid(false);
    table_->setAlternatingRowColors(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setObjectName("historyTable");

    auto* header = table_->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    // The slack goes to the result line: a failure explains itself there, and
    // the file name has a tooltip for the cases where it has to be cut short.
    header->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->setColumnWidth(0, 150);
    table_->setColumnWidth(1, 240);
    table_->setColumnWidth(2, 100);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addLayout(filterRow);
    layout->addLayout(actionRow);
    layout->addWidget(emptyLabel_);
    layout->addWidget(table_, 1);

    connect(searchEdit_, &QLineEdit::textChanged, this, &HistoryPage::rebuild);
    connect(filterBox_, &QComboBox::currentIndexChanged, this, &HistoryPage::rebuild);
    connect(table_, &QTableWidget::itemSelectionChanged, this,
            &HistoryPage::updateButtons);
    connect(table_, &QTableWidget::itemDoubleClicked, this,
            [this](QTableWidgetItem*) { inspectSelected(); });
    connect(inspectButton_, &QPushButton::clicked, this, &HistoryPage::inspectSelected);
    connect(folderButton_, &QPushButton::clicked, this, &HistoryPage::openOutputFolder);
    connect(clearButton_, &QPushButton::clicked, this, &HistoryPage::clearHistory);

    load();
}

void HistoryPage::record(const QString& operation, const QString& source,
                         const QString& output, bool ok, const QString& detail) {
    Entry entry;
    entry.time = QDateTime::currentDateTime();
    entry.operation = operation;
    entry.sourcePath = source;
    entry.outputPath = output;
    entry.ok = ok;
    entry.detail = detail;

    entries_.prepend(entry);
    while (entries_.size() > kLimit) {
        entries_.removeLast();
    }

    save();
    rebuild();
}

void HistoryPage::load() {
    entries_.clear();

    QFile file(historyFile());
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        for (const QJsonValue& value : document.array()) {
            const QJsonObject object = value.toObject();
            Entry entry;
            entry.time = QDateTime::fromString(object.value("time").toString(), Qt::ISODate);
            entry.operation = object.value("operation").toString();
            entry.sourcePath = object.value("source").toString();
            entry.outputPath = object.value("output").toString();
            entry.ok = object.value("ok").toBool();
            entry.detail = object.value("detail").toString();
            entries_.append(entry);
        }
    }

    // A file that is missing or unreadable simply means an empty list, not an
    // error message: a first launch has no history yet.
    rebuild();
}

void HistoryPage::save() const {
    QJsonArray array;
    for (const Entry& entry : entries_) {
        QJsonObject object;
        object.insert("time", entry.time.toString(Qt::ISODate));
        object.insert("operation", entry.operation);
        object.insert("source", entry.sourcePath);
        object.insert("output", entry.outputPath);
        object.insert("ok", entry.ok);
        object.insert("detail", entry.detail);
        array.append(object);
    }

    const QString path = historyFile();
    QDir().mkpath(QFileInfo(path).absolutePath());

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(array).toJson(QJsonDocument::Compact));
    }
}

void HistoryPage::rebuild() {
    table_->setRowCount(0);

    const QString needle = searchEdit_->text().trimmed();
    const int filter = filterBox_->currentIndex();

    for (int index = 0; index < entries_.size(); ++index) {
        const Entry& entry = entries_.at(index);

        if (!needle.isEmpty() &&
            !QFileInfo(entry.sourcePath).fileName().contains(needle, Qt::CaseInsensitive)) {
            continue;
        }
        // 1 Compressed, 2 Restored, 3 Failed: the three useful views of a mixed
        // log, and the three reasons someone opens this page.
        if (filter == 1 && !(entry.operation == "Compress" && entry.ok)) {
            continue;
        }
        if (filter == 2 && !(entry.operation == "Decompress" && entry.ok)) {
            continue;
        }
        if (filter == 3 && entry.ok) {
            continue;
        }

        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, cell(entry.time.toString("yyyy-MM-dd  HH:mm:ss"), index));

        auto* name = new QTableWidgetItem(QFileInfo(entry.sourcePath).fileName());
        name->setToolTip(entry.sourcePath);
        table_->setItem(row, 1, name);

        table_->setItem(row, 2, new QTableWidgetItem(entry.operation));

        const QString result = entry.ok ? entry.detail : "Failed: " + entry.detail;
        auto* resultItem = new QTableWidgetItem(result);
        resultItem->setToolTip(result);
        table_->setItem(row, 3, resultItem);
    }

    const int shown = table_->rowCount();
    table_->setVisible(shown > 0);
    emptyLabel_->setVisible(shown == 0);

    if (entries_.isEmpty()) {
        countLabel_->setText("No runs yet.");
    } else if (shown == entries_.size()) {
        countLabel_->setText(QString("%1 run%2 recorded.")
                                 .arg(entries_.size())
                                 .arg(entries_.size() == 1 ? "" : "s"));
    } else {
        countLabel_->setText(QString("%1 of %2 runs shown.").arg(shown).arg(entries_.size()));
    }

    updateButtons();
}

const HistoryPage::Entry* HistoryPage::targetEntry() const {
    const QModelIndexList selected =
        table_->selectionModel() ? table_->selectionModel()->selectedRows()
                                 : QModelIndexList();
    const int row = selected.isEmpty() ? (table_->rowCount() > 0 ? 0 : -1)
                                       : selected.first().row();
    if (row < 0) {
        return nullptr;
    }

    const QTableWidgetItem* first = table_->item(row, 0);
    const int index = first ? first->data(Qt::UserRole).toInt() : -1;
    return (index >= 0 && index < entries_.size()) ? &entries_.at(index) : nullptr;
}

void HistoryPage::updateButtons() {
    const Entry* entry = targetEntry();

    // A compress run ends in a .huf file, a restore begins with one. Either way
    // the archive that exists is the one the inspector can open.
    const QString archive = entry == nullptr ? QString() : archivePath(*entry);
    inspectButton_->setEnabled(!archive.isEmpty() && QFile::exists(archive) &&
                               QFileInfo(archive).suffix().compare("huf", Qt::CaseInsensitive) == 0);
    folderButton_->setEnabled(entry != nullptr && !entry->outputPath.isEmpty());
    clearButton_->setEnabled(!entries_.isEmpty());
}

QString HistoryPage::archivePath(const Entry& entry) const {
    if (entry.operation == "Decompress") {
        return entry.sourcePath;
    }
    return entry.outputPath;
}

void HistoryPage::inspectSelected() {
    const Entry* entry = targetEntry();
    if (entry == nullptr) {
        return;
    }
    const QString archive = archivePath(*entry);
    if (QFile::exists(archive)) {
        emit inspectArchive(archive);
    }
}

void HistoryPage::openOutputFolder() {
    const Entry* entry = targetEntry();
    if (entry == nullptr || entry->outputPath.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(
        QUrl::fromLocalFile(QFileInfo(entry->outputPath).absolutePath()));
}

void HistoryPage::clearHistory() {
    if (entries_.isEmpty()) {
        return;
    }

    // The log can be the only record of where a file went, so it is not
    // discarded on a single click.
    const auto answer = QMessageBox::question(
        this, "Clear history?",
        QString("Forget all %1 recorded runs? The files themselves are not touched.")
            .arg(entries_.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    entries_.clear();
    save();
    rebuild();
}
