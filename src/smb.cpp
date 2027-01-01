#include "smb.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

namespace {
// Only talk to an existing Avahi daemon. NetBIOS works independently of Avahi.
QDBusMessage avahi(const QString &group, const QString &method, const QVariantList &args = { })
{
    auto request = QDBusMessage::createMethodCall("org.freedesktop.Avahi", group.isEmpty() ? "/" : group,
        group.isEmpty() ? "org.freedesktop.Avahi.Server" : "org.freedesktop.Avahi.EntryGroup", method);
    request.setAutoStartService(false);
    request.setArguments(args);
    return QDBusConnection::systemBus().call(request, QDBus::Block, 750);
}
}

QString SmbSession::lanName(const Network &net)
{
    return net.address.isNull() ? "Unavailable" : "LANTERN-" + net.address.toString().section('.', -1);
}

QStringList SmbSession::missingPrograms()
{
    QStringList missing;
    for (const auto name : { "pkexec", "python3" }) {
        if (!QFileInfo(QString("/usr/bin/") + name).isExecutable())
            missing << name;
    }
    for (const auto command : { "smbd", "nmbd", "smbpasswd" }) {
        if (QStandardPaths::findExecutable(command, { "/usr/sbin", "/usr/bin" }).isEmpty())
            missing << command;
    }
    return missing;
}

QString SmbSession::check(const QList<Folder> &folders, const QString &user)
{
    const auto missing = missingPrograms();
    if (!missing.isEmpty())
        return "Restart Lantern Share for setup instructions. Missing programs: " + missing.join(", ");
    if (QStringList { "guest", "root", "nobody" }.contains(user.toLower()))
        return "Choose an SMB username other than guest, root or nobody.";
    QSet<QString> names { "global", "homes", "printers", "ipc$", "print$", "admin$" };
    QList<Folder> checked;
    for (const auto &folder : folders) {
        const auto error = validateFolder(folder, checked);
        if (!error.isEmpty())
            return folder.path + "\n" + error;
        checked.append(folder);
        const QString name = folder.name();
        if (names.contains(name.toCaseFolded()) || name.endsWith('$') || name.endsWith('.')
            || name.toUtf8().size() > 80 || name != name.trimmed()
            || name.contains(QRegularExpression(R"([\x00-\x1f\[\]%/:*?"<>|\\+=;,])")))
            return "This folder name is reserved, duplicated or unsupported on SMB.\n" + name;
        names.insert(name.toCaseFolded());
    }
    return folders.isEmpty() ? "Select a folder to share." : QString();
}

SmbSession::SmbSession()
{
    connect(&process, &QProcess::readyReadStandardOutput, this, &SmbSession::readOutput);
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && changed && !stopping)
            changed("Couldn’t start desktop authorization. Check your PolicyKit installation.");
    });
    connect(&process, &QProcess::finished, this, [this](int status, QProcess::ExitStatus) {
        readOutput();
        unregisterService();
        advertised = false;
        if (stopping || !changed)
            return;
        if (!failure.isEmpty())
            changed(failure);
        else if (status == 126)
            changed({ });
        else if (status == 127)
            changed("Authorization was denied or no desktop authentication agent is running.");
        else
            changed("The SMB session stopped unexpectedly. Check Samba and the selected network.");
    });
}

SmbSession::~SmbSession()
{
    changed = { };
    stop();
}

QString SmbSession::start(const Network &net, const QList<Folder> &folders, const QString &user,
    const QString &password, bool firewall)
{
    QFile script(":/smb_session.py");
    if (!script.open(QIODevice::ReadOnly))
        return "The Samba helper is missing from this build.";
    selected = net;
    QJsonArray shares;
    for (const auto &folder : folders)
        shares.append(QJsonObject { { "path", folder.path }, { "write", folder.writable } });
    auto request = QJsonDocument(
        QJsonObject { { "name", lanName(net) }, { "interface", net.interface },
            { "address", net.address.toString() + "/" + QString::number(net.prefix) }, { "username", user },
            { "password", password }, { "folders", shares }, { "firewall", firewall } })
                       .toJson(QJsonDocument::Compact);
    if (request.size() >= 1024 * 1024)
        return "Select fewer folders for this session.";
    failure.clear();
    stopping = false;
    advertised = false;
    // Use an embedded, fixed program. Folder paths and passwords travel on
    // the private stdin pipe only. EOF is the lifetime of this session.
    auto env = QProcessEnvironment::systemEnvironment();
    for (QString name : { "LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH" })
        env.remove(name);
    process.setProcessEnvironment(env);
    process.start("/usr/bin/pkexec",
        { "--disable-internal-agent", "/usr/bin/python3", "-I", "-S", "-c",
            QString::fromUtf8(script.readAll()) });
    process.write(request + '\n');
    return { };
}

void SmbSession::readOutput()
{
    while (process.canReadLine()) {
        const auto line = QString::fromUtf8(process.readLine()).trimmed();
        if (line.startsWith("ERROR "))
            failure = line.mid(6);
        if (line == "READY" && !stopping && !advertised) {
            advertised = true;
            registerService();
            if (changed)
                changed({ });
        }
    }
}

QString SmbSession::stop()
{
    stopping = true;
    unregisterService();
    advertised = false;
    if (!running())
        return { };
    process.closeWriteChannel();
    if (!process.waitForFinished(6000)) {
        process.terminate();
        if (!process.waitForFinished(3500))
            return "Still waiting for the Samba helper. Finish or cancel the authentication prompt.";
    }
    return failure;
}

void SmbSession::registerService()
{
    int index = QNetworkInterface::interfaceIndexFromName(selected.interface);
    if (!index || !QDBusConnection::systemBus().isConnected())
        return;
    QDBusReply<QDBusObjectPath> group = avahi({ }, "EntryGroupNew");
    if (!group.isValid())
        return;
    avahiGroup = group.value().path();
    // Avahi protocol 0 is IPv4. Do not announce the service on other NICs.
    qDBusRegisterMetaType<QList<QByteArray>>();
    auto reply = avahi(avahiGroup, "AddService",
        { index, 0, 0u, lanName(selected), "_smb._tcp", QString(), QString(),
            QVariant::fromValue(quint16(445)), QVariant::fromValue(QList<QByteArray> { }) });
    if (reply.type() == QDBusMessage::ErrorMessage
        || avahi(avahiGroup, "Commit").type() == QDBusMessage::ErrorMessage)
        unregisterService();
}

void SmbSession::unregisterService()
{
    if (avahiGroup.isEmpty())
        return;
    avahi(avahiGroup, "Free");
    avahiGroup.clear();
}
