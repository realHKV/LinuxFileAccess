#pragma once

#include <QList>
#include <QString>
#include <memory>
#include <unistd.h>
#include <vector>

struct Folder {
    QString path;
    bool writable = false;
    QString name() const { return path.section('/', -1); }
};

// Returns a user-facing explanation on failure.
QString validateFolder(const Folder &folder, const QList<Folder> &others);

struct FileDescriptor {
    int fd;
    explicit FileDescriptor(int value = -1)
        : fd(value)
    {
    }
    ~FileDescriptor()
    {
        if (fd >= 0)
            ::close(fd);
    }
    FileDescriptor(const FileDescriptor &) = delete;
    FileDescriptor &operator=(const FileDescriptor &) = delete;
    FileDescriptor(FileDescriptor &&other) noexcept
        : fd(other.release())
    {
    }
    int release()
    {
        int value = fd;
        fd = -1;
        return value;
    }
};

struct Root {
    QByteArray name;
    FileDescriptor directory;
    bool writable;
};
using Roots = std::vector<Root>;
QString prepareRoots(const QList<Folder> &folders, Roots &roots);
void serveFiles(struct ssh_session_struct *session, struct ssh_channel_struct *channel, const Roots &roots);
