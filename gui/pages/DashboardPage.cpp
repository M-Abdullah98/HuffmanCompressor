#include "DashboardPage.h"

#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>

#include "Compressor.h"
#include "Theme.h"

namespace {

// Five is what fits without the page turning into a log file.
constexpr int kFeedLimit = 5;

QString grouped(long long value) {
    return QLocale(QLocale::English).toString(static_cast<qint64>(value));
}

// "1.47 KB" rather than "1,505": a counter reads better with a unit once the
// number gets past a few thousand.
QString bytesText(long long bytes) {
    const long long size = bytes < 0 ? -bytes : bytes;
    const QString sign = bytes < 0 ? QString("-") : QString();

    if (size >= 1024LL * 1024LL) {
        return sign + QString::number(size / (1024.0 * 1024.0), 'f', 2) + " MB";
    }
    if (size >= 1024) {
        return sign + QString::number(size / 1024.0, 'f', 2) + " KB";
    }
    return sign + grouped(size) + " B";
}

QString fileNameOf(const std::string& path) {
    return QFileInfo(QString::fromStdString(path)).fileName();
}

// One counter card: a small heading, the number, and the line that says what
// the number is counting. All three are built the same way so the row lines up.
struct KpiCard {
    QLabel* value;
    QLabel* caption;
};

KpiCard addKpiCardToVBox(QWidget* parent, QVBoxLayout* col, const QString& heading,
                         const QString& valueName, const QString& captionName,
                         const QString& value, const QString& caption, bool pinkAccent) {
    auto* card = new QFrame(parent);
    card->setObjectName("kpiAccentCard");
    if (pinkAccent) {
        card->setProperty("tone", "pink");
    }

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(2);

    auto* title = new QLabel(heading, card);
    title->setObjectName("cardTitle");

    auto* valueLabel = new QLabel(value, card);
    valueLabel->setProperty("role", "kpi");
    valueLabel->setObjectName(valueName);

    auto* captionLabel = new QLabel(caption, card);
    captionLabel->setProperty("role", "key");
    captionLabel->setObjectName(captionName);
    captionLabel->setWordWrap(true);

    layout->addWidget(title);
    layout->addWidget(valueLabel);
    layout->addWidget(captionLabel);

    col->addWidget(card, 1);
    return {valueLabel, captionLabel};
}

// A quick action is a card with one button in it and a line saying what the
// button does, so the two choices explain themselves without a manual.
QPushButton* addActionCard(QWidget* parent, QHBoxLayout* row, const QString& text,
                           const QString& hint, bool primary) {
    auto* card = new QFrame(parent);
    card->setObjectName("reportBox");

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(6);

    auto* button = new QPushButton(text, card);
    button->setCursor(Qt::PointingHandCursor);
    if (primary) {
        button->setProperty("primary", true);
    }

    auto* caption = new QLabel(hint, card);
    caption->setProperty("role", "key");
    caption->setWordWrap(true);

    layout->addWidget(button);
    layout->addWidget(caption);

    row->addWidget(card, 1);
    return button;
}

}  // namespace

// Radial tick-ring gauge inspired by industrial telemetry dashboards.
class RadialGaugeWidget : public QWidget {
public:
    explicit RadialGaugeWidget(QWidget* parent = nullptr)
        : QWidget(parent), percent_(0.0), hasData_(false) {
        setMinimumSize(170, 150);
    }

    void setValue(double percent, bool hasData) {
        percent_ = std::clamp(percent, 0.0, 100.0);
        hasData_ = hasData;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int side = std::min(width(), height()) - 14;
        if (side <= 20) return;

        const QPointF center(width() / 2.0, height() / 2.0);
        const double outerR = side / 2.0;
        const double innerR = outerR - 10.0;

        const QColor tickDim(138, 155, 184, 55);
        const QColor coral(251, 113, 133);
        const QColor cyan(56, 189, 248);

        // Draw 90 radial ticks around 270 degrees (from 135 deg to 405 deg).
        constexpr int kTicks = 90;
        constexpr double kStartDeg = 135.0;
        constexpr double kSpanDeg = 270.0;
        const int activeTicks = hasData_ ? qRound((percent_ / 100.0) * kTicks) : 0;

        for (int i = 0; i <= kTicks; ++i) {
            const double t = static_cast<double>(i) / kTicks;
            const double angleRad = qDegreesToRadians(kStartDeg + t * kSpanDeg);
            const double cosA = std::cos(angleRad);
            const double sinA = std::sin(angleRad);

            const bool active = i <= activeTicks && hasData_;
            QColor c = tickDim;
            if (active) {
                // Blend from coral-pink to cyan across the arc.
                c = QColor(
                    qRound(coral.red() * (1.0 - t) + cyan.red() * t),
                    qRound(coral.green() * (1.0 - t) + cyan.green() * t),
                    qRound(coral.blue() * (1.0 - t) + cyan.blue() * t),
                    235);
            }

            p.setPen(QPen(c, active ? 1.8 : 1.1, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(center.x() + innerR * cosA, center.y() + innerR * sinA),
                       QPointF(center.x() + outerR * cosA, center.y() + outerR * sinA));
        }

        // Bold glowing arc segment along the active portion.
        if (hasData_ && percent_ > 0.5) {
            const double arcR = outerR - 16.0;
            QRectF arcRect(center.x() - arcR, center.y() - arcR, arcR * 2.0, arcR * 2.0);
            QLinearGradient grad(arcRect.bottomLeft(), arcRect.topRight());
            grad.setColorAt(0.0, coral);
            grad.setColorAt(1.0, cyan);
            p.setPen(QPen(QBrush(grad), 6.0, Qt::SolidLine, Qt::FlatCap));
            // Qt drawArc uses 1/16th degrees counter-clockwise from 3 o'clock.
            const int start16 = qRound((360.0 - kStartDeg) * 16.0);
            const int span16 = qRound(-(percent_ / 100.0) * kSpanDeg * 16.0);
            p.drawArc(arcRect, start16, span16);
        }
    }

private:
    double percent_;
    bool hasData_;
};

// Two-column segmented horizontal-tick bar meter (Saved % vs Archive %).
class SegmentedMeterWidget : public QWidget {
public:
    explicit SegmentedMeterWidget(QWidget* parent = nullptr)
        : QWidget(parent), savedPct_(0.0), archivePct_(0.0), hasData_(false) {
        setMinimumSize(150, 115);
    }

    void setValues(double savedPct, double archivePct, bool hasData) {
        savedPct_ = std::clamp(savedPct, 0.0, 100.0);
        archivePct_ = std::clamp(archivePct, 0.0, 100.0);
        hasData_ = hasData;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int colW = std::min(46, (width() - 36) / 2);
        const int gap = 20;
        const int totalW = colW * 2 + gap;
        const int leftX = (width() - totalW) / 2;
        const int rightX = leftX + colW + gap;
        const int topY = 6;
        const int barH = height() - 34;
        if (barH <= 20 || colW <= 10) return;

        auto drawColumn = [&](int x, double pct, const QColor& accent, const QString& label) {
            constexpr int kSegments = 22;
            const double step = static_cast<double>(barH) / kSegments;
            const int filled = hasData_ ? qRound((pct / 100.0) * kSegments) : 0;

            for (int i = 0; i < kSegments; ++i) {
                const int y = topY + barH - qRound((i + 1) * step) + 2;
                const bool on = i < filled;
                QColor segColor = on ? accent : QColor(138, 155, 184, 30);
                if (on) {
                    segColor.setAlphaF(0.45 + 0.55 * (static_cast<double>(i + 1) / kSegments));
                }
                p.fillRect(QRectF(x, y, colW, std::max(1.5, step - 2.2)), segColor);
            }

            if (hasData_ && filled > 0) {
                const int capY = topY + barH - qRound(filled * step);
                p.fillRect(QRectF(x, capY, colW, 2.5), accent.lighter(120));
            }

            // Label and percentage below the bar
            p.setPen(palette().color(QPalette::PlaceholderText));
            QFont smallFont = font();
            smallFont.setPointSize(8);
            p.setFont(smallFont);
            p.drawText(QRectF(x - 6, topY + barH + 3, colW + 12, 13),
                       Qt::AlignCenter, label);

            p.setPen(palette().color(QPalette::Text));
            QFont valFont = font();
            valFont.setPointSize(10);
            valFont.setBold(true);
            p.setFont(valFont);
            p.drawText(QRectF(x - 6, topY + barH + 15, colW + 12, 15),
                       Qt::AlignCenter,
                       hasData_ ? QString::number(pct, 'f', 0) + "%" : "—");
        };

        drawColumn(leftX, savedPct_, QColor(56, 189, 248), "Saved");
        drawColumn(rightX, archivePct_, QColor(251, 113, 133), "Archive");
    }

private:
    double savedPct_;
    double archivePct_;
    bool hasData_;
};

DashboardPage::DashboardPage(QWidget* parent)
    : QWidget(parent),
      compressed_(0),
      decompressed_(0),
      originalBytes_(0),
      savedBytes_(0),
      payloadBits_(0) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(10);

    auto* title = new QLabel("Overview", this);
    title->setObjectName("pageTitle");

    auto* subtitle = new QLabel(
        "Frequent characters get short codes, so ordinary text shrinks and the "
        "file still comes back byte for byte. The counters below describe this "
        "session only.",
        this);
    subtitle->setObjectName("pageHint");
    subtitle->setWordWrap(true);

    // ---- Telemetry & Counters -----------------------------------------------
    auto* telemetryRow = new QHBoxLayout();
    telemetryRow->setSpacing(10);

    // Left card: Segmented vertical bar meter (Saved % vs Archive %)
    auto* meterCard = new QFrame(this);
    meterCard->setObjectName("reportBox");
    auto* meterLayout = new QVBoxLayout(meterCard);
    meterLayout->setContentsMargins(14, 10, 14, 10);
    meterLayout->setSpacing(4);
    auto* meterTitle = new QLabel("COMPRESSION MIX", meterCard);
    meterTitle->setObjectName("cardTitle");
    meterWidget_ = new SegmentedMeterWidget(meterCard);
    meterLayout->addWidget(meterTitle);
    meterLayout->addWidget(meterWidget_, 1);
    telemetryRow->addWidget(meterCard, 1);

    // Center card: Radial tick gauge + Average Saving KPI
    auto* gaugeCard = new QFrame(this);
    gaugeCard->setObjectName("reportBox");
    auto* gaugeLayout = new QVBoxLayout(gaugeCard);
    gaugeLayout->setContentsMargins(14, 10, 14, 10);
    gaugeLayout->setSpacing(2);
    auto* gaugeTitle = new QLabel("AVERAGE SAVING", gaugeCard);
    gaugeTitle->setObjectName("cardTitle");
    gaugeWidget_ = new RadialGaugeWidget(gaugeCard);

    ratioValue_ = new QLabel("—", gaugeWidget_);
    ratioValue_->setProperty("role", "kpi");
    ratioValue_->setObjectName("kpiRatio");
    ratioValue_->setAlignment(Qt::AlignCenter);
    auto* gaugeOverlay = new QVBoxLayout(gaugeWidget_);
    gaugeOverlay->setContentsMargins(0, 12, 0, 0);
    gaugeOverlay->addWidget(ratioValue_, 1, Qt::AlignCenter);

    ratioCaption_ = new QLabel("No runs yet", gaugeCard);
    ratioCaption_->setProperty("role", "key");
    ratioCaption_->setObjectName("kpiRatioCaption");
    ratioCaption_->setAlignment(Qt::AlignCenter);
    ratioCaption_->setWordWrap(true);

    gaugeLayout->addWidget(gaugeTitle);
    gaugeLayout->addWidget(gaugeWidget_, 1);
    gaugeLayout->addWidget(ratioCaption_);
    telemetryRow->addWidget(gaugeCard, 1);

    // Right column: Stacked neon-accent KPI cards
    auto* rightCol = new QVBoxLayout();
    rightCol->setSpacing(10);

    const KpiCard files = addKpiCardToVBox(this, rightCol, "FILES PROCESSED", "kpiFiles",
                                           "kpiFilesCaption", "0",
                                           "0 compressed · 0 restored", true);
    const KpiCard saved = addKpiCardToVBox(this, rightCol, "NET SPACE SAVED", "kpiSaved",
                                           "kpiSavedCaption", "0 B",
                                           "Nothing compressed yet", false);
    telemetryRow->addLayout(rightCol, 1);

    filesValue_ = files.value;
    filesCaption_ = files.caption;
    savedValue_ = saved.value;
    savedCaption_ = saved.caption;

    // ---- Quick actions ------------------------------------------------------
    auto* actionsTitle = new QLabel("QUICK ACTIONS", this);
    actionsTitle->setObjectName("cardTitle");

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(10);

    auto* compressButton =
        addActionCard(this, actionRow, "Compress a file",
                      "Drop a file anywhere on the window, or press Ctrl+2.", true);
    auto* decompressButton =
        addActionCard(this, actionRow, "Decompress a .huf file",
                      "Restore the original bytes from an archive this program wrote.", false);

    // ---- Last run and its pipeline -----------------------------------------
    auto* runCard = new QFrame(this);
    runCard->setObjectName("reportBox");
    auto* runLayout = new QVBoxLayout(runCard);
    runLayout->setContentsMargins(16, 12, 16, 14);
    runLayout->setSpacing(6);

    auto* runTitle = new QLabel("LAST RUN", runCard);
    runTitle->setObjectName("cardTitle");

    summaryLabel_ = new QLabel("Nothing has been compressed yet in this session.", runCard);
    summaryLabel_->setWordWrap(true);
    summaryLabel_->setObjectName("dashboardSummary");
    summaryLabel_->setProperty("role", "value");

    auto* pipelineTitle = new QLabel("PIPELINE", runCard);
    pipelineTitle->setObjectName("cardTitle");

    pipelineLabel_ = new QLabel(
        "The steps appear here after the first compression: count the characters, "
        "merge them in the heap, read the codes off the tree, then write the bytes.",
        runCard);
    pipelineLabel_->setObjectName("pipelineLabel");
    pipelineLabel_->setProperty("role", "key");
    pipelineLabel_->setWordWrap(true);

    runLayout->addWidget(runTitle);
    runLayout->addWidget(summaryLabel_);
    runLayout->addWidget(pipelineTitle);
    runLayout->addWidget(pipelineLabel_);

    // ---- Recent activity ----------------------------------------------------
    auto* feedCard = new QFrame(this);
    feedCard->setObjectName("reportBox");
    auto* feedCardLayout = new QVBoxLayout(feedCard);
    feedCardLayout->setContentsMargins(16, 12, 16, 14);
    feedCardLayout->setSpacing(6);

    auto* feedTitle = new QLabel("RECENT ACTIVITY", feedCard);
    feedTitle->setObjectName("cardTitle");

    feedEmptyLabel_ = new QLabel(
        "No runs yet. Compress a file and it will appear here.", feedCard);
    feedEmptyLabel_->setObjectName("feedEmpty");
    feedEmptyLabel_->setProperty("role", "key");

    feedLayout_ = new QVBoxLayout();
    feedLayout_->setContentsMargins(0, 0, 0, 0);
    feedLayout_->setSpacing(4);

    feedCardLayout->addWidget(feedTitle);
    feedCardLayout->addWidget(feedEmptyLabel_);
    feedCardLayout->addLayout(feedLayout_);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addLayout(telemetryRow);
    layout->addWidget(actionsTitle);
    layout->addLayout(actionRow);
    layout->addWidget(runCard);
    layout->addWidget(feedCard);
    layout->addStretch(1);

    connect(compressButton, &QPushButton::clicked, this, &DashboardPage::openCompress);
    connect(decompressButton, &QPushButton::clicked, this, &DashboardPage::openDecompress);
}

void DashboardPage::setSummary(const QString& text, Theme::Tone tone) {
    Theme::setTone(summaryLabel_, tone);
    summaryLabel_->setText(text);
}

void DashboardPage::recordCompression(const CompressResult& result) {
    const QString name = fileNameOf(result.inputPath);

    if (!result.ok) {
        activity_.prepend({name, "Compress", "Failed", Theme::Tone::Error});
        while (activity_.size() > kFeedLimit) {
            activity_.removeLast();
        }
        rebuildFeed();
        return;
    }

    ++compressed_;
    originalBytes_ += result.originalBytes;
    savedBytes_ += result.savedBytes();
    payloadBits_ += result.payloadBits;

    // The four steps a reader can follow, with the real numbers from this run.
    const int symbols = result.distinctCount;
    int depth = 0;
    for (int c = 0; c < kCharCount; ++c) {
        depth = std::max(depth, static_cast<int>(result.codes[c].size()));
    }

    pipelineLabel_->setText(
        QString("Frequency scan: %1 symbols   →   Min-heap: %2 merges   →   "
                "Tree: %3 nodes, depth %4   →   Output: %5 header + %6 payload bytes")
            .arg(symbols)
            .arg(symbols > 0 ? symbols - 1 : 0)
            .arg(symbols > 0 ? 2 * symbols - 1 : 0)
            .arg(depth)
            .arg(grouped(result.headerBytes))
            .arg(grouped(result.payloadBytes)));

    const double percent = result.percentSaved();
    const bool grew = result.savedBytes() < 0;

    activity_.prepend({name, "Compress",
                       grew ? QString("%1% larger").arg(QString::number(-percent, 'f', 1))
                            : QString("%1% saved").arg(QString::number(percent, 'f', 1)),
                       grew ? Theme::Tone::Warn : Theme::Tone::Good});
    while (activity_.size() > kFeedLimit) {
        activity_.removeLast();
    }

    updateKpis();
    rebuildFeed();
}

void DashboardPage::recordDecompression(const DecompressResult& result) {
    const QString name = fileNameOf(result.inputPath);

    if (!result.ok) {
        activity_.prepend({name, "Decompress", "Failed", Theme::Tone::Error});
        while (activity_.size() > kFeedLimit) {
            activity_.removeLast();
        }
        rebuildFeed();
        return;
    }

    ++decompressed_;

    // A restore runs the same structure backwards. Leaving the previous
    // compression's numbers up here would describe a different file than the
    // line above it, so the strip shows the decode walk instead.
    pipelineLabel_->setText(
        QString("Header: %1 bytes, %2 frequency pairs   →   Rebuild: %3 nodes   →   "
                "Decode: %4 payload bytes   →   Output: %5 characters written")
            .arg(grouped(result.headerBytes))
            .arg(result.distinctCount)
            .arg(result.distinctCount > 0 ? 2 * result.distinctCount - 1 : 0)
            .arg(grouped(result.payloadBytes))
            .arg(grouped(result.writtenBytes)));

    activity_.prepend({name, "Decompress", bytesText(result.writtenBytes) + " restored",
                       Theme::Tone::Good});
    while (activity_.size() > kFeedLimit) {
        activity_.removeLast();
    }

    updateKpis();
    rebuildFeed();
}

void DashboardPage::updateKpis() {
    filesValue_->setText(QString::number(compressed_ + decompressed_));
    filesCaption_->setText(QString("%1 compressed · %2 restored")
                               .arg(compressed_)
                               .arg(decompressed_));

    savedValue_->setText(bytesText(savedBytes_));
    if (compressed_ == 0) {
        savedCaption_->setText("Nothing compressed yet");
    } else {
        savedCaption_->setText(QString("Across %1 archive%2")
                                   .arg(compressed_)
                                   .arg(compressed_ == 1 ? "" : "s"));
    }

    if (originalBytes_ == 0) {
        ratioValue_->setText("—");
        ratioCaption_->setText("No runs yet");
        gaugeWidget_->setValue(0.0, false);
        meterWidget_->setValues(0.0, 0.0, false);
        return;
    }

    const double percent = 100.0 * static_cast<double>(savedBytes_) /
                           static_cast<double>(originalBytes_);
    ratioValue_->setText(QString::number(percent, 'f', 1) + "%");
    gaugeWidget_->setValue(percent, true);
    meterWidget_->setValues(std::max(0.0, percent), std::max(0.0, 100.0 - percent), true);

    // The code rate next to the 8 bits a raw byte costs is the honest measure
    // of whether the tree did its job.
    const double bitsPerByte = static_cast<double>(payloadBits_) /
                               static_cast<double>(originalBytes_);
    ratioCaption_->setText(QString("%1 vs 8.00 bits per byte")
                               .arg(QString::number(bitsPerByte, 'f', 2)));
}

void DashboardPage::rebuildFeed() {
    // The rows are thrown away and rebuilt: five rows is nothing to recreate
    // and it keeps the newest-first order obvious.
    while (QLayoutItem* item = feedLayout_->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    feedEmptyLabel_->setVisible(activity_.isEmpty());

    for (const Activity& entry : activity_) {
        auto* row = new QFrame(this);
        row->setObjectName("feedRow");

        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(12, 6, 12, 6);
        rowLayout->setSpacing(8);

        auto* name = new QLabel(entry.fileName, row);
        name->setProperty("role", "value");

        auto* operation = new QLabel(entry.operation, row);
        operation->setObjectName("mutedLabel");

        auto* metric = new QLabel(entry.metric, row);
        Theme::setTone(metric, entry.tone);

        rowLayout->addWidget(name, 1);
        rowLayout->addWidget(operation);
        rowLayout->addWidget(metric);

        feedLayout_->addWidget(row);
    }
}
