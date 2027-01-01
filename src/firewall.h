#pragma once
#include "server.h"
#include <QProcess>
#include <QStringList>

class QWidget;

// One persistent UFW rule. Never accept free-form commands or elevate the GUI.
struct FirewallRule {
    QString interface, subnet, address;
    quint16 port = 0;
    static FirewallRule forNetwork(const Network &network, quint16 port);
    QStringList arguments(bool remove) const;
    QStringList runtimeArguments(const QString &id) const;
    QStringList lifetimeArguments(const QString &id) const;
    QString description() const;
    bool recorded() const;
    static bool available();
    static bool enabled();
    void apply(QWidget *parent, bool remove, std::function<void(QString)> done) const;
};

// The child receives only a lifetime pipe. Closing it removes the runtime rule.
class TemporaryAccess : public QObject {
    QProcess *worker = nullptr;

public:
    TemporaryAccess();
    ~TemporaryAccess() override;
    bool running() const { return worker != nullptr; }
    QStringList commands(const FirewallRule &rule) const;
    void start(const FirewallRule &rule, std::function<void(QString)> onError);
    QString stop();

private:
    QString id;
};
