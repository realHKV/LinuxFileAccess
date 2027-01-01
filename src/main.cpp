#include "window.h"
#include <QApplication>
#include <QIcon>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    umask(0077);
    QApplication app(argc, argv);
    QApplication::setApplicationName("lantern-share");
    QApplication::setApplicationDisplayName("Lantern Share");
    QApplication::setDesktopFileName("lantern-share");
    QApplication::setWindowIcon(QIcon(":/lantern-share.svg"));
    Window window;
    window.show();
    return app.exec();
}
