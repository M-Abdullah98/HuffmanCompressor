#include "SettingsPage.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "AppSettings.h"

namespace {

QLabel* makeKey(QWidget* parent, const QString& text) {
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "key");
    return label;
}

// One card with a heading and the grid its rows go into, so the page reads as
// three short sections rather than one long form.
struct Card {
    QFrame* frame;
    QGridLayout* grid;
};

Card makeCard(QWidget* parent, const QString& heading) {
    auto* card = new QFrame(parent);
    card->setObjectName("reportBox");

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(8);

    auto* title = new QLabel(heading, card);
    title->setObjectName("cardTitle");
    layout->addWidget(title);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(1, 1);
    layout->addLayout(grid);

    return {card, grid};
}

}  // namespace

SettingsPage::SettingsPage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Settings", this);
    title->setObjectName("pageTitle");

    auto* hint = new QLabel(
        "These choices are remembered the next time the program starts. Every "
        "change is saved as soon as you make it.",
        this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);

    // ---- Appearance ---------------------------------------------------------
    const Card look = makeCard(this, "APPEARANCE");

    themeBox_ = new QComboBox(look.frame);
    themeBox_->setObjectName("themeChoice");
    themeBox_->addItem("Dark", static_cast<int>(Theme::Mode::Dark));
    themeBox_->addItem("Light", static_cast<int>(Theme::Mode::Light));

    look.grid->addWidget(makeKey(look.frame, "Theme"), 0, 0);
    look.grid->addWidget(themeBox_, 0, 1);

    // ---- Files --------------------------------------------------------------
    const Card file = makeCard(this, "OUTPUT FILES");

    folderEdit_ = new QLineEdit(file.frame);
    folderEdit_->setObjectName("outputFolderEdit");
    folderEdit_->setPlaceholderText("Same folder as the original");

    auto* folderButton = new QPushButton("Browse...", file.frame);
    folderButton->setObjectName("outputFolderButton");
    folderButton->setCursor(Qt::PointingHandCursor);

    auto* folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);
    folderRow->addWidget(folderEdit_, 1);
    folderRow->addWidget(folderButton);

    collisionBox_ = new QComboBox(file.frame);
    collisionBox_->setObjectName("collisionPolicy");
    collisionBox_->addItem("Ask before overwriting");
    collisionBox_->addItem("Keep both (add a number)");
    collisionBox_->addItem("Overwrite without asking");

    file.grid->addWidget(makeKey(file.frame, "New .huf files go to"), 0, 0);
    file.grid->addLayout(folderRow, 0, 1);
    file.grid->addWidget(makeKey(file.frame, "If that name is taken"), 1, 0);
    file.grid->addWidget(collisionBox_, 1, 1);

    auto* folderNote = new QLabel(
        "Leave the folder empty to keep each .huf beside the file it came from.",
        file.frame);
    folderNote->setProperty("role", "key");
    folderNote->setWordWrap(true);
    file.grid->addWidget(folderNote, 2, 1);

    // ---- Batch queue --------------------------------------------------------
    const Card batch = makeCard(this, "BATCH QUEUE");

    batchBox_ = new QComboBox(batch.frame);
    batchBox_->setObjectName("batchFailurePolicy");
    batchBox_->addItem("Continue with the remaining files");
    batchBox_->addItem("Stop the queue at the first failure");

    batch.grid->addWidget(makeKey(batch.frame, "When a file fails"), 0, 0);
    batch.grid->addWidget(batchBox_, 0, 1);

    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addWidget(look.frame);
    layout->addWidget(file.frame);
    layout->addWidget(batch.frame);
    layout->addStretch(1);

    load();

    connect(themeBox_, &QComboBox::currentIndexChanged, this, [this](int index) {
        const auto mode = static_cast<Theme::Mode>(themeBox_->itemData(index).toInt());
        Theme::save(mode);
        emit themeChanged(mode);
    });
    connect(collisionBox_, &QComboBox::currentIndexChanged, this, [](int index) {
        AppSettings::setCollisionPolicy(static_cast<AppSettings::Collision>(index));
    });
    connect(batchBox_, &QComboBox::currentIndexChanged, this, [](int index) {
        AppSettings::setStopBatchOnError(index == 1);
    });
    connect(folderEdit_, &QLineEdit::textChanged, this, [](const QString& text) {
        const QString typed = text.trimmed();
        AppSettings::setOutputDirectory(typed.isEmpty() ? QString()
                                                        : QDir::cleanPath(typed));
    });
    connect(folderButton, &QPushButton::clicked, this, &SettingsPage::chooseFolder);
}

void SettingsPage::load() {
    collisionBox_->setCurrentIndex(static_cast<int>(AppSettings::collisionPolicy()));
    batchBox_->setCurrentIndex(AppSettings::stopBatchOnError() ? 1 : 0);
    folderEdit_->setText(AppSettings::outputDirectory());
    setTheme(Theme::load());
}

void SettingsPage::setTheme(Theme::Mode mode) {
    const QSignalBlocker blocker(themeBox_);
    themeBox_->setCurrentIndex(themeBox_->findData(static_cast<int>(mode)));
}

void SettingsPage::chooseFolder() {
    const QString folder = QFileDialog::getExistingDirectory(
        this, "Choose where new .huf files go", folderEdit_->text());
    if (!folder.isEmpty()) {
        folderEdit_->setText(folder);
    }
}
