#include <QApplication>
#include <QDir>
#include <QSurfaceFormat>

#include "ui/MainWindow.h"

int main(int argc, char* argv[]) {
    // Compute shaders need OpenGL 4.3. Set this before creating the app.
    QSurfaceFormat format;
    format.setVersion(4, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);
    // The renderer loads "shaders/..." relative to the working directory.
    QDir::setCurrent(QCoreApplication::applicationDirPath());

    MainWindow window;
    window.resize(1280, 800);
    window.show();
    return app.exec();
}
