#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

// Every run the window has made, newest first, kept in a small JSON file in the
// application's data folder so the list survives a restart.
//
// This is a log, not a control panel: it can search, filter, open the folder a
// file went to, and hand an archive to the inspector. Clearing it asks first,
// because the list is the only record of what was written where.
class HistoryPage : public QWidget {
    Q_OBJECT

public:
    explicit HistoryPage(QWidget* parent = nullptr);

    // Called by the window after every run, successful or not. detail is the
    // short line the table shows in its Result column.
    void record(const QString& operation, const QString& source, const QString& output,
                bool ok, const QString& detail);

signals:
    // The user picked an archive and asked to look inside it.
    void inspectArchive(const QString& path);

private:
    struct Entry {
        QDateTime time;
        QString operation;
        QString sourcePath;
        QString outputPath;
        bool ok;
        QString detail;
    };

    void load();
    void save() const;
    void rebuild();
    void updateButtons();
    void clearHistory();
    void openOutputFolder();
    void inspectSelected();

    // The entry the buttons act on: the selected one, or the newest on screen.
    const Entry* targetEntry() const;

    // A compress run ends in a .huf file, a restore begins with one. Either way
    // this is the archive that exists on disk.
    QString archivePath(const Entry& entry) const;

    QList<Entry> entries_;   // newest first
    QLineEdit* searchEdit_;
    QComboBox* filterBox_;
    QTableWidget* table_;
    QLabel* emptyLabel_;
    QLabel* countLabel_;
    QPushButton* inspectButton_;
    QPushButton* folderButton_;
    QPushButton* clearButton_;
};
