#pragma once
#include "share.h"
#include <QProcess>
#include <functional>

class SmbSession : public QObject {
public:
    static QString lanName(const Network &net);
    static QStringList missingPrograms();
    static QString check(const QList<Folder> &folders, const QString &user);
    explicit SmbSession();
    ~SmbSession() override;
    bool running() const { return process.state() != QProcess::NotRunning; }
    bool ready() const { return advertised; }
    QString start(const Network &net, const QList<Folder> &folders, const QString &user,
        const QString &password, bool firewall);
    QString stop();
    std::function<void(const QString &error)> changed;

private:
    QProcess process;
    Network selected;
    QString failure, avahiGroup;
    bool advertised = false, stopping = false;
    void readOutput();
    void registerService();
    void unregisterService();
};
