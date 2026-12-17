// Phase 9 verification: build the real MainWindow, press the real buttons and
// read the real labels. Nothing here is a mock.
//
// Run with:  ctest --test-dir build --output-on-failure
// or execute build/huffman-gui-test.exe directly (it forces the offscreen
// platform, so it never opens a window on the desktop).

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFrame>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeySequence>
#include <QAction>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QMimeData>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QTableWidget>
#include <QUrl>

#include <cstdio>

#include "MainWindow.h"
#include "Theme.h"
#include "pages/ArchiveInspectorPage.h"
#include "pages/CodeExplorerPage.h"
#include "pages/CompressPage.h"
#include "pages/DashboardPage.h"
#include "pages/DecompressPage.h"
#include "pages/HistoryPage.h"
#include "pages/SettingsPage.h"

#ifndef HUFF_SAMPLES_DIR
#define HUFF_SAMPLES_DIR "samples"
#endif

namespace {

int failures = 0;

void check(bool ok, const QString& what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.toLocal8Bit().constData());
    if (!ok) {
        ++failures;
    }
}

QString labelText(QWidget* root, const char* name) {
    if (auto* label = root->findChild<QLabel*>(name)) {
        return label->text();
    }
    return QString("<no label named %1>").arg(name);
}

QPushButton* buttonNamed(QWidget* root, const QString& text) {
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
}

// Press a section button in the sidebar, the way a user would.
void clickNav(QButtonGroup* group, int index) {
    if (auto* button = group->button(index)) {
        button->click();
    }
    QApplication::processEvents();
}

// Character -> code, read straight out of a table widget.
QMap<QString, QString> codesInTable(QTableWidget* table, int codeColumn) {
    QMap<QString, QString> codes;
    for (int row = 0; row < table->rowCount(); ++row) {
        if (table->item(row, 0) && table->item(row, codeColumn)) {
            codes.insert(table->item(row, 0)->text(), table->item(row, codeColumn)->text());
        }
    }
    return codes;
}

// A real drag-and-drop: one QDragEnterEvent and one QDropEvent carrying a file
// URL, delivered through QApplication::sendEvent exactly as Qt would deliver a
// mouse-driven drop. Returns whether the page accepted the drag.
bool dropFiles(QWidget* target, const QStringList& paths) {
    QMimeData mime;
    QList<QUrl> urls;
    for (const QString& path : paths) {
        urls.append(QUrl::fromLocalFile(path));
    }
    mime.setUrls(urls);

    QDragEnterEvent enter(QPoint(20, 20), Qt::CopyAction, &mime, Qt::LeftButton,
                          Qt::NoModifier);
    QApplication::sendEvent(target, &enter);
    const bool accepted = enter.isAccepted();

    QDropEvent drop(QPointF(20, 20), Qt::CopyAction, &mime, Qt::LeftButton,
                    Qt::NoModifier);
    QApplication::sendEvent(target, &drop);

    return accepted;
}

bool dropFile(QWidget* target, const QString& path) {
    return dropFiles(target, {path});
}

QByteArray fileBytes(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

}  // namespace

int main(int argc, char** argv) {
    // Must happen before QApplication exists.
    qputenv("QT_QPA_PLATFORM", "offscreen");
    // The log goes to a scratch file, so the checks never rewrite the history of
    // whoever is running them.
    qputenv("HUF_HISTORY_FILE", "gui_smoke_history.json");

    // Clear any leftover scratch files from interrupted runs before starting.
    QDir("gui_smoke").removeRecursively();
    QFile::remove("gui_smoke_history.json");

    QApplication app(argc, argv);

    const Theme::Mode savedMode = Theme::load();

    MainWindow window;
    window.show();
    QApplication::processEvents();

    // ---- 1. Top bar ---------------------------------------------------------
    auto* navGroup = window.findChild<QButtonGroup*>("navGroup");
    auto* stack = window.findChild<QStackedWidget*>("stack");

    check(navGroup != nullptr, "the top bar has a section button group");
    check(stack != nullptr, "the page stack exists");

    if (navGroup == nullptr || stack == nullptr) {
        std::printf("\nCANNOT CONTINUE WITHOUT THE WINDOW\n");
        return 1;
    }

    check(navGroup->buttons().size() == 7, "the sidebar has seven section buttons");
    check(stack->count() == 7, "the stack has seven pages");
    check(!window.windowIcon().isNull(), "the window carries the application logo");
    check(window.findChild<QWidget*>("brandLogo") != nullptr,
          "the sidebar draws the logo mark, not a letter");

    auto* sidebar = window.findChild<QWidget*>("sidebar");
    check(sidebar != nullptr, "the window has a sidebar");

    const QStringList expected = {"Overview", "Compress", "Decompress", "Inspector",
                                  "Code explorer", "History", "Settings"};
    bool namesMatch = true;
    for (int index = 0; index < expected.size(); ++index) {
        auto* button = navGroup->button(index);
        auto* nameLabel = button != nullptr ? button->findChild<QLabel*>("navText") : nullptr;
        namesMatch = namesMatch && nameLabel != nullptr &&
                     nameLabel->text() == expected[index];
    }
    check(namesMatch,
          "the seven buttons are Overview through Settings, in order");

    bool everyButtonSwitches = true;
    for (int index = 0; index < 7; ++index) {
        clickNav(navGroup, index);
        auto* clicked = navGroup->button(index);
        if (stack->currentIndex() != index || clicked == nullptr || !clicked->isChecked()) {
            everyButtonSwitches = false;
        }
    }
    check(everyButtonSwitches,
          "pressing each button switches to that page and keeps it lit");
    check(window.findChild<QLabel*>("brandTitle") != nullptr,
          "the sidebar shows the program name");

    // ---- 1b. The sidebar folds and still moves between pages ----------------
    auto* collapseButton = window.findChild<QPushButton*>("collapseButton");
    check(collapseButton != nullptr, "the sidebar has a fold button");

    if (sidebar != nullptr && collapseButton != nullptr) {
        const int expandedWidth = sidebar->width();

        collapseButton->click();
        QApplication::processEvents();
        check(sidebar->width() < expandedWidth, "folding the sidebar makes it narrower");

        clickNav(navGroup, 2);
        check(stack->currentIndex() == 2, "a folded sidebar still switches pages");

        collapseButton->click();
        QApplication::processEvents();
        check(sidebar->width() == expandedWidth, "unfolding it gives the width back");
    }

    // ---- 1c. Keyboard shortcuts --------------------------------------------
    QMap<QString, QShortcut*> shortcuts;
    for (QShortcut* shortcut : window.findChildren<QShortcut*>()) {
        shortcuts.insert(shortcut->key().toString(), shortcut);
    }

    bool numbered = true;
    for (int slot = 1; slot <= 7; ++slot) {
        numbered = numbered && shortcuts.contains(QString("Ctrl+%1").arg(slot));
    }
    check(numbered, "Ctrl+1 to Ctrl+7 are all bound");
    check(shortcuts.contains("Ctrl+T"), "Ctrl+T switches the theme");

    if (QShortcut* third = shortcuts.value("Ctrl+3")) {
        QMetaObject::invokeMethod(third, "activated", Qt::DirectConnection);
        QApplication::processEvents();
        check(stack->currentIndex() == 2, "Ctrl+3 opens the decompress page");
    }

    if (QShortcut* seventhShortcut = shortcuts.value("Ctrl+7")) {
        QMetaObject::invokeMethod(seventhShortcut, "activated", Qt::DirectConnection);
        QApplication::processEvents();
        check(stack->currentIndex() == 6, "Ctrl+7 opens the settings page");
    }
    clickNav(navGroup, 0);

    // ---- 1e. The quick samples and the status strip shortcuts --------------
    auto* sampleButton = window.findChild<QPushButton*>("sampleButton");
    check(sampleButton != nullptr, "the sidebar has a quick-sample menu");

    if (sampleButton != nullptr && sampleButton->menu() != nullptr) {
        const QList<QAction*> entries = sampleButton->menu()->actions();
        check(entries.size() == 5, "the menu lists the five sample files");

        QAction* archiveEntry = nullptr;
        for (QAction* action : entries) {
            if (action->text() == "csv.huf") {
                archiveEntry = action;
            }
        }
        check(archiveEntry != nullptr, "one of them is an archive");

        if (archiveEntry != nullptr) {
            archiveEntry->trigger();
            QApplication::processEvents();
            auto* sampledDecompress = window.findChild<DecompressPage*>();
            check(stack->currentIndex() == 2, "an archive sample opens Decompress");
            check(sampledDecompress != nullptr &&
                      labelText(sampledDecompress, "fileLabel").contains("csv.huf"),
                  "with that sample already chosen");
        }
    } else {
        check(false, "the menu lists the five sample files");
    }

    auto* stripInspect = window.findChild<QPushButton*>("statusInspectButton");
    auto* stripFolder = window.findChild<QPushButton*>("statusFolderButton");
    check(stripInspect != nullptr && stripFolder != nullptr,
          "the status strip carries an inspect button and a folder button");
    check(stripInspect != nullptr && !stripInspect->isEnabled() && stripFolder != nullptr &&
              !stripFolder->isEnabled(),
          "both wait, disabled, until a compression finishes");

    // ---- 2. Compress samples/tiny.txt through the window --------------------
    QDir().mkpath("gui_smoke");
    QFile::remove("gui_smoke/tiny.txt");
    QFile::remove("gui_smoke/tiny.huf");
    check(QFile::copy(QString(HUFF_SAMPLES_DIR) + "/tiny.txt", "gui_smoke/tiny.txt"),
          "copied tiny.txt to a scratch folder");

    clickNav(navGroup, 1);

    auto* compressPage = window.findChild<CompressPage*>();
    check(compressPage != nullptr, "the compress page is in the window");
    if (compressPage == nullptr) {
        return 1;
    }

    // Nothing has been compressed yet, so there is no table to show.
    auto* emptyTable = compressPage->findChild<QTableWidget*>("charTable");
    check(emptyTable != nullptr && !emptyTable->isVisible(),
          "the character table stays hidden before the first run");

    auto* compressButton = buttonNamed(compressPage, "Compress");
    check(compressButton != nullptr, "the Compress button exists");
    check(compressButton != nullptr && !compressButton->isEnabled(),
          "Compress is disabled before a file is chosen");

    const bool compressDragAccepted = dropFile(&window, "gui_smoke/tiny.txt");
    QApplication::processEvents();

    check(compressDragAccepted, "the window accepts a dragged file");
    check(stack->currentIndex() == 1, "a dropped text file routes to Compress");
    check(labelText(compressPage, "fileLabel").contains("tiny.txt"),
          "the dropped file name appears on the compress page");
    check(compressButton != nullptr && compressButton->isEnabled(),
          "Compress enables after a drop");

    compressButton->click();
    QApplication::processEvents();

    check(labelText(compressPage, "originalValue") == "11 bytes",
          "the report says the original is 11 bytes");
    check(labelText(compressPage, "compressedValue") == "41 bytes",
          "the report says the compressed file is 41 bytes");
    check(labelText(compressPage, "ratioValue").startsWith("3.727"),
          "the ratio is 3.727");
    check(labelText(compressPage, "ratioValue").contains("372.7% of original"),
          "and it says 372.7% of the original");
    check(labelText(compressPage, "savedValue").contains("-30"),
          "space saved is negative, -30 bytes");

    const QString compressMessage = labelText(compressPage, "messageLabel");
    check(compressMessage.contains("larger than the original"),
          "the amber message explains why a tiny file grows");
    check(fileBytes("gui_smoke/tiny.huf").size() == 41,
          "the .huf file on disk is 41 bytes");

    auto* charTable = compressPage->findChild<QTableWidget*>("charTable");
    check(charTable != nullptr && charTable->rowCount() == 5,
          "the character table has five rows");

    const QMap<QString, QString> pageCodes =
        charTable ? codesInTable(charTable, 3) : QMap<QString, QString>();
    check(pageCodes.value("a") == "0", "the table shows a = 0");
    check(pageCodes.value("c") == "100", "the table shows c = 100");
    check(pageCodes.value("d") == "101", "the table shows d = 101");
    check(pageCodes.value("b") == "110", "the table shows b = 110");
    check(pageCodes.value("r") == "111", "the table shows r = 111");

    // ---- 3. The dashboard repeated the result ------------------------------
    const QString summary = labelText(&window, "dashboardSummary");
    check(summary.contains("Compressed") && summary.contains("41"),
          "the dashboard shows the last run");

    // ---- 3b. The status strip keeps the last run across page switches -------
    auto* statusChip = window.findChild<QLabel*>("statusChip");
    auto* metricChip = window.findChild<QLabel*>("metricChip");
    check(statusChip != nullptr && statusChip->text() == "GREW",
          "the status chip reports the last compression");
    check(metricChip != nullptr && metricChip->text().contains("larger"),
          "the metric chip speaks in percentages for a compression");

    check(stripInspect != nullptr && stripInspect->isEnabled(),
          "a finished compression enables Inspect code table");
    check(stripFolder != nullptr && stripFolder->isEnabled(),
          "and Open output folder");

    if (stripInspect != nullptr) {
        clickNav(navGroup, 0);
        stripInspect->click();
        QApplication::processEvents();
        check(stack->currentIndex() == 4, "Inspect code table opens the code explorer");
    }

    const QString chipBefore = statusChip ? statusChip->text() : QString();
    clickNav(navGroup, 0);
    check(statusChip != nullptr && statusChip->text() == chipBefore,
          "switching pages keeps the last operation in the status strip");

    // ---- 3c. The overview counters, pipeline and feed -----------------------
    auto* dashboard = window.findChild<DashboardPage*>();
    check(dashboard != nullptr, "the dashboard is in the window");

    auto* kpiFiles = window.findChild<QLabel*>("kpiFiles");
    auto* kpiFilesCaption = window.findChild<QLabel*>("kpiFilesCaption");
    auto* kpiSaved = window.findChild<QLabel*>("kpiSaved");
    auto* kpiSavedCaption = window.findChild<QLabel*>("kpiSavedCaption");
    auto* kpiRatio = window.findChild<QLabel*>("kpiRatio");
    auto* kpiRatioCaption = window.findChild<QLabel*>("kpiRatioCaption");
    auto* pipelineLabel = window.findChild<QLabel*>("pipelineLabel");

    check(kpiFiles != nullptr && kpiFiles->text() == "1",
          "the files counter counts the compression");
    check(kpiFilesCaption != nullptr && kpiFilesCaption->text().contains("1 compressed"),
          "the files counter splits compressed from restored");
    check(kpiSaved != nullptr && kpiSaved->text().startsWith("-"),
          "the space counter shows tiny.txt growing rather than shrinking");
    check(kpiSavedCaption != nullptr && kpiSavedCaption->text().contains("1 archive"),
          "the space counter says how many archives it covers");
    check(kpiRatio != nullptr && kpiRatio->text().contains("%"),
          "the saving counter is a percentage");
    check(kpiRatioCaption != nullptr && kpiRatioCaption->text().contains("bits per byte"),
          "and it compares the code rate with a raw byte");
    check(pipelineLabel != nullptr && pipelineLabel->text().contains("5 symbols") &&
              pipelineLabel->text().contains("4 merges") &&
              pipelineLabel->text().contains("9 nodes"),
          "the pipeline strip shows the symbols, merges and nodes of tiny.txt");

    check(dashboard != nullptr && dashboard->findChildren<QFrame*>("feedRow").size() == 1,
          "the activity feed lists the compression");
    if (dashboard != nullptr && !dashboard->findChildren<QFrame*>("feedRow").isEmpty()) {
        QStringList rowText;
        for (QLabel* label : dashboard->findChildren<QFrame*>("feedRow").first()
                                  ->findChildren<QLabel*>()) {
            rowText << label->text();
        }
        const QString joined = rowText.join(" | ");
        check(joined.contains("tiny.txt") && joined.contains("Compress"),
              "the feed row names the file and the operation");
    }

    // ---- 4. The code explorer agrees ---------------------------------------
    clickNav(navGroup, 4);

    auto* codeTablePage = window.findChild<CodeExplorerPage*>();
    auto* codeTable = codeTablePage ? codeTablePage->findChild<QTableWidget*>("codeTable")
                                    : nullptr;
    check(codeTable != nullptr && codeTable->rowCount() == 5,
          "the code explorer lists five characters");
    if (codeTable != nullptr) {
        const QMap<QString, QString> codes = codesInTable(codeTable, 4);
        check(codes == pageCodes, "the code explorer shows the same codes as the report");
    }

    // ---- 4b. The dashboard shortcuts ---------------------------------------
    if (dashboard != nullptr) {
        auto* toCompress = buttonNamed(dashboard, "Compress a file");
        auto* toDecompress = buttonNamed(dashboard, "Decompress a .huf file");
        check(toCompress != nullptr && toDecompress != nullptr,
              "both dashboard shortcuts exist");

        if (toCompress != nullptr && toDecompress != nullptr) {
            toCompress->click();
            QApplication::processEvents();
            check(navGroup->button(1)->isChecked() && stack->currentIndex() == 1,
                  "the Compress shortcut opens the compress page");

            toDecompress->click();
            QApplication::processEvents();
            check(navGroup->button(2)->isChecked() && stack->currentIndex() == 2,
                  "the Decompress shortcut opens the decompress page");
        }
    }

    // ---- 4c. Choosing a new file must not leave the old report up ----------
    clickNav(navGroup, 1);

    auto* reportBox = compressPage->findChild<QFrame*>("reportBox");
    check(reportBox != nullptr && reportBox->isVisible(),
          "the report is visible after a successful run");

    compressPage->selectFile("gui_smoke/tiny.txt");
    QApplication::processEvents();
    check(reportBox != nullptr && !reportBox->isVisible(),
          "choosing a file again hides the stale report");

    // ---- 4d. A .huf must not be its own output (v2.0 anomaly F-01) --------
    QFile::remove("gui_smoke/archive.huf");
    QFile::remove("gui_smoke/archive_compressed.huf");
    check(QFile::copy("gui_smoke/tiny.huf", "gui_smoke/archive.huf"),
          "copied tiny.huf to a second archive");

    compressPage->selectFile("gui_smoke/archive.huf");
    QApplication::processEvents();
    if (auto* again = buttonNamed(compressPage, "Compress")) {
        again->click();
    }
    QApplication::processEvents();

    check(labelText(compressPage, "outputValue").endsWith("archive_compressed.huf"),
          "compressing a .huf picks archive_compressed.huf, not itself");
    check(fileBytes("gui_smoke/archive.huf").size() == 41,
          "the .huf being compressed is left untouched");
    check(QFile::exists("gui_smoke/archive_compressed.huf"),
          "and the second archive is written");

    // ---- 5. Decompress it back through the window --------------------------
    // Remove the original so the output name is free and no overwrite dialog
    // appears; the bytes are compared against samples/tiny.txt instead.
    QFile::remove("gui_smoke/tiny.txt");

    clickNav(navGroup, 2);

    auto* decompressPage = window.findChild<DecompressPage*>();
    check(decompressPage != nullptr, "the decompress page is in the window");
    if (decompressPage == nullptr) {
        return 1;
    }

    const bool decompressDragAccepted = dropFile(&window, "gui_smoke/tiny.huf");
    QApplication::processEvents();

    check(decompressDragAccepted, "the window accepts a dragged archive");
    check(stack->currentIndex() == 2, "a dropped .huf routes to Decompress");
    check(labelText(decompressPage, "fileLabel").contains("tiny.huf"),
          "the dropped file name appears on the decompress page");

    auto* decompressButton = buttonNamed(decompressPage, "Decompress");
    check(decompressButton != nullptr && decompressButton->isEnabled(),
          "Decompress is enabled once a .huf file is chosen");
    if (decompressButton == nullptr) {
        return 1;
    }

    decompressButton->click();
    QApplication::processEvents();

    const QString decompressMessage = labelText(decompressPage, "messageLabel");
    check(decompressMessage.contains("Done."), "the decompress page reports success");
    check(decompressMessage.contains("11 bytes restored"),
          "and says how many bytes came back");
    check(metricChip != nullptr && metricChip->text().contains("restored"),
          "the metric chip speaks in bytes for a decompression");
    check(kpiFiles != nullptr && kpiFiles->text() == "3",
          "the files counter counts the second compression and the restore");
    check(dashboard != nullptr && dashboard->findChildren<QFrame*>("feedRow").size() == 3,
          "the feed holds one row per run, newest first");

    check(pipelineLabel != nullptr && pipelineLabel->text().contains("Decode:") &&
              pipelineLabel->text().contains("11 characters written"),
          "the pipeline strip switches to the decode walk after a restore");


    const QByteArray restored = fileBytes("gui_smoke/tiny.txt");
    const QByteArray original = fileBytes(QString(HUFF_SAMPLES_DIR) + "/tiny.txt");
    check(!original.isEmpty(), "samples/tiny.txt is readable");
    check(restored == original,
          "the restored file matches samples/tiny.txt byte for byte");

    // ---- 6. Theme ----------------------------------------------------------
    auto* themeButton = window.findChild<QPushButton*>("themeButton");
    check(themeButton != nullptr, "the theme button exists");

    if (themeButton != nullptr) {
        const QColor before = qApp->palette().color(QPalette::Window);
        const Theme::Mode modeBefore = Theme::load();

        themeButton->click();
        QApplication::processEvents();
        const QColor flipped = qApp->palette().color(QPalette::Window);
        check(flipped != before, "clicking the theme button changes the palette");

        // Saved: a fresh read of QSettings has to agree with what is on screen,
        // and applying that saved value - which is what main() does on the next
        // start - has to reproduce the same palette.
        const Theme::Mode modeAfterClick = Theme::load();
        check(modeAfterClick != modeBefore, "the new choice is saved to QSettings");

        Theme::apply(modeAfterClick);
        check(qApp->palette().color(QPalette::Window) == flipped,
              "applying the saved choice, as a restart would, gives the same palette");

        themeButton->click();
        QApplication::processEvents();
        check(qApp->palette().color(QPalette::Window) == before,
              "clicking it again puts the palette back");
        check(Theme::load() == modeBefore, "and the saved value goes back too");
    }

    // Leave the user's saved theme as it was found.
    Theme::save(savedMode);
    Theme::apply(savedMode);

    // ---- 7. A failure is red and leaves the code table alone ---------------
    clickNav(navGroup, 1);

    const int codesBefore = codeTable != nullptr ? codeTable->rowCount() : -1;

    compressPage->selectFile("gui_smoke/does_not_exist.txt");
    QApplication::processEvents();
    if (auto* again = buttonNamed(compressPage, "Compress")) {
        again->click();
    }
    QApplication::processEvents();

    check(labelText(compressPage, "messageLabel").contains("could not be opened"),
          "a missing file shows the error message");
    if (auto* message = compressPage->findChild<QLabel*>("messageLabel")) {
        // No inline colour: the label carries a tone and the active stylesheet
        // picks the shade, so a theme switch recolours it too.
        check(message->property("tone").toString() == "error" &&
                  message->styleSheet().isEmpty(),
              "the failure message is tagged as an error, not painted with a hex value");
    }
    check(codeTable != nullptr && codeTable->rowCount() == codesBefore,
          "a failed run leaves the code table as it was");
    check(kpiFiles != nullptr && kpiFiles->text() == "3",
          "a failed run does not inflate the files counter");
    check(dashboard != nullptr && dashboard->findChildren<QFrame*>("feedRow").size() == 4,
          "but the feed does record the failure");

    // ---- 8. Phase 5: the drop box goes away, Save As aims the output ------
    clickNav(navGroup, 1);
    compressPage->selectFile(QString(HUFF_SAMPLES_DIR) + "/tiny.txt");
    QApplication::processEvents();

    auto* compressDropZone = compressPage->findChild<QLabel*>("dropZone");
    check(compressDropZone != nullptr && !compressDropZone->isVisible(),
          "the compress drop box is gone once a file is chosen");

    auto* outputEdit = compressPage->findChild<QLineEdit*>("compressOutputEdit");
    check(outputEdit != nullptr && outputEdit->text().endsWith("tiny.huf"),
          "the output field starts at the name next to the original");
    check(compressPage->findChild<QPushButton*>("saveAsButton") != nullptr,
          "the compress page has a Save as button");

    // The field decides where the bytes go, not a name computed behind it.
    const QString namedOutput = "gui_smoke/named_by_hand.huf";
    QFile::remove(namedOutput);
    if (outputEdit != nullptr) {
        outputEdit->setText(namedOutput);
    }
    if (auto* go = buttonNamed(compressPage, "Compress")) {
        go->click();
    }
    QApplication::processEvents();
    check(QFile::exists(namedOutput),
          "compressing writes to the name in the output field");
    check(labelText(compressPage, "outputValue").endsWith("named_by_hand.huf"),
          "the report names the file that was actually written");

    clickNav(navGroup, 2);
    decompressPage->selectFile(namedOutput);
    QApplication::processEvents();

    auto* decompressDropZone = decompressPage->findChild<QLabel*>("dropZone");
    check(decompressDropZone != nullptr && !decompressDropZone->isVisible(),
          "the decompress drop box is gone once an archive is chosen");

    auto* restoreEdit = decompressPage->findChild<QLineEdit*>("decompressOutputEdit");
    check(restoreEdit != nullptr && restoreEdit->text().endsWith("named_by_hand.txt"),
          "the restore name follows the archive");
    check(decompressPage->findChild<QPushButton*>("saveAsOutputButton") != nullptr,
          "the decompress page has a Save as button");

    const QString renamedRestore = "gui_smoke/restored_as.huf.txt";
    QFile::remove(renamedRestore);
    if (restoreEdit != nullptr) {
        restoreEdit->setText(renamedRestore);
    }
    if (auto* go = buttonNamed(decompressPage, "Decompress")) {
        go->click();
    }
    QApplication::processEvents();
    check(fileBytes(renamedRestore) == fileBytes(QString(HUFF_SAMPLES_DIR) + "/tiny.txt"),
          "a restore saved under a chosen name holds the original bytes");

    // ---- 9. Phase 5: the batch queue --------------------------------------
    QDir().mkpath("gui_smoke/batch");
    QStringList batchInputs;
    for (int i = 1; i <= 3; ++i) {
        const QString source = QString("gui_smoke/batch/part%1.txt").arg(i);
        QFile::remove(source);
        QFile::remove(QString("gui_smoke/batch/part%1.huf").arg(i));
        QFile::copy(QString(HUFF_SAMPLES_DIR) + "/tiny.txt", source);
        batchInputs << source;
    }

    clickNav(navGroup, 0);
    check(dropFiles(&window, batchInputs), "the window accepts three files at once");
    QApplication::processEvents();

    check(stack->currentIndex() == 1, "a multi-file drop opens Compress");
    auto* queueTable = compressPage->findChild<QTableWidget*>("queueTable");
    check(queueTable != nullptr && queueTable->rowCount() == 3,
          "all three files enter the queue, not just the first");
    check(labelText(&window, "detailLabel").contains("3 files in the batch queue"),
          "the status strip counts the queued files, not zero");
    check(queueTable != nullptr && queueTable->columnWidth(2) == 260,
          "the Status column keeps the width its text needs");
    check(queueTable != nullptr && queueTable->height() < 320,
          "a short queue does not stretch the table down the page");

    if (auto* runAll = buttonNamed(compressPage, "Compress queue")) {
        runAll->click();
    }
    QApplication::processEvents();

    bool queueSucceeded = queueTable != nullptr && queueTable->rowCount() == 3;
    if (queueSucceeded) {
        for (int row = 0; row < queueTable->rowCount(); ++row) {
            queueSucceeded = queueSucceeded && queueTable->item(row, 2) != nullptr &&
                             queueTable->item(row, 2)->text().startsWith("Done");
        }
    }
    check(queueSucceeded, "every queued file is compressed");

    bool queueWritten = true;
    for (int i = 1; i <= 3; ++i) {
        queueWritten = queueWritten &&
                       QFile::exists(QString("gui_smoke/batch/part%1.huf").arg(i));
    }
    check(queueWritten, "each .huf is written next to its own source");
    check(labelText(compressPage, "messageLabel").contains("3 of 3"),
          "the page says how many files it finished");

    // Stop must end the queue between files, not in the middle of one.
    compressPage->selectFile(QString(HUFF_SAMPLES_DIR) + "/tiny.txt");
    QStringList stopInputs;
    for (int i = 1; i <= 3; ++i) {
        const QString source = QString("gui_smoke/batch/stop%1.txt").arg(i);
        QFile::remove(source);
        QFile::remove(QString("gui_smoke/batch/stop%1.huf").arg(i));
        QFile::copy(QString(HUFF_SAMPLES_DIR) + "/tiny.txt", source);
        stopInputs << source;
    }
    compressPage->addToQueue(stopInputs);
    QApplication::processEvents();
    check(queueTable != nullptr && queueTable->rowCount() == 3,
          "a queue added by hand shows one row per file");

    auto* stopButton = compressPage->findChild<QPushButton*>("stopButton");
    check(stopButton != nullptr && !stopButton->isEnabled(),
          "Stop is dead until the queue is running");

    int finishedFiles = 0;
    auto stopAfterFirst = QObject::connect(
        compressPage, &CompressPage::compressed, compressPage, [&finishedFiles, stopButton] {
            if (++finishedFiles == 1 && stopButton != nullptr) {
                stopButton->click();
            }
        });

    if (auto* runAll = buttonNamed(compressPage, "Compress queue")) {
        runAll->click();
    }
    QApplication::processEvents();
    QObject::disconnect(stopAfterFirst);

    check(finishedFiles == 1, "Stop ends the queue after the file in hand");
    check(QFile::exists("gui_smoke/batch/stop1.huf") &&
              !QFile::exists("gui_smoke/batch/stop2.huf") &&
              !QFile::exists("gui_smoke/batch/stop3.huf"),
          "only the files that ran were written");
    check(labelText(compressPage, "messageLabel").startsWith("Stopped"),
          "the page says the queue was stopped");
    check(queueTable != nullptr && queueTable->item(1, 2) != nullptr &&
              queueTable->item(1, 2)->text() == "Queued",
          "the files that did not run stay queued");

    // ---- 10. Phase 6: the inspector and the tree canvas -------------------
    QFile::remove("gui_smoke/phase6.txt");
    QFile::remove("gui_smoke/phase6.huf");
    check(QFile::copy(QString(HUFF_SAMPLES_DIR) + "/tiny.txt", "gui_smoke/phase6.txt"),
          "copied tiny.txt for the inspector to read");

    clickNav(navGroup, 1);
    compressPage->selectFile("gui_smoke/phase6.txt");
    QApplication::processEvents();
    if (auto* go = buttonNamed(compressPage, "Compress")) {
        go->click();
    }
    QApplication::processEvents();

    auto* inspectorPage = window.findChild<ArchiveInspectorPage*>();
    check(inspectorPage != nullptr, "the inspector page is in the window");
    auto* explorerPage = window.findChild<CodeExplorerPage*>();
    check(explorerPage != nullptr, "the code explorer page is in the window");

    if (inspectorPage != nullptr) {
        clickNav(navGroup, 3);
        inspectorPage->inspectFile("gui_smoke/phase6.huf");
        QApplication::processEvents();

        check(labelText(&window, "inspectorStatus") == "Valid",
              "the inspector calls a good archive valid");
        check(labelText(&window, "inspectorSignature") == "HUF1",
              "and names the format it found");
        check(labelText(&window, "inspectorSymbols") == "5",
              "the inspector counts the five symbols");
        check(labelText(&window, "inspectorHeader") == "38 bytes",
              "the header overhead is 38 bytes");
        check(labelText(&window, "inspectorPayload") == "3 bytes",
              "the packed payload is 3 bytes");
        check(labelText(&window, "inspectorEntropy").startsWith("2.04"),
              "Shannon entropy is 2.04 bits per byte");
        check(labelText(&window, "inspectorRate").startsWith("2.09"),
              "the Huffman rate is 2.09 bits per byte");

        auto* inspectorTable = inspectorPage->findChild<QTableWidget*>("inspectorTable");
        check(inspectorTable != nullptr && inspectorTable->rowCount() == 5,
              "the symbol table lists every serialised character");

        auto* toRestore = inspectorPage->findChild<QPushButton*>("inspectDecompressButton");
        check(toRestore != nullptr && toRestore->isEnabled(),
              "a valid archive can be handed to Decompress");
        if (toRestore != nullptr) {
            toRestore->click();
            QApplication::processEvents();
            check(stack->currentIndex() == 2, "the button opens the decompress page");
            check(labelText(decompressPage, "fileLabel").contains("phase6.huf"),
                  "with the inspected archive already chosen");
        }

        // A file that is not an archive must be refused, not half-read.
        QFile bad("gui_smoke/not_an_archive.huf");
        if (bad.open(QIODevice::WriteOnly)) {
            bad.write("NOT an archive at all");
            bad.close();
        }

        clickNav(navGroup, 3);
        inspectorPage->inspectFile("gui_smoke/not_an_archive.huf");
        QApplication::processEvents();

        check(labelText(&window, "inspectorStatus") == "Not a valid archive",
              "a file that is not an archive is not called valid");
        check(labelText(inspectorPage, "messageLabel").contains("not a .huf file"),
              "and the page says why");
        check(inspectorTable != nullptr && inspectorTable->rowCount() == 0,
              "with no numbers left from the file before it");
    }

    if (explorerPage != nullptr) {
        clickNav(navGroup, 4);
        auto* explorerTable = explorerPage->findChild<QTableWidget*>("codeTable");
        auto* view = explorerPage->findChild<QGraphicsView*>("treeView");

        check(explorerTable != nullptr && explorerTable->rowCount() == 5,
              "the explorer lists five characters after a compression");

        const QMap<QString, QString> explorerCodes =
            explorerTable ? codesInTable(explorerTable, 4) : QMap<QString, QString>();
        check(explorerCodes == pageCodes, "the explorer shows the same codes as the report");

        check(view != nullptr && view->scene() != nullptr &&
                  view->scene()->items().size() == 17,
              "the canvas draws nine nodes and eight edges for five characters");

        if (explorerTable != nullptr && view != nullptr && view->scene() != nullptr) {
            explorerTable->selectRow(2);
            QApplication::processEvents();
            check(!view->scene()->property("highlightedCode").toString().isEmpty(),
                  "pressing a row lights up its path in the tree");

            if (auto* zoomIn = buttonNamed(explorerPage, "Zoom +")) {
                const qreal before = view->transform().m11();
                zoomIn->click();
                check(view->transform().m11() > before, "Zoom + enlarges the canvas");
            }

            // One character is a leaf for a root: one shape, no edges.
            QFile single("gui_smoke/onechar.txt");
            if (single.open(QIODevice::WriteOnly)) {
                single.write(QByteArray(64, 'q'));
                single.close();
            }
            QFile::remove("gui_smoke/onechar.huf");

            clickNav(navGroup, 1);
            compressPage->selectFile("gui_smoke/onechar.txt");
            QApplication::processEvents();
            if (auto* go = buttonNamed(compressPage, "Compress")) {
                go->click();
            }
            QApplication::processEvents();

            clickNav(navGroup, 4);
            check(explorerTable->rowCount() == 1,
                  "a single-symbol file gets one row");
            check(view->scene()->items().size() == 1,
                  "and its tree is one leaf with no edges");

            // The canvas is painted by hand, so a theme change has to redraw it.
            Theme::apply(Theme::Mode::Light);
            QApplication::processEvents();
            check(view->scene()->items().size() == 1,
                  "the tree survives a theme switch");
            Theme::apply(savedMode);
            QApplication::processEvents();
        }
    }

    // ---- 11. Phase 7: the history log and the settings page ----------------
    auto* historyPage = window.findChild<HistoryPage*>();
    auto* settingsPage = window.findChild<SettingsPage*>();
    check(historyPage != nullptr, "the history page is in the window");
    check(settingsPage != nullptr, "the settings page is in the window");

    clickNav(navGroup, 5);
    check(stack->currentIndex() == 5, "the History button opens the log");

    auto* historyTable =
        historyPage ? historyPage->findChild<QTableWidget*>("historyTable") : nullptr;
    check(historyTable != nullptr && historyTable->rowCount() > 0,
          "the log lists the runs already made");
    check(QFile::exists("gui_smoke_history.json"),
          "the log is written to disk, not only held in memory");

    auto* historySearch =
        historyPage ? historyPage->findChild<QLineEdit*>("historySearch") : nullptr;
    if (historyTable != nullptr && historySearch != nullptr) {
        historySearch->setText("phase6");
        QApplication::processEvents();

        bool onlyMatches = historyTable->rowCount() > 0;
        for (int row = 0; row < historyTable->rowCount(); ++row) {
            onlyMatches = onlyMatches && historyTable->item(row, 1) != nullptr &&
                          historyTable->item(row, 1)->text().contains("phase6");
        }
        check(onlyMatches, "searching the log narrows it to the matching file");

        historySearch->clear();
        QApplication::processEvents();
    }

    if (auto* filter = historyPage ? historyPage->findChild<QComboBox*>("historyFilter")
                                   : nullptr) {
        filter->setCurrentIndex(3);   // Failed
        QApplication::processEvents();

        bool onlyFailures = historyTable != nullptr && historyTable->rowCount() > 0;
        for (int row = 0; historyTable != nullptr && row < historyTable->rowCount(); ++row) {
            onlyFailures = onlyFailures && historyTable->item(row, 3) != nullptr &&
                           historyTable->item(row, 3)->text().startsWith("Failed:");
        }
        check(onlyFailures, "the Failed filter keeps only the runs that failed");

        filter->setCurrentIndex(0);
        QApplication::processEvents();
    }

    // Inspecting from the log has to open the archive the row points at.
    if (historyTable != nullptr) {
        int row = -1;
        for (int i = 0; i < historyTable->rowCount(); ++i) {
            if (historyTable->item(i, 1) != nullptr &&
                historyTable->item(i, 1)->text() == "onechar.txt") {
                row = i;
                break;
            }
        }
        check(row >= 0, "the log remembers the runs from earlier pages");

        auto* inspectFromHistory =
            historyPage->findChild<QPushButton*>("inspectHistoryButton");
        if (row >= 0 && inspectFromHistory != nullptr) {
            historyTable->selectRow(row);
            QApplication::processEvents();
            inspectFromHistory->click();
            QApplication::processEvents();

            check(stack->currentIndex() == 3, "Inspect archive opens the inspector");
            check(labelText(&window, "inspectorStatus") == "Valid",
                  "and reads the archive that row points at");
        }
    }

    // ---- The settings page ------------------------------------------------
    clickNav(navGroup, 6);
    check(stack->currentIndex() == 6, "the Settings button opens its page");

    auto* themeChoice =
        settingsPage ? settingsPage->findChild<QComboBox*>("themeChoice") : nullptr;
    auto* collisionBox =
        settingsPage ? settingsPage->findChild<QComboBox*>("collisionPolicy") : nullptr;
    auto* batchBox =
        settingsPage ? settingsPage->findChild<QComboBox*>("batchFailurePolicy") : nullptr;
    auto* folderField =
        settingsPage ? settingsPage->findChild<QLineEdit*>("outputFolderEdit") : nullptr;

    check(themeChoice != nullptr && collisionBox != nullptr && batchBox != nullptr &&
              folderField != nullptr,
          "the settings page has a control for each choice");

    QSettings savedSettings("HuffmanCompressor", "HuffmanCompressor");

    if (collisionBox != nullptr) {
        collisionBox->setCurrentIndex(1);   // Keep both
        QApplication::processEvents();
        check(savedSettings.value("collisionPolicy").toInt() == 1,
              "changing a setting saves it at once");
    }
    if (batchBox != nullptr) {
        batchBox->setCurrentIndex(1);   // Stop at the first failure
        QApplication::processEvents();
        check(savedSettings.value("stopBatchOnError").toBool(),
              "the batch failure policy is remembered");
        batchBox->setCurrentIndex(0);
    }

    // The chosen folder and the Keep both policy have to change what the
    // compress page actually does, not just sit in a settings file.
    QDir().mkpath("gui_smoke/out");
    QFile::remove("gui_smoke/out/history.huf");
    QFile::remove("gui_smoke/out/history-1.huf");
    QFile::remove("gui_smoke/history.txt");
    QFile::copy(QString(HUFF_SAMPLES_DIR) + "/tiny.txt", "gui_smoke/history.txt");

    if (folderField != nullptr) {
        folderField->setText(QDir::current().absoluteFilePath("gui_smoke/out"));
        QApplication::processEvents();
    }

    clickNav(navGroup, 1);
    compressPage->selectFile("gui_smoke/history.txt");
    QApplication::processEvents();

    auto* outputField = compressPage->findChild<QLineEdit*>("compressOutputEdit");
    check(outputField != nullptr && outputField->text().contains("gui_smoke/out"),
          "a chosen output folder is where the next archive is offered");

    if (auto* go = buttonNamed(compressPage, "Compress")) {
        go->click();
    }
    QApplication::processEvents();
    check(QFile::exists("gui_smoke/out/history.huf"),
          "the .huf is written into the chosen folder");

    // The same name a second time, with Keep both set: no dialog, a number.
    if (auto* go = buttonNamed(compressPage, "Compress")) {
        go->click();
    }
    QApplication::processEvents();
    check(QFile::exists("gui_smoke/out/history-1.huf"),
          "the Keep both policy writes a numbered name instead of asking");

    if (themeChoice != nullptr) {
        themeChoice->setCurrentIndex(
            themeChoice->findData(static_cast<int>(Theme::Mode::Light)));
        QApplication::processEvents();
        check(Theme::load() == Theme::Mode::Light,
              "the theme chosen on the settings page is saved");

        auto* themeButton = window.findChild<QPushButton*>("themeButton");
        check(themeButton != nullptr && themeButton->text().contains("Switch to Dark Mode"),
              "and the window applies it straight away");

        themeChoice->setCurrentIndex(
            themeChoice->findData(static_cast<int>(savedMode)));
        QApplication::processEvents();
    }

    // Put the real settings back the way they were found.
    savedSettings.remove("outputDirectory");
    savedSettings.setValue("collisionPolicy", 0);
    savedSettings.setValue("stopBatchOnError", false);

    QDir("gui_smoke/batch").removeRecursively();
    QDir("gui_smoke/out").removeRecursively();
    QFile::remove("gui_smoke/history.txt");
    QFile::remove("gui_smoke_history.json");
    QFile::remove("gui_smoke/named_by_hand.huf");
    QFile::remove("gui_smoke/named_by_hand.txt");
    QFile::remove("gui_smoke/restored_as.huf.txt");
    QFile::remove("gui_smoke/tiny.txt");
    QFile::remove("gui_smoke/tiny.huf");
    QFile::remove("gui_smoke/archive.huf");
    QFile::remove("gui_smoke/archive_compressed.huf");
    QFile::remove("gui_smoke/phase6.txt");
    QFile::remove("gui_smoke/phase6.huf");
    QFile::remove("gui_smoke/not_an_archive.huf");
    QFile::remove("gui_smoke/onechar.txt");
    QFile::remove("gui_smoke/onechar.huf");
    QDir().rmdir("gui_smoke");

    std::printf("\n%s\n", failures == 0 ? "all window checks passed"
                                       : "WINDOW CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
