#pragma once
#include "firewall.h"
#include "server.h"
#include <QWidget>
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;

class Window : public QWidget {
    Server server;
    TemporaryAccess access;
    void stopSharing();
    void closeEvent(QCloseEvent *event) override;
    std::function<QList<Network>()> discover;
    QList<Folder> folders;
    QList<Network> networks;
    QComboBox *network;
    QSpinBox *port;
    QLineEdit *username, *password;
    QLabel *status, *host, *note, *heading, *accessHint;
    QPushButton *firewall, *start, *add, *generate, *showPassword, *copyHost;
    QScrollArea *items;
    QWidget *empty;
    QTimer timer;
    void refreshNetworks();
    void refreshState();
    void renderFolders();
    void toggle();
    void choose();
    void addFolders(const QStringList &paths);
    void help();
    void configureFirewall();
    bool changingFirewall = false;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

public:
    explicit Window(std::function<QList<Network>()> discover = localNetworks);
};
