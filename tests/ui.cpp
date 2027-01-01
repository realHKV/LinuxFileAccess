#include "window.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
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
    Window w([=] {
        return QList<Network> { { "wlan0", QHostAddress(screenshot ? "192.168.1.42" : "127.0.0.1"), 24 } };
    });
    w.show();
    app.processEvents();
    if (screenshot)
        return w.grab().save(argv[1]) ? 0 : 1;
    auto start = w.findChild<QPushButton *>("primary");
    auto pass = w.findChild<QLineEdit *>("accessPassword");
    if (!start || start->isEnabled() || !pass || pass->echoMode() != QLineEdit::Password)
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
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost))
        return 1;
    w.findChild<QSpinBox *>()->setValue(probe.serverPort());
    probe.close();
    start->click();
    if (start->objectName() != "stop" || !pass->isReadOnly() || !user->isReadOnly())
        return 1;
    start->click();
    if (start->objectName() != "primary" || pass->isReadOnly() || user->isReadOnly()
        || QSettings().value("username").toString() != "phone")
        return 1;
    std::cout << "UI smoke test passed\n";
}
