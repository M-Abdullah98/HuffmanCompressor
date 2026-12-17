#pragma once

#include <QString>
#include <QWidget>

#include "Compressor.h"
#include "Theme.h"

class DropZone;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;

// The decompress page: pick a .huf file this program wrote, and get the
// original bytes back. The card under the buttons says what came out of the
// header and how much of the file was packed bits.
//
// The output name is a field, not a guess: it starts at "same name, .txt" and
// can be changed by typing or with Save as...
class DecompressPage : public QWidget {
    Q_OBJECT

public:
    explicit DecompressPage(QWidget* parent = nullptr);

    const DecompressResult& lastResult() const { return last_; }

    void selectFile(const QString& path);

signals:
    void decompressed();

private:
    void browse();
    void browseOutput();
    void run();
    void showMessage(const QString& text, Theme::Tone tone = Theme::Tone::None);

    DropZone* dropLabel_;
    QLabel* fileLabel_;
    QLabel* messageLabel_;
    QPushButton* browseButton_;
    QPushButton* decompressButton_;
    QLineEdit* outputEdit_;
    QPushButton* saveAsButton_;
    QFrame* reportBox_;
    QLabel* outputValue_;
    QLabel* headerValue_;
    QLabel* payloadValue_;
    QLabel* writtenValue_;

    QString path_;
    DecompressResult last_;
};
