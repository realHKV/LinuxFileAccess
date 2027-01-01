#pragma once
#include "share.h"
#include <QTcpServer>
#include <QTimer>
#include <atomic>
#include <libssh/server.h>

struct Network {
    QString interface;
    QHostAddress address;
    int prefix;
    bool operator==(const Network &) const = default;
    bool accepts(const QHostAddress &peer) const;
};
QList<Network> localNetworks();

class Server final : public QTcpServer {
    struct Connection;
    ssh_bind listener = nullptr;
    Roots roots;
    Network network;
    enum class Attempt { None, Handshake, Unsupported, Login, Rejected, Authorized, Connected, Outside };
    std::atomic<Attempt> lastAttempt = Attempt::None;
    QByteArray username, password;
    std::vector<std::unique_ptr<Connection>> clients;
    QTimer cleanup;
    void reap();
    void incomingConnection(qintptr fd) override;

public:
    QString fingerprint;
    explicit Server(QObject *parent = nullptr);
    ~Server() override;
    QString start(const Network &net, quint16 port, const QByteArray &user, const QByteArray &secret,
        const QList<Folder> &folders);
    QString connectionStatus() const;
    void stop();
    int active() const;
};
