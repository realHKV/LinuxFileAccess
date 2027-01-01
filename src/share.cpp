#include "share.h"
#include <QDir>
#include <QFileInfo>
#include <QNetworkInterface>
#include <QStandardPaths>

static bool privateAddress(const QHostAddress &ip)
{
    return ip.isInSubnet(QHostAddress("10.0.0.0"), 8) || ip.isInSubnet(QHostAddress("172.16.0.0"), 12)
        || ip.isInSubnet(QHostAddress("192.168.0.0"), 16);
}

QList<Network> localNetworks()
{
    QList<Network> result;
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)
            || flags.testFlag(QNetworkInterface::IsPointToPoint))
            continue;
        for (const auto &entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol || !privateAddress(entry.ip())
                || entry.prefixLength() <= 0 || entry.prefixLength() >= 32)
                continue;
            Network net { iface.name(), entry.ip(), entry.prefixLength() };
            if (iface.type() == QNetworkInterface::Wifi
                || (iface.type() == QNetworkInterface::Ethernet
                    && !QFileInfo::exists("/sys/devices/virtual/net/" + iface.name())))
                result.prepend(net);
            else
                result.append(net);
        }
    }
    return result;
}

bool Network::accepts(const QHostAddress &peer) const
{
    return prefix > 0 && peer.isInSubnet(address, prefix) && privateAddress(peer);
}

static bool containsPath(const QString &parent, const QString &path)
{
    return path == parent || path.startsWith(parent + '/');
}

QString validateFolder(const Folder &folder, const QList<Folder> &others)
{
    const auto &path = folder.path;
    QFileInfo info(path);
    if (path == "/" || containsPath(path, QDir::homePath()) || path == "/home"
        || containsPath(path, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)))
        return "Choose a specific folder, such as Documents or Pictures, to keep account data private.";
    for (const auto &system : { "/proc", "/dev", "/sys", "/etc", "/boot" }) {
        if (containsPath(system, path))
            return "Choose a data folder outside system directories.";
    }
    if (!info.isDir() || info.canonicalFilePath() != path || !info.isReadable() || !info.isExecutable())
        return "This folder is missing, moved or unreadable. Remove it and choose an accessible folder.";
    if (folder.writable && !info.isWritable())
        return "You don’t have write permission here. Select Read only.";
    if (folder.name().startsWith('.'))
        return "Hidden folders can contain private settings. Choose a visible folder.";
    for (const auto &other : others) {
        if (containsPath(path, other.path) || containsPath(other.path, path))
            return "This folder overlaps one already selected. Choose separate folders.";
        if (folder.name() == other.name())
            return "A folder with this name is already selected. Each shared folder needs a unique name.";
    }
    return { };
}
