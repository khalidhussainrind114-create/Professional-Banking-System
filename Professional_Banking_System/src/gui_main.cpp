// gui_main.cpp
// Entry point of the desktop application. It loads the style sheet (theme.qss)
// and opens the main window. Data is saved in data/banking.dat next to the program.
#include "banking/gui/MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QDir>

// Creates the Qt application, applies the theme, shows the window and starts the event loop.
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Aurelia Banking");
    QApplication::setOrganizationName("Professional Banking Simulation");

    QFile theme(":/theme.qss");
    if (theme.open(QIODevice::ReadOnly)) {
        app.setStyleSheet(QString::fromUtf8(theme.readAll()));
    } else {
        QFile localTheme("resources/theme.qss");
        if (localTheme.open(QIODevice::ReadOnly))
            app.setStyleSheet(QString::fromUtf8(localTheme.readAll()));
    }

    const QString dataPath =
        QDir(QCoreApplication::applicationDirPath()).filePath("data/banking.dat");
    MainWindow window(dataPath);
    window.show();
    return app.exec();
}
