#include "MainWindow.h"

#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMimeData>
#include <QPushButton>
#include <QResizeEvent>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include "Logo.h"
#include "Sidebar.h"
#include "pages/ArchiveInspectorPage.h"
#include "pages/CodeExplorerPage.h"
#include "pages/CompressPage.h"
#include "pages/DashboardPage.h"
#include "pages/DecompressPage.h"
#include "pages/HistoryPage.h"
#include "pages/SettingsPage.h"

// The sample files ship with the sources, so the build points the window at
// them the same way the tests are pointed at them.
#ifndef HUFF_SAMPLES_DIR
#define HUFF_SAMPLES_DIR "samples"
#endif

namespace {

enum Page {
    OverviewIndex = 0,
    CompressIndex = 1,
    DecompressIndex = 2,
    InspectorIndex = 3,
    ExplorerIndex = 4,
    HistoryIndex = 5,
    SettingsIndex = 6,
};

const char* const kOrganisation = "HuffmanCompressor";
const char* const kApplication = "HuffmanCompressor";
const char* const kCollapsedKey = "sidebarCollapsed";

QString grouped(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

// "11 B" or "1.47 KB": the chip stays short whichever way the run went.
QString sizeText(long long bytes) {
    if (bytes >= 1024) {
        return QString("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 2));
    }
    return QString("%1 B").arg(grouped(bytes));
}

bool isArchive(const QString& path) {
    return QFileInfo(path).suffix().compare("huf", Qt::CaseInsensitive) == 0;
}

// Only real files on this computer. A URL from a browser is not something the
// compressor can open, and a folder is not a file.
QStringList localFiles(const QMimeData* mime) {
    QStringList files;
    if (mime == nullptr || !mime->hasUrls()) {
        return files;
    }
    for (const QUrl& url : mime->urls()) {
        const QString path = url.toLocalFile();
        if (!path.isEmpty() && QFileInfo(path).isFile()) {
            files.append(path);
        }
    }
    return files;
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), mode_(Theme::load()) {
    setWindowTitle("Huffman Compressor");
    setWindowIcon(Logo::icon());
    setAcceptDrops(true);
    resize(1060, 740);
    setMinimumSize(880, 600);

    auto* root = new QWidget(this);
    root->setObjectName("rootArea");
    auto* rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ---- Sidebar ------------------------------------------------------------
    sidebar_ = new Sidebar(root);
    sidebar_->addItem("\u25a6", "Overview", "Overview (Ctrl+1)");
    sidebar_->addItem("\u21e9", "Compress", "Compress (Ctrl+2)");
    sidebar_->addItem("\u21e7", "Decompress", "Decompress (Ctrl+3)");
    sidebar_->addItem("\u2315", "Inspector", "Archive inspector (Ctrl+4)");
    sidebar_->addItem("\u22c8", "Code explorer", "Code explorer (Ctrl+5)");
    sidebar_->addItem("\u21ba", "History", "History (Ctrl+6)");
    sidebar_->addItem("\u2699", "Settings", "Settings (Ctrl+7)");

    // The five samples the lab is marked on, one menu entry each.
    const QString samplesDir = QStringLiteral(HUFF_SAMPLES_DIR);
    sidebar_->setSamples({{"story.txt", samplesDir + "/story.txt"},
                          {"repeat.txt", samplesDir + "/repeat.txt"},
                          {"urdu.txt", samplesDir + "/urdu.txt"},
                          {"random.bin", samplesDir + "/random.bin"},
                          {"csv.huf", samplesDir + "/csv.huf"}});

    // ---- Pages --------------------------------------------------------------
    workspace_ = new QWidget(root);
    workspace_->setObjectName("workspace");
    auto* workspaceLayout = new QVBoxLayout(workspace_);
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(0);

    dashboardPage_ = new DashboardPage(workspace_);
    compressPage_ = new CompressPage(workspace_);
    decompressPage_ = new DecompressPage(workspace_);
    inspectorPage_ = new ArchiveInspectorPage(workspace_);
    explorerPage_ = new CodeExplorerPage(workspace_);
    historyPage_ = new HistoryPage(workspace_);
    settingsPage_ = new SettingsPage(workspace_);

    stack_ = new QStackedWidget(workspace_);
    stack_->setObjectName("stack");
    stack_->addWidget(dashboardPage_);   // 0
    stack_->addWidget(compressPage_);    // 1
    stack_->addWidget(decompressPage_);  // 2
    stack_->addWidget(inspectorPage_);   // 3
    stack_->addWidget(explorerPage_);    // 4
    stack_->addWidget(historyPage_);     // 5
    stack_->addWidget(settingsPage_);    // 6
    workspaceLayout->addWidget(stack_, 1);

    // The whole-window drop target draws this over the page while a file is
    // held above it. It never takes the mouse itself, so the drag keeps going.
    overlay_ = new QLabel(workspace_);
    overlay_->setObjectName("dropOverlay");
    overlay_->setAlignment(Qt::AlignCenter);
    overlay_->setAttribute(Qt::WA_TransparentForMouseEvents);
    overlay_->hide();

    rootLayout->addWidget(sidebar_);
    rootLayout->addWidget(workspace_, 1);
    setCentralWidget(root);

    // ---- Status strip -------------------------------------------------------
    statusChip_ = new QLabel("READY", this);
    statusChip_->setObjectName("statusChip");
    detailLabel_ = new QLabel("Nothing compressed yet.", this);
    detailLabel_->setObjectName("detailLabel");
    metricChip_ = new QLabel("0 B", this);
    metricChip_->setObjectName("metricChip");

    // Two shortcuts that only mean something once a run has finished, so they
    // wait in the strip greyed out until the first archive is written.
    inspectButton_ = new QPushButton(QStringLiteral("Inspect code table \u2192"), this);
    inspectButton_->setObjectName("statusInspectButton");
    inspectButton_->setCursor(Qt::PointingHandCursor);
    inspectButton_->setToolTip("Show the code table for the last run");
    inspectButton_->setEnabled(false);

    openFolderButton_ = new QPushButton("Open output folder", this);
    openFolderButton_->setObjectName("statusFolderButton");
    openFolderButton_->setCursor(Qt::PointingHandCursor);
    openFolderButton_->setToolTip("Open the folder that holds the last written file");
    openFolderButton_->setEnabled(false);

    statusBar()->addWidget(statusChip_);
    statusBar()->addWidget(detailLabel_, 1);
    statusBar()->addPermanentWidget(inspectButton_);
    statusBar()->addPermanentWidget(openFolderButton_);
    statusBar()->addPermanentWidget(metricChip_);
    statusBar()->setSizeGripEnabled(false);

    // ---- Wiring -------------------------------------------------------------
    connect(sidebar_, &Sidebar::navigation, this, &MainWindow::showPage);
    connect(sidebar_, &Sidebar::sampleRequested, this, &MainWindow::onSampleRequested);
    connect(sidebar_, &Sidebar::themeRequested, this, &MainWindow::toggleTheme);
    connect(sidebar_, &Sidebar::collapseToggled, this, [this](bool collapsed) {
        QSettings settings(kOrganisation, kApplication);
        settings.setValue(kCollapsedKey, collapsed);
        resizeOverlay();
    });

    connect(dashboardPage_, &DashboardPage::openCompress, this,
            [this] { goTo(CompressIndex); });
    connect(dashboardPage_, &DashboardPage::openDecompress, this,
            [this] { goTo(DecompressIndex); });

    connect(compressPage_, &CompressPage::compressed, this, &MainWindow::onCompressed);
    connect(decompressPage_, &DecompressPage::decompressed, this,
            &MainWindow::onDecompressed);

    // The strip's shortcuts are navigations, not runs.
    connect(inspectButton_, &QPushButton::clicked, this,
            [this] { goTo(ExplorerIndex); });
    connect(openFolderButton_, &QPushButton::clicked, this,
            &MainWindow::openOutputFolder);

    // Inspecting is a look, not a run: the page hands a validated archive
    // straight to the decompress page when the user asks for the bytes back.
    connect(inspectorPage_, &ArchiveInspectorPage::openDecompress, this,
            [this](const QString& path) {
                goTo(DecompressIndex);
                decompressPage_->selectFile(path);
            });

    // The log outlives the session, so every run is written there as well as
    // onto the dashboard. Its own button comes back through the inspector.
    connect(historyPage_, &HistoryPage::inspectArchive, this,
            [this](const QString& path) {
                goTo(InspectorIndex);
                inspectorPage_->inspectFile(path);
            });

    connect(settingsPage_, &SettingsPage::themeChanged, this,
            [this](Theme::Mode mode) {
                mode_ = mode;
                Theme::apply(mode_);
                updateThemeButton();
            });

    // One shortcut per screen, in sidebar order.
    for (int slot = 1; slot <= 7; ++slot) {
        auto* shortcut = new QShortcut(QKeySequence(QString("Ctrl+%1").arg(slot)), this);
        connect(shortcut, &QShortcut::activated, this, [this, slot] { goTo(slot - 1); });
    }
    auto* themeShortcut = new QShortcut(QKeySequence("Ctrl+T"), this);
    connect(themeShortcut, &QShortcut::activated, this, &MainWindow::toggleTheme);

    QSettings settings(kOrganisation, kApplication);
    sidebar_->setCollapsed(settings.value(kCollapsedKey, false).toBool());

    goTo(OverviewIndex);

    // Apply the saved mode without flipping it, and label the button to match.
    Theme::apply(mode_);
    updateThemeButton();
}

void MainWindow::goTo(int index) {
    if (index < 0) {
        return;
    }
    if (index >= stack_->count()) {
        setStatus("NOT FOUND", "There is no screen at that number.", QString(), QString());
        return;
    }
    sidebar_->setActive(index);
    showPage(index);
}

void MainWindow::showPage(int index) {
    if (index < 0 || index >= stack_->count()) {
        return;
    }
    stack_->setCurrentIndex(index);
    // The strip is the last operation, not the current page: switching pages
    // must not wipe the numbers someone came back to read.
}

void MainWindow::setStatus(const QString& chip, const QString& detail, const QString& metric,
                           const QString& state) {
    statusChip_->setText(chip);
    detailLabel_->setText(detail);
    metricChip_->setText(metric);
    metricChip_->setProperty("state", state);
    metricChip_->style()->unpolish(metricChip_);
    metricChip_->style()->polish(metricChip_);
}

void MainWindow::toggleTheme() {
    mode_ = (mode_ == Theme::Mode::Dark) ? Theme::Mode::Light : Theme::Mode::Dark;
    Theme::apply(mode_);
    Theme::save(mode_);
    updateThemeButton();
    // The settings page holds the same choice, so it must show the new one
    // without treating the update as a fresh change.
    settingsPage_->setTheme(mode_);
}

void MainWindow::updateThemeButton() {
    const bool dark = mode_ == Theme::Mode::Dark;
    sidebar_->setThemeText(dark ? "Switch to Light Mode" : "Switch to Dark Mode",
                           dark ? "Switch to the light palette (Ctrl+T)"
                                : "Switch to the dark palette (Ctrl+T)");
}

// ---- Dropping files anywhere on the window ---------------------------------

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    const QStringList files = localFiles(event->mimeData());
    if (files.isEmpty()) {
        return;
    }
    event->acceptProposedAction();
    showOverlay(files);
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent* event) {
    QMainWindow::dragLeaveEvent(event);
    overlay_->hide();
}

void MainWindow::dropEvent(QDropEvent* event) {
    overlay_->hide();

    const QStringList files = localFiles(event->mimeData());
    if (files.isEmpty()) {
        setStatus("IGNORED",
                  "That was not a file on this computer. Drop a file from a folder.",
                  QString(), QString("error"));
        return;
    }

    event->acceptProposedAction();
    routeDrop(files);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    resizeOverlay();
}

void MainWindow::showOverlay(const QStringList& files) {
    if (files.size() > 1) {
        overlay_->setText(QString("Drop to compress %1 files").arg(files.size()));
    } else if (isArchive(files.first())) {
        overlay_->setText("Drop to decompress this archive");
    } else {
        overlay_->setText("Drop to compress this file");
    }

    resizeOverlay();
    overlay_->raise();
    overlay_->show();
}

void MainWindow::resizeOverlay() {
    overlay_->setGeometry(workspace_->rect());
}

void MainWindow::routeDrop(const QStringList& files) {
    // Several files at once are a queue, not a choice: the whole set goes to
    // the compress page and waits there for one button press (F-08).
    if (files.size() > 1) {
        goTo(CompressIndex);
        compressPage_->addToQueue(files);

        // The queue decides, not the drop: duplicates are dropped and files
        // that vanished are skipped, so the strip reports what actually waits.
        const int queued = compressPage_->queueCount();
        const QString plural = queued == 1 ? "" : "s";
        setStatus("QUEUED",
                  QString("%1 file%2 in the batch queue. Press Compress queue when ready.")
                      .arg(queued)
                      .arg(plural),
                  QString("%1 file%2").arg(queued).arg(plural), QString());
        return;
    }

    const QString first = files.first();

    if (isArchive(first)) {
        goTo(DecompressIndex);
        decompressPage_->selectFile(first);
    } else if (compressPage_->hasQueue()) {
        // A queue is already on screen, so a single file joins it instead of
        // wiping it out.
        goTo(CompressIndex);
        compressPage_->addToQueue({first});
    } else {
        goTo(CompressIndex);
        compressPage_->selectFile(first);
    }
}

// ---- The quick samples ------------------------------------------------------

void MainWindow::onSampleRequested(const QString& path) {
    const QFileInfo info(path);
    if (!info.isFile()) {
        setStatus("MISSING",
                  QString("The sample %1 is not in the samples folder.").arg(info.fileName()),
                  QString(), QString("error"));
        return;
    }

    // An archive goes where it can be read back, anything else where it can be
    // compressed: the same rule the window's drop target follows.
    if (isArchive(path)) {
        goTo(DecompressIndex);
        decompressPage_->selectFile(path);
        setStatus("SAMPLE",
                  QString("%1 is loaded. Press Decompress to restore it.").arg(info.fileName()),
                  QString(), QString());
    } else {
        goTo(CompressIndex);
        compressPage_->selectFile(path);
        setStatus("SAMPLE",
                  QString("%1 is loaded. Press Compress to run it.").arg(info.fileName()),
                  QString(), QString());
    }
}

void MainWindow::openOutputFolder() {
    if (lastOutputPath_.isEmpty()) {
        return;
    }
    const QString folder = QFileInfo(lastOutputPath_).absolutePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder))) {
        setStatus("NO FOLDER", QString("Could not open %1.").arg(folder), QString(),
                  QString("error"));
    }
}

// ---- The last run, in the status strip -------------------------------------

void MainWindow::onCompressed() {
    const CompressResult& result = compressPage_->lastResult();

    // On failure the code table keeps the last good codes. Refilling it from a
    // failed run would replace them with nothing and claim the file was empty.
    if (!result.ok) {
        dashboardPage_->recordCompression(result);
        historyPage_->record("Compress", QString::fromStdString(result.inputPath),
                             QString::fromStdString(result.outputPath), false,
                             QString::fromStdString(result.error));
        dashboardPage_->setSummary(QString::fromStdString(result.error),
                                   Theme::Tone::Error);
        setStatus("FAILED", QString::fromStdString(result.error), "NO OUTPUT",
                  QString("error"));
        return;
    }

    explorerPage_->showCodes(result);

    // There is a file on disk now, so the strip's shortcuts can reach it.
    lastOutputPath_ = QString::fromStdString(result.outputPath);
    inspectButton_->setEnabled(true);
    openFolderButton_->setEnabled(true);

    const bool grew = result.savedBytes() < 0;
    const double percent = result.percentSaved();

    historyPage_->record(
        "Compress", QString::fromStdString(result.inputPath),
        QString::fromStdString(result.outputPath), true,
        QString("%1 → %2 bytes, %3% saved")
            .arg(grouped(result.originalBytes))
            .arg(grouped(result.totalBytes))
            .arg(QString::number(percent, 'f', 1)));

    dashboardPage_->recordCompression(result);

    dashboardPage_->setSummary(
        QString("Compressed %1 → %2 bytes (%3% saved).")
            .arg(grouped(result.originalBytes))
            .arg(grouped(result.totalBytes))
            .arg(QString::number(percent, 'f', 1)),
        grew ? Theme::Tone::Warn : Theme::Tone::Good);

    // Compression reports a percentage, decompression reports bytes: they are
    // different units and get different chips rather than one ambiguous label.
    setStatus(grew ? "GREW" : "DONE",
              QString("%1 → %2 bytes, %3-byte header")
                  .arg(grouped(result.originalBytes))
                  .arg(grouped(result.totalBytes))
                  .arg(grouped(result.headerBytes)),
              grew ? QString("%1% larger").arg(QString::number(-percent, 'f', 1))
                   : QString("%1% saved").arg(QString::number(percent, 'f', 1)),
              grew ? QString("bad") : QString("good"));
}

void MainWindow::onDecompressed() {
    const DecompressResult& result = decompressPage_->lastResult();

    if (!result.ok) {
        dashboardPage_->recordDecompression(result);
        historyPage_->record("Decompress", QString::fromStdString(result.inputPath),
                             QString::fromStdString(result.outputPath), false,
                             QString::fromStdString(result.error));
        dashboardPage_->setSummary(QString::fromStdString(result.error),
                                   Theme::Tone::Error);
        setStatus("FAILED", QString::fromStdString(result.error), "NO OUTPUT",
                  QString("error"));
        return;
    }

    dashboardPage_->recordDecompression(result);
    historyPage_->record("Decompress", QString::fromStdString(result.inputPath),
                         QString::fromStdString(result.outputPath), true,
                         sizeText(result.writtenBytes) + " restored");

    dashboardPage_->setSummary(
        QString("Restored %1 bytes from %2.")
            .arg(grouped(result.writtenBytes))
            .arg(QString::fromStdString(result.inputPath)),
        Theme::Tone::Good);

    setStatus("RESTORED",
              QString("%1 bytes back from a %2-byte header and %3 bytes of bits")
                  .arg(grouped(result.writtenBytes))
                  .arg(grouped(result.headerBytes))
                  .arg(grouped(result.payloadBytes)),
              QString("%1 restored").arg(sizeText(result.writtenBytes)),
              QString("good"));
}
