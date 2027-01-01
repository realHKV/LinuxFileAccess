#include "firewall.h"
#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QTimer>
#include <iostream>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    umask(0077);
    QApplication app(argc, argv);
    QApplication::setApplicationName("lantern-share");
    QApplication::setApplicationDisplayName("Lantern Share");
    QApplication::setApplicationVersion("0.1.1");
    QCommandLineParser parser;
    parser.setApplicationDescription("Share selected Linux folders over SFTP on your local network.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(
        { "allow-ufw", "Request a persistent UFW rule for this local IPv4 address and LAN.", "IPv4:port" });
    parser.process(app);
    if (parser.isSet("allow-ufw")) {
        const auto endpoint = parser.value("allow-ufw").split(':');
        if (endpoint.size() != 2 || !FirewallRule::enabled())
            return 1;
        for (const auto &network : localNetworks()) {
            if (network.address.toString() != endpoint.first())
                continue;
            auto rule = FirewallRule::forNetwork(network, endpoint.last().toUShort());
            if (!rule.port)
                return 1;
            if (rule.recorded())
                return 0;
            QWidget owner;
            QTimer::singleShot(0, &owner, [&] {
                rule.apply(&owner, false, [&](QString error) {
                    if (!error.isEmpty())
                        std::cerr << error.toStdString() << std::endl;
                    app.exit(error.isEmpty() ? 0 : 1);
                });
            });
            return app.exec();
        }
        return 1;
    }
    QApplication::setDesktopFileName("lantern-share");
    QApplication::setWindowIcon(QIcon(":/lantern-share.svg"));
    Window window;
    window.show();
    return app.exec();
}
