#include "window.h"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

int main(int argc, char **argv)
{
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", temp.path().toUtf8());
    qputenv("XDG_DATA_HOME", temp.path().toUtf8());
    QApplication app(argc, argv);
    QApplication::setApplicationName("lantern-share");
    bool screenshot = argc > 1;
    bool dark = argc > 2;
    auto palette = app.palette();
    palette.setColor(QPalette::Window, dark ? QColor("#151b20") : QColor("#ffffff"));
    app.setPalette(palette);
    if (screenshot && QString(argv[1]).contains("folders"))
        QSettings().setValue(
            "folders", QStringList { "/home/alex/Documents", "/home/alex/Music", "/home/alex/Pictures" });
    const bool dialog = screenshot && QString(argv[1]).contains("dialog");
    if (dialog) {
        if (!QDir(temp.path()).mkdir("Pictures"))
            return 1;
        QSettings().setValue("folders", QStringList { temp.filePath("Pictures") });
    }
    const Network network { "wlan0", QHostAddress("192.168.1.42"), 24 };
    Window w([=] { return QList<Network> { network }; });
    if (!screenshot || QString(argv[1]).contains("setup")) {
        int checks = 0;
        bool saved = false;
        QTimer::singleShot(60, [&] {
            auto modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!modal)
                return;
            if (screenshot)
                saved = modal->grab().save(argv[1]);
            auto retry = modal->findChild<QPushButton *>("primary");
            if (!retry) {
                modal->reject();
                return;
            }
            retry->click();
            if (modal->isVisible())
                retry->click();
        });
        if (!w.checkSetup(
                [&] { return ++checks < 3 ? QStringList { "smbd", "nmbd", "smbpasswd" } : QStringList { }; })
            || checks != 3)
            return 1;
        if (screenshot)
            return saved ? 0 : 1;
    }
    w.show();
    app.processEvents();
    auto start = w.findChild<QPushButton *>("primary");
    if (!start)
        return 1;
    if (dialog) {
        bool saved = false;
        QTimer::singleShot(80, [&] {
            auto modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (modal) {
                saved = modal->objectName() == "firewallDialog" && modal->grab().save(argv[1]);
                modal->reject();
            }
        });
        start->click();
        return saved && start->objectName() == "primary" ? 0 : 1;
    }
    if (screenshot)
        return w.grab().save(argv[1]) ? 0 : 1;
    auto name = w.findChild<QLabel *>("lanName");
    if (!name || !name->isVisible() || name->text() != "LANTERN-42"
        || !network.accepts(QHostAddress("192.168.1.2")) || network.accepts(QHostAddress("192.168.2.42")))
        return 1;
    auto pass = w.findChild<QLineEdit *>("accessPassword");
    if (start->isEnabled() || !pass || pass->echoMode() != QLineEdit::Password)
        return 1;
    QDir dir(temp.path());
    if (!dir.mkdir("Pictures"))
        return 1;
    QMimeData data;
    data.setUrls({ QUrl::fromLocalFile(dir.filePath("Pictures")) });
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    const QPointF position(20, 20);
#else
    const QPoint position(20, 20);
#endif
    QDragEnterEvent drag(position, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&w, &drag);
    QDropEvent drop({ 20, 20 }, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&w, &drop);
    if (!start->isEnabled())
        return 1;
    auto user = w.findChild<QLineEdit *>("username");
    if (!user || user->text() != "share")
        return 1;
    user->clear();
    if (start->isEnabled())
        return 1;
    user->setText("phone");
    pass->setText("short");
    if (start->isEnabled())
        return 1;
    pass->setText("only-for-testing");
    if (!start->isEnabled() || pass->isReadOnly() || user->isReadOnly())
        return 1;
    auto selected = QSettings().value("folders").toStringList();
    if (selected != QStringList { dir.filePath("Pictures") })
        return 1;
    auto modes = w.findChildren<QComboBox *>();
    if (modes.size() != 2)
        return 1;
    for (auto mode : modes) {
        if (mode->accessibleName().startsWith("Access to ")) {
            if (mode->currentText() != "Read only")
                return 1;
            mode->setCurrentIndex(1);
        }
    }
    Window next([=] { return QList<Network> { network }; });
    if (next.findChild<QLineEdit *>("accessPassword")->text() == pass->text())
        return 1;
    for (auto mode : next.findChildren<QComboBox *>())
        if (mode->accessibleName().startsWith("Access to ") && mode->currentText() != "Read only")
            return 1;
    const Folder picked { dir.filePath("Pictures") };
    if (validateFolder(picked, { }).size() || validateFolder(picked, { picked }).isEmpty())
        return 1;
    std::cout << "UI smoke test passed\n";
}
