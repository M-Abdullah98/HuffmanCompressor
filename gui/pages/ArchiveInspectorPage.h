#pragma once

#include <QString>
#include <QWidget>

#include "Theme.h"

class QLabel;
class QPushButton;
class QTableWidget;

// A read-only look inside a .huf file: what the header says, how much of the
// file is overhead, how many symbols it holds, and how close the tree came to
// the theoretical limit for that distribution.
//
// Nothing is extracted here. The page reads the header, rebuilds the tree from
// the frequency pairs, and shows the numbers. The archive on disk is not
// touched.
class ArchiveInspectorPage : public QWidget {
    Q_OBJECT

public:
    explicit ArchiveInspectorPage(QWidget* parent = nullptr);

    // Reads one archive and fills the page. A file that is not a valid archive
    // says why in red instead of showing half-read numbers.
    void inspectFile(const QString& path);

signals:
    // The user asked to restore this archive, so the window can open the
    // decompress page with the file already chosen.
    void openDecompress(const QString& path);

private:
    void browse();
    void clearFields();
    void showMessage(const QString& text, Theme::Tone tone = Theme::Tone::None);

    QLabel* fileLabel_;
    QLabel* messageLabel_;
    QPushButton* browseButton_;
    QPushButton* decompressButton_;

    QLabel* signatureValue_;
    QLabel* formatValue_;
    QLabel* originalValue_;
    QLabel* archiveValue_;
    QLabel* headerValue_;
    QLabel* payloadValue_;
    QLabel* symbolsValue_;
    QLabel* entropyValue_;
    QLabel* rateValue_;

    QTableWidget* table_;

    QString path_;
    bool valid_;
};
