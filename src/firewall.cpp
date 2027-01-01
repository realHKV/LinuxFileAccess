#include "firewall.h"
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QUuid>
#include <QWidget>

namespace {
QString ufw()
{
    for (const auto &path : { "/usr/sbin/ufw", "/usr/bin/ufw" }) {
        if (QFileInfo(path).isExecutable())
            return path;
    }
    return { };
}
}

bool FirewallRule::available()
{
    return !ufw().isEmpty();
}

bool FirewallRule::enabled()
{
    QFile config("/etc/ufw/ufw.conf");
    if (!config.open(QIODevice::ReadOnly))
        return false;
    return config.readAll().split('\n').contains("ENABLED=yes");
}

FirewallRule FirewallRule::forNetwork(const Network &net, quint16 port)
{
    if (port < 1024 || net.address.isLoopback() || !net.accepts(net.address)
        || !QRegularExpression("^[a-zA-Z0-9][a-zA-Z0-9_.-]{0,14}\\z").match(net.interface).hasMatch())
        return { };
    // Never widen the firewall beyond the selected private address range.
    int minPrefix = net.address.isInSubnet(QHostAddress("10.0.0.0"), 8) ? 8
        : net.address.isInSubnet(QHostAddress("172.16.0.0"), 12)        ? 12
                                                                        : 16;
    const int prefix = std::max(minPrefix, net.prefix);
    const auto subnet = QHostAddress::parseSubnet(net.address.toString() + "/" + QString::number(prefix));
    if (subnet.first.isNull() || subnet.second != prefix)
        return { };
    return { net.interface, subnet.first.toString() + "/" + QString::number(prefix), net.address.toString(),
        port };
}

QStringList FirewallRule::arguments(bool remove) const
{
    if (!port)
        return { };
    QStringList args { "allow", "in", "on", interface, "from", subnet, "to", address, "port",
        QString::number(port), "proto", "tcp" };
    if (remove)
        args.prepend("delete");
    else
        args << "comment" << "LanternShare";
    return args;
}

QString FirewallRule::description() const
{
    return QString("TCP %1 on %2\nFrom %3 to %4").arg(port).arg(interface, subnet, address);
}

bool FirewallRule::recorded() const
{
    QFile rules("/etc/ufw/user.rules");
    if (rules.open(QIODevice::ReadOnly)) {
        const auto tuple
            = QString("### tuple ### allow tcp %1 %2 any %3 in_%4 comment=%5")
                  .arg(port)
                  .arg(address, subnet, interface, QString::fromLatin1(QByteArray("LanternShare").toHex()));
        return rules.readAll().split('\n').contains(tuple.toUtf8());
    }
    return QSettings().value("ufwRules").toStringList().contains(description());
}

void FirewallRule::apply(QWidget *parent, bool remove, std::function<void(QString)> done) const
{
    const auto program = ufw();
    if (!port || program.isEmpty() || (remove && !recorded())) {
        done("No matching Lantern Share firewall rule or UFW installation was found.");
        return;
    }
    auto process = new QProcess(parent);
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("LD_LIBRARY_PATH");
    env.remove("QT_PLUGIN_PATH");
    env.remove("QT_QPA_PLATFORM_PLUGIN_PATH");
    process->setProcessEnvironment(env);
    process->setProcessChannelMode(QProcess::MergedChannels);
    const auto command = arguments(remove);
    const auto key = description();
    QObject::connect(process, &QProcess::errorOccurred, parent, [=](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        done("Couldn’t open the system authentication prompt. You can run this in a terminal "
             "instead.\n\nsudo ufw "
            + command.join(' '));
    });
    QObject::connect(process, &QProcess::finished, parent, [=](int code, QProcess::ExitStatus status) {
        const QString detail = QString::fromLocal8Bit(process->readAll()).trimmed();
        process->deleteLater();
        if (code || status != QProcess::NormalExit) {
            done(code == 126 ? "Firewall change cancelled."
                             : "UFW could not confirm the change.\n" + detail
                        + "\n\nTerminal command\nsudo ufw " + command.join(' '));
            return;
        }
        QSettings settings;
        auto rules = settings.value("ufwRules").toStringList();
        rules.removeAll(key);
        if (!remove)
            rules.append(key);
        settings.setValue("ufwRules", rules);
        done({ });
    });
    process->start("/usr/bin/pkexec", QStringList { "--disable-internal-agent", program } + command);
}

namespace {
QString iptables()
{
    return QFileInfo("/usr/sbin/iptables").isExecutable() ? "/usr/sbin/iptables" : "/usr/bin/iptables";
}

// This script is constant. No shell expansion of GUI data or interpretation of
// input from the parent. A unique comment makes cleanup specific to this session.
constexpr auto lifetimeScript = R"(
set -eu
tool=$1
shift
cleanup() {
    "$tool" -w 5 -D ufw-user-input "$@"
}
trap 'cleanup "$@"' EXIT
trap 'exit 0' HUP INT TERM
"$tool" -w 5 -A ufw-user-input "$@" || { trap - EXIT; exit 1; }
printf 'READY\n'
IFS= read -r ignored || :
)";
}

QStringList FirewallRule::runtimeArguments(const QString &id) const
{
    return { "-i", interface, "-p", "tcp", "-s", subnet, "-d", address, "--dport", QString::number(port),
        "-m", "comment", "--comment", id, "-j", "ACCEPT" };
}

QStringList FirewallRule::lifetimeArguments(const QString &id) const
{
    return QStringList { "-c", lifetimeScript, "lantern-share", iptables() } + runtimeArguments(id);
}

TemporaryAccess::TemporaryAccess()
    : id("LanternShare-" + QUuid::createUuid().toString(QUuid::Id128))
{
}

TemporaryAccess::~TemporaryAccess()
{
    stop();
}

QStringList TemporaryAccess::commands(const FirewallRule &rule) const
{
    auto args = rule.runtimeArguments(id).join(' ');
    return { iptables() + " -w 5 -A ufw-user-input " + args, iptables() + " -w 5 -D ufw-user-input " + args };
}

void TemporaryAccess::start(const FirewallRule &rule, std::function<void(QString)> onError)
{
    if (worker || !rule.port)
        return;
    if (!QFileInfo(iptables()).isExecutable()) {
        onError("Temporary access needs the system iptables command. No rule was saved.");
        return;
    }
    auto process = new QProcess(this);
    worker = process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("LD_LIBRARY_PATH");
    env.remove("QT_PLUGIN_PATH");
    env.remove("QT_QPA_PLATFORM_PLUGIN_PATH");
    process->setProcessEnvironment(env);
    connect(process, &QProcess::errorOccurred, this, [=, this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || worker != process)
            return;
        worker = nullptr;
        process->deleteLater();
        onError("Couldn’t open the system authorization prompt. No rule was saved.");
    });
    connect(process, &QProcess::finished, this, [=, this](int code, QProcess::ExitStatus) {
        if (worker != process)
            return;
        worker = nullptr;
        process->deleteLater();
        onError(code == 126 ? "Firewall change cancelled."
                            : "Temporary access ended. Check the firewall.\n"
                    + QString::fromLocal8Bit(process->readAllStandardError()).trimmed());
    });
    process->start("/usr/bin/pkexec",
        QStringList { "--disable-internal-agent", "/bin/sh" } + rule.lifetimeArguments(id));
}

QString TemporaryAccess::stop()
{
    if (!worker)
        return { };
    auto process = worker;
    worker = nullptr;
    process->closeWriteChannel();
    process->deleteLater();
    if (process->state() != QProcess::NotRunning && !process->waitForFinished(6500)) {
        process->terminate();
        process->waitForFinished(1500);
        return "The firewall helper did not confirm cleanup. Check the UFW rules.";
    }
    if (process->exitStatus() != QProcess::NormalExit || process->exitCode() != 0)
        return "Couldn’t confirm temporary rule removal. Check your firewall.\n"
            + QString::fromLocal8Bit(process->readAllStandardError()).trimmed();
    return { };
}
