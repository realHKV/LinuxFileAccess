#include "share.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <algorithm>
#include <array>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <libssh/sftp.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unordered_map>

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

namespace {
FileDescriptor openRelative(int root, const QByteArray &path, int flags, mode_t mode = 0)
{
    open_how how { };
    how.flags = flags | O_CLOEXEC;
    how.mode = mode;
    how.resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS | RESOLVE_NO_XDEV;
    return FileDescriptor(syscall(SYS_openat2, root, path.constData(), &how, sizeof how));
}
}

QString prepareRoots(const QList<Folder> &folders, Roots &roots)
{
    if (folders.isEmpty())
        return "Add a folder to start sharing.";
    QList<Folder> checked;
    for (const auto &folder : folders) {
        auto error = validateFolder(folder, checked);
        if (!error.isEmpty())
            return folder.path + "\n" + error;
        checked.append(folder);
        open_how how { };
        how.flags = O_DIRECTORY | O_RDONLY | O_CLOEXEC;
        how.resolve = RESOLVE_NO_SYMLINKS;
        FileDescriptor fd(
            syscall(SYS_openat2, AT_FDCWD, QFile::encodeName(folder.path).constData(), &how, sizeof how));
        if (fd.fd < 0)
            return "Cannot open " + folder.path + "\n" + QString::fromLocal8Bit(strerror(errno));
        roots.push_back({ QFile::encodeName(folder.name()), std::move(fd), folder.writable });
    }
    return { };
}

namespace {
struct Path {
    const Root *root = nullptr;
    QByteArray relative = ".";
    bool editable() const { return root && root->writable && relative != "."; }
    QByteArray leaf() const { return relative.mid(relative.lastIndexOf('/') + 1); }
    FileDescriptor parent() const
    {
        auto split = relative.lastIndexOf('/');
        return openRelative(root->directory.fd, split < 0 ? "." : relative.left(split), O_PATH | O_DIRECTORY);
    }
};

// '/' is a virtual directory. No client-supplied absolute path ever reaches the OS.
bool resolve(const Roots &roots, const char *input, Path &path)
{
    if (!input || strlen(input) > 4096)
        return false;
    for (const auto &part : QByteArray(input).split('/')) {
        if (part.isEmpty() || part == ".")
            continue;
        if (part.startsWith('.'))
            return false;
        if (!path.root) {
            for (const auto &root : roots)
                if (root.name == part)
                    path.root = &root;
            if (!path.root) {
                errno = ENOENT;
                return false;
            }
        } else if (path.relative == ".")
            path.relative = part;
        else
            path.relative += '/' + part;
    }
    return true;
}

bool visible(const struct stat &st)
{
    return S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && st.st_nlink == 1);
}

bool metadata(const Path &path, struct stat &st)
{
    if (!path.root) {
        st = { };
        st.st_mode = S_IFDIR | 0555;
        return true;
    }
    auto file = openRelative(path.root->directory.fd, path.relative, O_PATH);
    if (file.fd < 0 || fstat(file.fd, &st))
        return false;
    if (!visible(st)) {
        errno = EACCES;
        return false;
    }
    return true;
}

sftp_attributes_struct attributes(const struct stat &st, bool writable)
{
    sftp_attributes_struct attr { };
    attr.flags = SSH_FILEXFER_ATTR_SIZE | SSH_FILEXFER_ATTR_PERMISSIONS | SSH_FILEXFER_ATTR_ACMODTIME;
    attr.permissions = st.st_mode & (writable ? ~0u : ~0222u);
    attr.size = st.st_size;
    attr.atime = st.st_atime;
    attr.mtime = st.st_mtime;
    return attr;
}

int failure(sftp_client_message msg)
{
    int code = SSH_FX_FAILURE;
    if (errno == ENOENT || errno == ENOTDIR)
        code = SSH_FX_NO_SUCH_FILE;
    if (errno == EACCES || errno == EPERM || errno == ELOOP || errno == EXDEV)
        code = SSH_FX_PERMISSION_DENIED;
    return sftp_reply_status(msg, code, strerror(errno));
}

struct Handle {
    Path path;
    FileDescriptor file;
    DIR *dir = nullptr;
    bool listed = false;
    ~Handle()
    {
        if (dir)
            closedir(dir);
    }
    int fd() const { return dir ? dirfd(dir) : file.fd; }
};

class Files {
    const Roots &roots;
    std::unordered_map<uint32_t, std::unique_ptr<Handle>> handles;
    uint32_t next = 0;

    int issue(sftp_client_message msg, std::unique_ptr<Handle> h)
    {
        if (handles.size() >= 128)
            return sftp_reply_status(msg, SSH_FX_FAILURE, "Close unused files");
        ssh_string token = ssh_string_new(sizeof next);
        if (!token)
            return SSH_ERROR;
        ++next;
        handles.emplace(next, std::move(h));
        ssh_string_fill(token, &next, sizeof next);
        int result = sftp_reply_handle(msg, token);
        ssh_string_free(token);
        return result;
    }

    int list(sftp_client_message msg, Handle &h)
    {
        struct stat st { };
        int count = 0;
        auto add = [&](const QByteArray &name, bool writable) {
            auto attr = attributes(st, writable);
            ++count;
            return sftp_reply_names_add(msg, name.constData(), name.constData(), &attr);
        };
        if (!h.path.root && !h.listed) {
            for (const auto &root : roots) {
                if (!fstat(root.directory.fd, &st) && add(root.name, root.writable))
                    return SSH_ERROR;
            }
            h.listed = true;
        } else if (h.dir) {
            while (count < 64) {
                errno = 0;
                auto entry = readdir(h.dir);
                if (!entry) {
                    if (errno && !count)
                        return failure(msg);
                    break;
                }
                if (entry->d_name[0] == '.')
                    continue;
                auto child = openRelative(h.fd(), entry->d_name, O_PATH);
                if (child.fd >= 0 && !fstat(child.fd, &st) && visible(st)
                    && add(entry->d_name, h.path.root->writable))
                    return SSH_ERROR;
            }
        }
        return count ? sftp_reply_names(msg) : sftp_reply_status(msg, SSH_FX_EOF, "End of folder");
    }

    int openFile(sftp_client_message msg, const Path &p)
    {
        const auto flags = msg->flags;
        bool writing = flags & SSH_FXF_WRITE;
        if (!p.root || p.relative == "." || (writing && !p.editable())
            || (!writing && (flags & (SSH_FXF_CREAT | SSH_FXF_APPEND | SSH_FXF_TRUNC))))
            return sftp_reply_status(msg, SSH_FX_PERMISSION_DENIED, "Read only");
        int mode = writing ? ((flags & SSH_FXF_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
        if (flags & SSH_FXF_APPEND)
            mode |= O_APPEND;
        if (flags & SSH_FXF_CREAT)
            mode |= O_CREAT;
        if (flags & SSH_FXF_EXCL)
            mode |= O_EXCL;
        struct stat st { };
        if (metadata(p, st)) {
            if (!S_ISREG(st.st_mode))
                return sftp_reply_status(msg, SSH_FX_FAILURE, "Expected a file");
        } else if (errno != ENOENT || !(mode & O_CREAT))
            return failure(msg);

        auto fd = openRelative(
            p.root->directory.fd, p.relative, mode | O_NONBLOCK | O_NOCTTY, (mode & O_CREAT) ? 0600 : 0);
        if (fd.fd < 0 || fstat(fd.fd, &st))
            return failure(msg);
        if (!S_ISREG(st.st_mode) || !visible(st))
            return sftp_reply_status(msg, SSH_FX_PERMISSION_DENIED, "Unavailable file");
        if ((flags & SSH_FXF_TRUNC) && ftruncate(fd.fd, 0))
            return failure(msg);
        auto h = std::make_unique<Handle>();
        h->path = p;
        h->file.fd = fd.release();
        return issue(msg, std::move(h));
    }

public:
    explicit Files(const Roots &roots)
        : roots(roots)
    {
    }

    int respond(sftp_client_message msg)
    {
        Path p;
        struct stat st { };
        auto ok = [&] { return sftp_reply_status(msg, SSH_FX_OK, "OK"); };
        auto deny = [&] { return sftp_reply_status(msg, SSH_FX_PERMISSION_DENIED, "Access denied"); };
        auto unsupported
            = [&] { return sftp_reply_status(msg, SSH_FX_OP_UNSUPPORTED, "Unsupported operation"); };
        Handle *h = nullptr;
        uint32_t id = 0;
        if (msg->handle) {
            if (ssh_string_len(msg->handle) != sizeof id)
                return deny();
            memcpy(&id, ssh_string_data(msg->handle), sizeof id);
            auto it = handles.find(id);
            if (it == handles.end())
                return deny();
            h = it->second.get();
            p = h->path;
        } else if (msg->filename) {
            errno = EACCES;
            if (!resolve(roots, msg->filename, p))
                return failure(msg);
        }
        switch (msg->type) {
        case SSH_FXP_REALPATH: {
            if (!metadata(p, st))
                return failure(msg);
            QByteArray name = "/";
            if (p.root)
                name += p.root->name;
            if (p.relative != ".")
                name += '/' + p.relative;
            auto attr = attributes(st, p.root && p.root->writable);
            return sftp_reply_name(msg, name.constData(), &attr);
        }
        case SSH_FXP_STAT:
        case SSH_FXP_LSTAT:
        case SSH_FXP_FSTAT: {
            if (h && h->fd() >= 0) {
                if (fstat(h->fd(), &st))
                    return failure(msg);
            } else if (!metadata(p, st))
                return failure(msg);
            auto attr = attributes(st, p.root && p.root->writable);
            return sftp_reply_attr(msg, &attr);
        }
        case SSH_FXP_OPENDIR: {
            auto handle = std::make_unique<Handle>();
            handle->path = p;
            if (p.root) {
                auto fd = openRelative(p.root->directory.fd, p.relative, O_DIRECTORY | O_RDONLY);
                if (fd.fd < 0 || !(handle->dir = fdopendir(fd.fd)))
                    return failure(msg);
                fd.release();
            }
            return issue(msg, std::move(handle));
        }
        case SSH_FXP_READDIR:
            return h && (h->dir || !p.root) ? list(msg, *h) : deny();
        case SSH_FXP_OPEN:
            return openFile(msg, p);
        case SSH_FXP_READ: {
            if (!h || h->file.fd < 0)
                return deny();
            std::array<char, 65536> data;
            auto bytes = pread(h->file.fd, data.data(), std::min<size_t>(msg->len, data.size()), msg->offset);
            if (bytes < 0)
                return failure(msg);
            if (!bytes)
                return sftp_reply_status(msg, SSH_FX_EOF, "End of file");
            return sftp_reply_data(msg, data.data(), bytes);
        }
        case SSH_FXP_WRITE: {
            if (!h || h->file.fd < 0 || !p.editable() || !msg->data)
                return deny();
            auto data = static_cast<char *>(ssh_string_data(msg->data));
            size_t size = ssh_string_len(msg->data);
            for (size_t i = 0; i < size;) {
                auto n = pwrite(h->file.fd, data + i, size - i, msg->offset + i);
                if (n <= 0)
                    return failure(msg);
                i += n;
            }
            return ok();
        }
        case SSH_FXP_CLOSE:
            if (!h)
                return deny();
            handles.erase(id);
            return ok();
        case SSH_FXP_MKDIR:
        case SSH_FXP_RMDIR:
        case SSH_FXP_REMOVE:
        case SSH_FXP_RENAME:
        case SSH_FXP_EXTENDED: {
            bool replace = msg->type == SSH_FXP_EXTENDED;
            if (replace && (!msg->submessage || strcmp(msg->submessage, "posix-rename@openssh.com")))
                return unsupported();
            if (!p.editable())
                return deny();
            auto parent = p.parent();
            if (parent.fd < 0)
                return failure(msg);
            auto name = p.leaf();
            if (msg->type == SSH_FXP_MKDIR)
                return mkdirat(parent.fd, name.constData(), 0700) ? failure(msg) : ok();
            if (!metadata(p, st))
                return failure(msg);
            if (msg->type == SSH_FXP_REMOVE || msg->type == SSH_FXP_RMDIR)
                return unlinkat(parent.fd, name.constData(), msg->type == SSH_FXP_RMDIR ? AT_REMOVEDIR : 0)
                    ? failure(msg)
                    : ok();
            Path target;
            if (!resolve(roots, sftp_client_message_get_data(msg), target) || target.root != p.root
                || !target.editable())
                return deny();
            auto dest = target.parent();
            if (dest.fd < 0)
                return failure(msg);
            if (replace && !metadata(target, st) && errno != ENOENT)
                return failure(msg);
            return renameat2(parent.fd, name.constData(), dest.fd, target.leaf().constData(),
                       replace ? 0 : RENAME_NOREPLACE)
                ? failure(msg)
                : ok();
        }
        default:
            return unsupported();
        }
    }
};
}

void serveFiles(ssh_session session, ssh_channel channel, const Roots &roots)
{
    Files files(roots);
    auto sftp = sftp_server_new(session, channel);
    if (!sftp)
        return;
    // libssh's default subsystem handler serves the OS filesystem. Use the
    // explicit server API so that all requests go through our virtual root.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    if (sftp_server_init(sftp) == SSH_OK) {
#pragma GCC diagnostic pop
        while (auto msg = sftp_get_client_message(sftp)) {
            int result = files.respond(msg);
            sftp_client_message_free(msg);
            if (result != SSH_OK)
                break;
        }
    }
    sftp_server_free(sftp);
}
