#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    umask(0077);
    QApplication app(argc, argv);
    QApplication::setApplicationName("lantern-share");
    QApplication::setApplicationDisplayName("Lantern Share");
    QApplication::setApplicationVersion("0.2.1");
    QCommandLineParser parser;
    parser.setApplicationDescription("Share selected Linux folders over SMB on your local network.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);
    QApplication::setDesktopFileName("lantern-share");
    // Supply the desktop icon name to Wayland and a raster fallback for standalone launches.
    QApplication::setWindowIcon(QIcon::fromTheme("lantern-share", QIcon(":/icons/256.png")));
    Window window;
    if (!window.checkSetup())
        return 0;
    window.show();
    return app.exec();
}
