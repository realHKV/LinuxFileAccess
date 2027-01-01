#pragma once
#include "smb.h"
#include <QTimer>
#include <QWidget>
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;

class Window : public QWidget {
    SmbSession smb;
    void startSharing();
    void stopSharing();
    void closeEvent(QCloseEvent *event) override;
    std::function<QList<Network>()> discover;
    QList<Folder> folders;
    QList<Network> networks;
    QComboBox *network;
    QLineEdit *username, *password;
    QLabel *lanName, *status, *host, *note, *heading, *accessHint;
    QPushButton *start, *add, *generate, *showPassword, *copyHost;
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
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

public:
    bool checkSetup(std::function<QStringList()> missing = SmbSession::missingPrograms);
    explicit Window(std::function<QList<Network>()> discover = localNetworks);
};
