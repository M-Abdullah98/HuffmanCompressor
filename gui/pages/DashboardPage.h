#pragma once

#include <QList>
#include <QString>
#include <QWidget>

#include "Theme.h"

class QLabel;
class QVBoxLayout;
class RadialGaugeWidget;
class SegmentedMeterWidget;

struct CompressResult;
struct DecompressResult;

// The overview.
//
// Three counters across the top (how many files, how much space, how well the
// codes did), the two things a visitor came here to do underneath, then what
// the algorithm actually did on the last file and the last few runs.
//
// The page never reads a file. The window tells it what happened after every
// run and the page keeps its own counters for the life of the window, which is
// exactly the stretch of time it claims to be describing.
class DashboardPage : public QWidget {
    Q_OBJECT

public:
    explicit DashboardPage(QWidget* parent = nullptr);

    void setSummary(const QString& text, Theme::Tone tone);

    // Called by the window after every run, successful or not. A failure shows
    // up in the feed but is left out of the counters.
    void recordCompression(const CompressResult& result);
    void recordDecompression(const DecompressResult& result);

signals:
    void openCompress();
    void openDecompress();

private:
    struct Activity {
        QString fileName;
        QString operation;
        QString metric;
        Theme::Tone tone;
    };

    void updateKpis();
    void rebuildFeed();

    QLabel* summaryLabel_;
    QLabel* filesValue_;
    QLabel* filesCaption_;
    QLabel* savedValue_;
    QLabel* savedCaption_;
    QLabel* ratioValue_;
    QLabel* ratioCaption_;
    RadialGaugeWidget* gaugeWidget_;
    SegmentedMeterWidget* meterWidget_;
    QLabel* pipelineLabel_;
    QVBoxLayout* feedLayout_;
    QLabel* feedEmptyLabel_;

    int compressed_;
    int decompressed_;
    long long originalBytes_;
    long long savedBytes_;
    long long payloadBits_;
    QList<Activity> activity_;
};
