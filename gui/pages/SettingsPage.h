#pragma once

#include <QWidget>

#include "Theme.h"

class QComboBox;
class QLineEdit;

// The four choices the program remembers: which look it opens in, where a new
// .huf goes, what happens when that name is taken, and whether a queue stops at
// the first failure.
//
// Every control saves as it is changed, so there is no Save button to forget.
// The values live in QSettings under the same keys the compress and decompress
// pages read, which is why the switches actually change what happens next.
class SettingsPage : public QWidget {
    Q_OBJECT

public:
    explicit SettingsPage(QWidget* parent = nullptr);

    // Shows the mode the window is using, without treating that as a change.
    void setTheme(Theme::Mode mode);

signals:
    void themeChanged(Theme::Mode mode);

private:
    void chooseFolder();
    void load();

    QComboBox* themeBox_;
    QComboBox* collisionBox_;
    QComboBox* batchBox_;
    QLineEdit* folderEdit_;
};
