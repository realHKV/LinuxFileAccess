#pragma once
#include <QHostAddress>
#include <QList>
#include <QString>

struct Network {
    QString interface;
    QHostAddress address;
    int prefix = 0;
    bool operator==(const Network &) const = default;
    bool accepts(const QHostAddress &peer) const;
};
QList<Network> localNetworks();

struct Folder {
    QString path;
    bool writable = false;
    QString name() const { return path.section('/', -1); }
};

// Returns a user-facing explanation on failure.
QString validateFolder(const Folder &folder, const QList<Folder> &others);
