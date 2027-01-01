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
    QApplication::setApplicationVersion("0.2.0");
    QCommandLineParser parser;
    parser.setApplicationDescription("Share selected Linux folders over SMB on your local network.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);
    QApplication::setDesktopFileName("lantern-share");
    QApplication::setWindowIcon(QIcon(":/lantern-share.svg"));
    Window window;
    if (!window.checkSetup())
        return 0;
    window.show();
    return app.exec();
}
