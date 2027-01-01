#pragma once
#include "server.h"
#include <QStringList>

class QWidget;

// One persistent UFW rule. Never accept free-form commands or elevate the GUI.
struct FirewallRule {
    QString interface, subnet, address;
    quint16 port = 0;
    static FirewallRule forNetwork(const Network &network, quint16 port);
    QStringList arguments(bool remove) const;
    QString description() const;
    bool recorded() const;
    static bool available();
    static bool enabled();
    void apply(QWidget *parent, bool remove, std::function<void(QString)> done) const;
};
