#include "server.h"
#include <QCoreApplication>
#include <QSocketNotifier>
#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 3 || !qEnvironmentVariableIsSet("XDG_DATA_HOME"))
        return 1;
    Server server;
    Network local { "lo", QHostAddress::LocalHost, 8 };
    Network lan { "wlan0", QHostAddress("192.168.3.4"), 24 };
    if (!lan.accepts(QHostAddress("192.168.3.25")) || lan.accepts(QHostAddress("192.168.2.12")))
        return 1;
    auto error = server.start(local, 0, "fixture-only-123", { { argv[1] }, { argv[2], true } });
    if (!error.isEmpty()) {
        std::cerr << error.toStdString() << std::endl;
        return 1;
    }
    std::cout << server.serverPort() << ' ' << server.fingerprint.toStdString() << std::endl;
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
    return app.exec();
}
