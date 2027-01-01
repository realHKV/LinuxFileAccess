#include "firewall.h"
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
    auto rule = FirewallRule::forNetwork(lan, 2222);
    if (rule.arguments(false).join(" ")
            != "allow in on wlan0 from 192.168.3.0/24 to 192.168.3.4 port 2222 proto tcp comment LanternShare"
        || rule.arguments(true).join(" ")
            != "delete allow in on wlan0 from 192.168.3.0/24 to 192.168.3.4 port 2222 proto tcp"
        || FirewallRule::forNetwork(local, 2222).port || FirewallRule::forNetwork(lan, 22).port)
        return 1;
    // Exercise the production lifetime script without privileges or network changes.
    auto args = rule.lifetimeArguments("LanternShare-test");
    args[3] = "/bin/echo";
    QProcess helper;
    helper.start("/bin/sh", args);
    if (!helper.waitForStarted(3000))
        return 1;
    QByteArray output;
    while (!output.contains("READY")) {
        if (!helper.waitForReadyRead(3000))
            return 1;
        output += helper.readAllStandardOutput();
    }
    if (output.contains("-D ufw-user-input"))
        return 1;
    helper.closeWriteChannel();
    if (!helper.waitForFinished(3000) || helper.exitCode())
        return 1;
    auto suffix = rule.runtimeArguments("LanternShare-test").join(' ').toUtf8();
    if (!output.contains("-A ufw-user-input " + suffix)
        || !helper.readAllStandardOutput().contains("-D ufw-user-input " + suffix))
        return 1;
    auto error = server.start(local, 0, "phone", "fixture-only-123", { { argv[1] }, { argv[2], true } });
    if (!error.isEmpty()) {
        std::cerr << error.toStdString() << std::endl;
        return 1;
    }
    std::cout << server.serverPort() << ' ' << server.fingerprint.toStdString() << std::endl;
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
    return app.exec();
}
