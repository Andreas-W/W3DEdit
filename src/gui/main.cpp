#include "MainWindow.h"
#include <QApplication>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("W3DEdit");
    QApplication::setApplicationName("W3DEdit");

    gui::MainWindow win;
    win.show();
    if (argc > 1)
        win.openFile(QString::fromLocal8Bit(argv[1]));
    return app.exec();
}
