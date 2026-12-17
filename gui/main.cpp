// Huffman Compressor — CS-250 Data Structures and Algorithms
// Muhammad Abdullah · CMS 546459 · NUST Balochistan Campus
//
// Entry point. Creates the application and shows the window; nothing else.

#include <QApplication>

#include "Logo.h"
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Huffman Compressor");
    app.setApplicationVersion("2.0");
    app.setWindowIcon(Logo::icon());

    // The saved theme is applied before the window exists, so nothing flickers
    // from light to dark on startup.
    Theme::apply(Theme::load());

    MainWindow window;
    window.show();

    return app.exec();
}
