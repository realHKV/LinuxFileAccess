#include "server.h"
#include <QDir>
#include <QFile>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <algorithm>
#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <fcntl.h>
#include <libssh/callbacks.h>
#include <openssl/crypto.h>
#include <signal.h>
#include <sys/socket.h>
#include <thread>

using namespace std::chrono_literals;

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
    return prefix > 0 && peer.isInSubnet(address, prefix)
        && ((address.isLoopback() && peer.isLoopback()) || privateAddress(peer));
}

static QString setupKey(ssh_bind listener, QString &fingerprint)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty() || !QDir().mkpath(dir))
        return "Couldn’t create the app data directory.";
    QFile file(dir + "/host_ed25519");
    if (!file.exists()) {
        ssh_key key = nullptr;
#if LIBSSH_VERSION_INT >= SSH_VERSION_INT(0, 12, 0)
        int result = ssh_pki_generate_key(SSH_KEYTYPE_ED25519, nullptr, &key);
#else
        int result = ssh_pki_generate(SSH_KEYTYPE_ED25519, 0, &key);
#endif
        if (result != SSH_OK)
            return "Couldn’t generate the host key.";
        char *pem = nullptr;
        result = ssh_pki_export_privkey_base64(key, nullptr, nullptr, nullptr, &pem);
        ssh_key_free(key);
        if (result != SSH_OK)
            return "Couldn’t export the host key.";
        bool saved = file.open(QIODevice::WriteOnly | QIODevice::NewOnly,
                         QFileDevice::ReadOwner | QFileDevice::WriteOwner)
            && file.write(pem) == qint64(strlen(pem)) && file.flush();
        ssh_string_free_char(pem);
        if (!saved)
            return "Couldn’t save the host key in " + dir;
        file.close();
    }
    if (QFileInfo(file).isSymLink()
        || (file.permissions()
            & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther)))
        return "The host key must be a private file. Check " + file.fileName();

    ssh_key key = nullptr;
    if (ssh_pki_import_privkey_file(
            QFile::encodeName(file.fileName()).constData(), nullptr, nullptr, nullptr, &key)
        != SSH_OK)
        return "Couldn’t load the host key in " + dir;
    unsigned char *hash = nullptr;
    size_t length = 0;
    if (ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &length) != SSH_OK) {
        ssh_key_free(key);
        return "Couldn’t read the host key fingerprint.";
    }
    fingerprint = "SHA256:"
        + QByteArray(reinterpret_cast<char *>(hash), length).toBase64(QByteArray::OmitTrailingEquals);
    ssh_clean_pubkey_hash(&hash);
    if (ssh_bind_options_set(listener, SSH_BIND_OPTIONS_IMPORT_KEY, key) != SSH_OK) {
        ssh_key_free(key);
        return "Couldn’t configure the host key.";
    }
    return { };
}

struct Server::Connection {
    FileDescriptor control;
    ssh_session session = ssh_new();
    ssh_channel channel = nullptr;
    ssh_server_callbacks_struct auth { };
    ssh_channel_callbacks_struct requests { };
    std::atomic_bool active = false, finished = false;
    bool authenticated = false, ready = false;
    int failures = 0;
    std::atomic<Attempt> &attempt;
    const QByteArray &username;
    const QByteArray &secret;
    const Roots &roots;
    const auto static constexpr loginLimit = 30s;
    std::chrono::steady_clock::time_point created = std::chrono::steady_clock::now();
    std::thread thread;

    Connection(int fd, Server &server)
        : control(dup(fd))
        , attempt(server.lastAttempt)
        , username(server.username)
        , secret(server.password)
        , roots(server.roots)
    {
    }
    ~Connection()
    {
        if (thread.joinable())
            thread.join();
        if (session)
            ssh_free(session);
    }

    static int login(ssh_session, const char *user, const char *pass, void *ctx)
    {
        auto &c = *static_cast<Connection *>(ctx);
        if (c.failures < 3 && user && pass && c.username == user && strlen(pass) == size_t(c.secret.size())
            && !CRYPTO_memcmp(pass, c.secret.constData(), c.secret.size())) {
            c.attempt = Attempt::Authorized;
            c.authenticated = true;
            return SSH_AUTH_SUCCESS;
        }
        c.attempt = Attempt::Rejected;
        ++c.failures;
        std::this_thread::sleep_for(350ms);
        return SSH_AUTH_DENIED;
    }

    static ssh_channel openChannel(ssh_session session, void *ctx)
    {
        auto &c = *static_cast<Connection *>(ctx);
        if (!c.authenticated || c.channel)
            return nullptr;
        c.channel = ssh_channel_new(session);
        if (!c.channel)
            return nullptr;
        c.requests.userdata = ctx;
        c.requests.channel_subsystem_request_function
            = [](ssh_session, ssh_channel, const char *name, void *data) {
                  auto &connection = *static_cast<Connection *>(data);
                  if (connection.ready || !name || strcmp(name, "sftp"))
                      return 1;
                  connection.ready = true;
                  return 0;
              };
        ssh_callbacks_init(&c.requests);
        ssh_set_channel_callbacks(c.channel, &c.requests);
        return c.channel;
    }

    void run()
    {
        auth.userdata = this;
        auth.auth_password_function = login;
        auth.channel_open_request_session_function = openChannel;
        ssh_callbacks_init(&auth);
        ssh_set_server_callbacks(session, &auth);
        ssh_set_auth_methods(session, SSH_AUTH_METHOD_PASSWORD);
        if (ssh_handle_key_exchange(session) != SSH_OK) {
            attempt = Attempt::Unsupported;
            return;
        }
        attempt = Attempt::Login;
        auto event = ssh_event_new();
        if (!event)
            return;
        if (ssh_event_add_session(event, session) == SSH_OK) {
            while (!ready && failures < 3 && ssh_is_connected(session)) {
                if (ssh_event_dopoll(event, 500) == SSH_ERROR)
                    break;
            }
            ssh_event_remove_session(event, session);
        }
        ssh_event_free(event);
        if (ready && authenticated) {
            active = true;
            attempt = Attempt::Connected;
            serveFiles(session, channel, roots);
            // Complete the SSH channel handshake before disconnecting the transport.
            if (ssh_channel_is_open(channel) && ssh_channel_is_eof(channel)) {
                ssh_channel_send_eof(channel);
                ssh_channel_request_send_exit_status(channel, 0);
                ssh_channel_close(channel);
            }
        }
        if (channel)
            ssh_channel_free(channel);
        ssh_disconnect(session);
    }
};

Server::Server(QObject *parent)
    : QTcpServer(parent)
{
    signal(SIGPIPE, SIG_IGN);
    connect(&cleanup, &QTimer::timeout, this, &Server::reap);
}

Server::~Server()
{
    stop();
}

QString Server::start(const Network &net, quint16 port, const QByteArray &user, const QByteArray &secret,
    const QList<Folder> &folders)
{
    stop();
    if (user.isEmpty() || user.size() > 32 || user.contains('\0'))
        return "Choose a username between 1 and 32 characters.";
    if (secret.size() < 10 || secret.contains('\0'))
        return "Use at least 10 characters for your password.";
    if (!net.accepts(net.address))
        return "Select a local network.";
    auto error = prepareRoots(folders, roots);
    if (!error.isEmpty()) {
        stop();
        return error;
    }
    listener = ssh_bind_new();
    if (!listener) {
        stop();
        return "Couldn’t initialize SSH.";
    }
    int config = 0;
    ssh_bind_options_set(listener, SSH_BIND_OPTIONS_PROCESS_CONFIG, &config);
    error = setupKey(listener, fingerprint);
    if (!error.isEmpty()) {
        stop();
        return error;
    }
    network = net;
    username = user;
    password = secret;
    lastAttempt = Attempt::None;
    if (!listen(net.address, port)) {
        auto error = errorString();
        stop();
        return "Couldn’t start sharing on this address. Try a different port.\n" + error;
    }
    cleanup.start(500);
    return { };
}

void Server::incomingConnection(qintptr fd)
{
    reap();
    FileDescriptor client(fd);
    sockaddr_in peer { };
    socklen_t len = sizeof peer;
    if (clients.size() >= 12 || getpeername(fd, reinterpret_cast<sockaddr *>(&peer), &len)
        || peer.sin_family != AF_INET)
        return;
    if (!network.accepts(QHostAddress(ntohl(peer.sin_addr.s_addr)))) {
        lastAttempt = Attempt::Outside;
        return;
    }
    lastAttempt = Attempt::Handshake;
    auto c = std::make_unique<Connection>(fd, *this);
    if (!c->session || c->control.fd < 0)
        return;
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK);
    if (ssh_bind_accept_fd(listener, c->session, client.release()) != SSH_OK)
        return;
    c->thread = std::thread([ptr = c.get()] {
        ptr->run();
        ptr->finished = true;
    });
    clients.push_back(std::move(c));
}

QString Server::connectionStatus() const
{
    const auto count = active();
    if (count)
        return QString("%1 active SFTP %2  ·  Closing the window disconnects all devices.")
            .arg(count)
            .arg(count == 1 ? "connection" : "connections");
    switch (lastAttempt.load()) {
    case Attempt::None:
        return "Waiting for a device. If nothing changes, check Wi-Fi and your firewall.";
    case Attempt::Handshake:
        return "Device reached Lantern Share. Waiting for an SSH handshake.";
    case Attempt::Unsupported:
        return "SSH handshake failed. Choose SFTP in your file manager and check its SSH support.";
    case Attempt::Login:
        return "SSH reached the login step. Check the fingerprint and use password authentication.";
    case Attempt::Rejected:
        return "Login rejected. Check the username and password saved on the device.";
    case Attempt::Authorized:
        return "Login accepted. The device hasn’t opened an SFTP session.";
    case Attempt::Connected:
        return "Last SFTP session ended. Ready for the next connection.";
    case Attempt::Outside:
        return "Connection blocked. The device is outside the selected subnet.";
    }
    return { };
}

int Server::active() const
{
    return std::count_if(
        clients.begin(), clients.end(), [](const auto &c) { return c->active && !c->finished; });
}

void Server::reap()
{
    std::erase_if(clients, [](const auto &c) {
        if (!c->active && std::chrono::steady_clock::now() - c->created > Connection::loginLimit)
            shutdown(c->control.fd, SHUT_RDWR);
        return c->finished.load();
    });
}

void Server::stop()
{
    close();
    cleanup.stop();
    for (const auto &c : clients)
        shutdown(c->control.fd, SHUT_RDWR);
    clients.clear();
    password.clear();
    roots.clear();
    if (listener)
        ssh_bind_free(listener);
    listener = nullptr;
}
