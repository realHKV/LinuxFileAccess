#include "window.h"
#include <QDir>
#include <QFileInfo>
#include <algorithm>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSettings>
#include <QSvgRenderer>
#include <QVBoxLayout>

namespace {
struct Colors {
    QString bg, surface, text, muted, border, accent, tint, subtle, line, placeholder;
};
const Colors light { "#f6f8fa", "#ffffff", "#172837", "#576b79", "#d9e1e6", "#007569", "#eaf6f3", "#f8fbfb",
    "#b3c8c8", "#94a5af" };
const Colors dark { "#131a20", "#1b252e", "#eff5fa", "#adc0cd", "#364650", "#64debf", "#1b3235", "#202e37",
    "#476865", "#788c9a" };
Colors c;

QLabel *label(const QString &str, int size = 14, bool bold = false, QString color = { })
{
    auto l = new QLabel(str);
    l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QString("color:%1; font-size:%2px; font-weight:%3;")
            .arg(color.isEmpty() ? c.text : color)
            .arg(size)
            .arg(bold ? 650 : 400));
    return l;
}

QIcon symbol(QString name, QString color = { })
{
    static const QHash<QString, QString> shapes { { "plus", "M12 5v14M5 12h14" }, { "stop", "M6 6h12v12H6z" },
        { "play", "M6 4l13 8-13 8z" }, { "key", "M14 13a5.5 5.5 0 1 0-3-3L3 18v3h4v-3h3v-2zm2-6h.1" },
        { "eye", "M2 12q10-16 20 0-10 16-20 0M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0" },
        { "hide", "M3 3l18 18M9 5q7-2 13 7l-3 4M5 8l-3 4q6 9 14 7" },
        { "refresh", "M20 10a8 8 0 0 0-14-4L4 9m0-6v6h6M4 14a8 8 0 0 0 14 4l2-3m0 6v-6h-6" },
        { "copy", "M9 9h11v12H9zM15 6V3H4v12h2" }, { "x", "M6 6l12 12M18 6L6 18" },
        { "check", "M4 12l5 5L20 6" },
        { "folder", "M3 6q0-2 2-2h5l2 3h7q2 0 2 2v9q0 2-2 2H5q-2 0-2-2zM3 10h18" },
        { "shield", "M12 2l8 3v6q0 7-8 11-8-4-8-11V5zM8 12l3 3 5-6" },
        { "help", "M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M9 9a3 3 0 1 1 4 3q-1 .5-1 2m0 3h.01" } };
    QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
                          "<path d='%1' fill='%2' stroke='%3' stroke-width='1.9' stroke-linecap='round' "
                          "stroke-linejoin='round'/></svg>")
                      .arg(shapes.value(name), (name == "play" || name == "stop") ? color : "none",
                          color.isEmpty() ? c.muted : color);
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pix(48, 48);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    renderer.render(&painter);
    return QIcon(pix);
}

QPushButton *button(const QString &text, const QString &kind, const QString &tip = { })
{
    auto b = new QPushButton(text);
    b->setObjectName(kind);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize({ 18, 18 });
    if (!tip.isEmpty()) {
        b->setToolTip(tip);
        b->setAccessibleName(tip);
    }
    if (kind == "icon")
        b->setFixedSize(32, 32);
    return b;
}

QPushButton *iconButton(const QString &shape, const QString &tip)
{
    auto b = button({ }, "icon", tip);
    b->setIcon(symbol(shape));
    return b;
}

QWidget *panel(const QString &name)
{
    auto w = new QFrame;
    w->setObjectName(name);
    return w;
}

QLabel *art(const QString &path, int w, int h)
{
    auto l = new QLabel;
    l->setPixmap(QIcon(path).pixmap(QSize(w, h), qApp->devicePixelRatio()));
    l->setAlignment(Qt::AlignCenter);
    return l;
}

QHBoxLayout *row(int spacing = 8)
{
    auto r = new QHBoxLayout;
    r->setSpacing(spacing);
    return r;
}

QString newPassword()
{
    const QString letters = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    QString result;
    for (int i = 0; i < 14; ++i)
        result += letters.at(QRandomGenerator::system()->bounded(int(letters.size())));
    return result;
}

void message(QWidget *parent, const QString &title, const QString &text)
{
    QMessageBox dialog(QMessageBox::Information, title, "", QMessageBox::Ok, parent);
    dialog.setTextFormat(Qt::PlainText);
    dialog.setText(text);
    dialog.exec();
}

void copyText(QPushButton *b, const QString &text)
{
    QApplication::clipboard()->setText(text);
    b->setIcon(symbol("check", c.accent));
    QTimer::singleShot(1300, b, [b] { b->setIcon(symbol("copy")); });
}

QString styles()
{
    return QString(R"(
        QWidget#window { background:%1; }
        QWidget { color:%3; font-size:14px; }
        QMessageBox, QDialog#firewallDialog { background:%2; }
        QLabel { background:transparent; border:none; }
        QFrame#card, QFrame#header { background:%2; border:1px solid %5; border-radius:16px; }
        QFrame#header { border:none; border-bottom:1px solid %5; border-radius:0; }
        QFrame#drop { background:%8; border:1px dashed %9; border-radius:12px; }
        QFrame#banner { background:%7; border-radius:12px; }
        QFrame#line { background:%5; border:none; }
        QFrame#folderRow { border:none; border-bottom:1px solid %5; }
        QScrollArea, QScrollArea > QWidget > QWidget { background:transparent; border:none; }
        QPushButton { border-radius:9px; border:1px solid %5; background:%2; font-weight:600; padding:8px 14px; }
        QPushButton:hover, QPushButton#icon:hover, QPushButton#link:hover { background:%7; }
        QPushButton#primary { background:#00796b; color:white; padding:10px 18px; border:none; }
        QPushButton#primary:hover { background:#006358; }
        QPushButton#primary:disabled { background:#719c97; color:#f1f8f6; }
        QPushButton#stop { background:#bc4249; color:white; padding:10px 18px; border:none; }
        QPushButton#stop:hover { background:#a82a38; }
        QPushButton#icon, QPushButton#link { background:transparent; border:none; color:%6; padding:4px; }
        QPushButton#link { padding:8px; }
        QPushButton:focus, QComboBox:focus, QLineEdit:focus { border:2px solid #30b89f; }
        QLineEdit, QComboBox { background:%8; color:%3; padding:6px 9px; border:1px solid %5; border-radius:8px; min-height:22px; }
        QLineEdit:disabled, QComboBox:disabled:disabled { color:%4; }
        QComboBox { padding-right:26px; }
        QComboBox::drop-down { border:none; width:25px; }
        QComboBox::down-arrow { image:url(:/chevron.svg); width:13px; height:13px; }
        QComboBox QAbstractItemView { color:%3; background:%2; selection-background-color:#00796b; selection-color:white; }
        QToolTip { color:%3; background:%2; border:1px solid %5; padding:6px; }
    )")
        .arg(c.bg, c.surface, c.text, c.muted, c.border, c.accent, c.tint, c.subtle, c.line);
}
}

Window::Window(std::function<QList<Network>()> discover)
    : discover(std::move(discover))
{
    c = palette().window().color().lightness() < 128 ? dark : light;
    setObjectName("window");
    setWindowTitle("Lantern Share");
    setMinimumHeight(620);
    setStyleSheet(styles());
    setAcceptDrops(true);
    resize(950, 658);
    auto outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto header = panel("header");
    auto top = new QHBoxLayout(header);
    top->setContentsMargins(28, 18, 28, 18);
    top->setSpacing(12);
    top->addWidget(art(":/lantern-share.svg", 38, 38));
    top->addWidget(label("Lantern Share", 22, true));
    top->addStretch();
    status = label("", 14, true, c.muted);
    top->addWidget(status);
    top->addSpacing(6);
    start = button(" Start sharing", "primary");
    start->setIcon(symbol("play", "white"));
    start->setMinimumWidth(160);
    top->addWidget(start);
    outer->addWidget(header);

    auto body = row(20);
    body->setContentsMargins(26, 24, 26, 0);
    outer->addLayout(body, 1);
    auto left = new QVBoxLayout;
    left->setSpacing(18);
    body->addLayout(left, 3);

    auto card = panel("card");
    card->setMinimumWidth(450);
    auto f = new QVBoxLayout(card);
    f->setContentsMargins(22, 18, 22, 22);
    f->setSpacing(14);
    auto title = row();
    heading = label("Shared folders", 18, true);
    title->addWidget(heading);
    title->addStretch();
    add = button(" Add folder", "add");
    add->setIcon(symbol("plus", c.accent));
    title->addWidget(add);
    f->addLayout(title);

    empty = panel("drop");
    auto drop = new QVBoxLayout(empty);
    drop->setSpacing(6);
    drop->addStretch();
    drop->addWidget(art(":/folder.svg", 156, 104));
    drop->addWidget(label("Drop folders here", 17, true), 0, Qt::AlignCenter);
    drop->addWidget(
        label("Only the folders you select will be shared.", 13, false, c.muted), 0, Qt::AlignCenter);
    drop->addSpacing(10);
    auto chooseButton = button(" Choose folder", "add");
    chooseButton->setIcon(symbol("plus", c.accent));
    drop->addWidget(chooseButton, 0, Qt::AlignCenter);
    drop->addStretch();
    f->addWidget(empty, 1);
    items = new QScrollArea;
    items->setWidgetResizable(true);
    items->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    f->addWidget(items, 1);
    left->addWidget(card, 1);

    auto security = panel("card");
    auto securityBox = new QVBoxLayout(security);
    securityBox->setContentsMargins(22, 17, 18, 18);
    securityBox->setSpacing(10);
    auto keyTitle = row();
    auto key = new QLabel;
    key->setPixmap(symbol("key", c.accent).pixmap(20));
    keyTitle->addWidget(key);
    keyTitle->addWidget(label("Access password", 17, true), 1);
    securityBox->addLayout(keyTitle);
    auto passRow = row(4);
    password = new QLineEdit(newPassword());
    password->setObjectName("accessPassword");
    password->setAccessibleName("Access password");
    password->setMaxLength(128);
    password->setEchoMode(QLineEdit::Password);
    password->setMinimumWidth(170);
    password->setStyleSheet("font-size:16px; padding:8px 10px");
    passRow->addWidget(password, 1);
    showPassword = iconButton("eye", "Show password");
    showPassword->setCheckable(true);
    generate = iconButton("refresh", "Generate a new password");
    passRow->addWidget(showPassword);
    passRow->addWidget(generate);
    securityBox->addLayout(passRow);
    accessHint = label("", 13, false, c.muted);
    accessHint->setWordWrap(true);
    securityBox->addWidget(accessHint);
    left->addWidget(security);

    auto right = panel("card");
    right->setMinimumWidth(338);
    body->addWidget(right, 2);
    auto details = new QVBoxLayout(right);
    details->setContentsMargins(20, 20, 20, 16);
    details->setSpacing(11);
    auto banner = panel("banner");
    auto image = new QVBoxLayout(banner);
    image->setContentsMargins(0, 6, 0, 6);
    image->addWidget(art(":/devices.svg", 260, 115));
    details->addWidget(banner);
    details->addSpacing(2);
    details->addWidget(label("Connect a device", 18, true));
    auto intro = label(
        "In your device’s file explorer, open LAN / SMB and scan for the PC name below.", 14, false, c.muted);
    intro->setWordWrap(true);
    details->addWidget(intro);
    details->addStretch();
    auto form = new QGridLayout;
    form->setHorizontalSpacing(8);
    form->setVerticalSpacing(12);
    form->setColumnStretch(1, 1);
    form->addWidget(label("Network", 14, false, c.muted), 0, 0);
    form->addWidget(label("PC name", 14, false, c.muted), 1, 0);
    form->addWidget(label("Address", 14, false, c.muted), 2, 0);
    form->addWidget(label("Username", 14, false, c.muted), 3, 0);
    network = new QComboBox;
    network->setAccessibleName("Local network");
    network->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    network->setMinimumWidth(155);
    network->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    form->addWidget(network, 0, 1, 1, 2);
    host = label("", 15, true);
    host->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addWidget(host, 2, 1);
    copyHost = iconButton("copy", "Copy host address");
    form->addWidget(copyHost, 2, 2);
    lanName = label("", 16, true, c.accent);
    lanName->setObjectName("lanName");
    lanName->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addWidget(lanName, 1, 1, 1, 2);
    username = new QLineEdit(QSettings().value("username", "share").toString());
    username->setObjectName("username");
    username->setAccessibleName("Sharing username");
    username->setPlaceholderText("Username");
    username->setToolTip("1–32 letters, digits, periods, hyphens or underscores");
    username->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[a-zA-Z0-9_.-]{1,32}"), username));
    username->setMinimumWidth(90);
    form->addWidget(username, 3, 1);
    auto copyUser = iconButton("copy", "Copy username");
    form->addWidget(copyUser, 3, 2);
    details->addLayout(form);
    details->addWidget(label("Use the access password shown on the left.", 13, false, c.muted));
    details->addStretch();
    auto helpButton = button(" Connection help", "link");
    helpButton->setIcon(symbol("help", c.accent));
    details->addWidget(helpButton, 0, Qt::AlignHCenter);
    auto footer = row();
    footer->setContentsMargins(30, 15, 30, 17);
    auto shield = new QLabel;
    shield->setPixmap(symbol("shield", c.accent).pixmap(18));
    footer->addWidget(shield);
    note = label("", 13, false, c.muted);
    note->setWordWrap(true);
    footer->addWidget(note, 1);
    outer->addLayout(footer);

    connect(start, &QPushButton::clicked, this, &Window::toggle);
    connect(chooseButton, &QPushButton::clicked, this, &Window::choose);
    connect(add, &QPushButton::clicked, this, &Window::choose);
    connect(showPassword, &QPushButton::toggled, this, [this](bool show) {
        password->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
        showPassword->setIcon(symbol(show ? "hide" : "eye"));
        showPassword->setToolTip(show ? "Hide password" : "Show password");
        showPassword->setAccessibleName(showPassword->toolTip());
    });
    connect(generate, &QPushButton::clicked, this, [this] {
        password->setText(newPassword());
        showPassword->setChecked(true);
    });
    connect(copyHost, &QPushButton::clicked, this, [this] { copyText(copyHost, host->text()); });
    connect(
        copyUser, &QPushButton::clicked, this, [this, copyUser] { copyText(copyUser, username->text()); });
    connect(helpButton, &QPushButton::clicked, this, &Window::help);
    connect(username, &QLineEdit::textChanged, this, &Window::refreshState);
    connect(password, &QLineEdit::textChanged, this, &Window::refreshState);
    connect(network, &QComboBox::currentIndexChanged, this, &Window::refreshState);
    smb.changed = [this](const QString &error) {
        renderFolders();
        if (!error.isEmpty())
            message(this, "LAN sharing", error);
    };
    connect(&timer, &QTimer::timeout, this, &Window::refreshNetworks);
    for (auto path : QSettings().value("folders").toStringList())
        folders.append({ path });
    renderFolders();
    refreshNetworks();
    timer.start(2000);
}

bool Window::checkSetup(std::function<QStringList()> missing)
{
    auto programs = missing();
    if (programs.isEmpty())
        return true;

    QDialog dialog(this);
    dialog.setObjectName("firewallDialog");
    dialog.setWindowTitle("Lantern Share · Setup");
    dialog.setMinimumWidth(548);
    auto box = new QVBoxLayout(&dialog);
    box->setContentsMargins(24, 24, 24, 24);
    box->setSpacing(14);
    box->addWidget(label("Set up LAN sharing", 21, true));
    auto paragraph = [&](const QString &text) {
        auto l = label(text, 14, false, c.muted);
        l->setWordWrap(true);
        l->setMinimumHeight(l->heightForWidth(dialog.minimumWidth() - 48));
        box->addWidget(l);
        return l;
    };
    paragraph("Lantern Share needs Samba to share folders, Python 3 to manage the session and PolicyKit to "
              "ask for administrator access.");
    auto list = paragraph("Missing programs: " + programs.join(", "));
    QString command;
    if (QFileInfo("/usr/bin/apt-get").isExecutable())
        command = "sudo apt install samba samba-common-bin python3 pkexec";
    else if (QFileInfo("/usr/bin/pacman").isExecutable())
        command = "sudo pacman -S --needed samba python polkit";
    else if (QFileInfo("/usr/bin/dnf").isExecutable())
        command = "sudo dnf install samba samba-common-tools python3 polkit";
    if (!command.isEmpty()) {
        paragraph("Run this command in a terminal, then click Check again.");
        auto line = new QLineEdit(command);
        line->setReadOnly(true);
        line->setCursorPosition(0);
        line->setAccessibleName("Install command");
        line->setStyleSheet("font-family:monospace;font-size:12px");
        auto copy = iconButton("copy", "Copy install command");
        connect(copy, &QPushButton::clicked, &dialog, [copy, command] { copyText(copy, command); });
        auto actions = row();
        actions->addWidget(line, 1);
        actions->addWidget(copy);
        box->addLayout(actions);
    } else {
        paragraph(
            "Install the missing programs with your distribution’s package manager, then click Check again.");
    }
    paragraph("Lantern Share starts its own Samba session. Some installers start a system server "
              "automatically. If the port is busy, check your existing services first.");
    auto actions = row();
    actions->addStretch();
    auto quit = button("Quit", "add");
    auto retry = button("Check again", "primary");
    actions->addWidget(quit);
    actions->addWidget(retry);
    box->addLayout(actions);
    connect(quit, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(retry, &QPushButton::clicked, &dialog, [&] {
        programs = missing();
        if (programs.isEmpty())
            dialog.accept();
        else
            list->setText("Still missing: " + programs.join(", "));
    });
    dialog.ensurePolished();
    dialog.setMinimumHeight(box->totalHeightForWidth(dialog.minimumWidth()));
    return dialog.exec() == QDialog::Accepted;
}

void Window::choose()
{
    auto path = QFileDialog::getExistingDirectory(this, "Choose a folder to share", QDir::homePath());
    if (!path.isEmpty())
        addFolders({ path });
}

void Window::dragEnterEvent(QDragEnterEvent *event)
{
    if (!smb.running() && event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void Window::dropEvent(QDropEvent *event)
{
    if (smb.running())
        return;
    QStringList paths;
    for (auto url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths << url.toLocalFile();
    }
    if (paths.isEmpty())
        return;
    event->setDropAction(Qt::CopyAction);
    event->accept();
    addFolders(paths);
}

void Window::addFolders(const QStringList &paths)
{
    for (const auto &path : paths) {
        Folder folder { QFileInfo(path).canonicalFilePath() };
        const auto error = validateFolder(folder, folders);
        if (!error.isEmpty())
            message(this, "Can’t add folder", path + "\n\n" + error);
        else
            folders.append(folder);
    }
    renderFolders();
}

void Window::renderFolders()
{
    bool live = smb.running();
    add->setVisible(!folders.isEmpty() && !live);
    heading->setText(
        folders.isEmpty() ? "Shared folders" : QString("Shared folders  ·  %1").arg(folders.size()));
    empty->setVisible(folders.isEmpty());
    items->setVisible(!folders.isEmpty());
    if (auto old = items->takeWidget())
        old->deleteLater();
    auto content = new QWidget;
    auto list = new QVBoxLayout(content);
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(0);
    QStringList paths;
    for (int i = 0; i < folders.size(); ++i) {
        const auto &folder = folders.at(i);
        paths << folder.path;
        auto line = panel("folderRow");
        auto layout = new QHBoxLayout(line);
        layout->setContentsMargins(0, 13, 0, 13);
        layout->setSpacing(9);
        auto icon = new QLabel;
        icon->setPixmap(symbol("folder", c.accent).pixmap(24));
        layout->addWidget(icon);
        auto texts = new QVBoxLayout;
        texts->setSpacing(4);
        auto name = label("", 15, true);
        name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto path = label("", 12, false, c.muted);
        path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        name->setText(name->fontMetrics().elidedText(folder.name(), Qt::ElideMiddle, 185));
        path->setText(path->fontMetrics().elidedText(folder.path, Qt::ElideMiddle, 185));
        name->setToolTip(folder.path.toHtmlEscaped());
        path->setToolTip(folder.path.toHtmlEscaped());
        texts->addWidget(name);
        texts->addWidget(path);
        layout->addLayout(texts, 1);
        auto mode = new QComboBox;
        mode->setMinimumWidth(137);
        mode->setAccessibleName("Access to " + folder.name());
        mode->addItems({ "Read only", "Read & write" });
        mode->setCurrentIndex(folder.writable ? 1 : 0);
        mode->setEnabled(!live);
        layout->addWidget(mode);
        connect(mode, &QComboBox::currentIndexChanged, this, [this, i](int value) {
            folders[i].writable = value == 1;
            refreshState();
        });
        if (!live) {
            auto remove = iconButton("x", "Stop including " + folder.name());
            layout->addWidget(remove);
            connect(remove, &QPushButton::clicked, this, [this, i] {
                folders.removeAt(i);
                renderFolders();
            });
        }
        list->addWidget(line);
    }
    QSettings().setValue("folders", paths);
    list->addStretch();
    items->setWidget(content);
    refreshState();
}

void Window::refreshNetworks()
{
    auto available = discover();
    bool lost = false;
    if (networks != available || !network->count()) {
        auto previous = networks.value(network->currentIndex());
        int index = available.indexOf(previous);
        if (smb.running() && index == -1) {
            stopSharing();
            lost = true;
        }
        networks = available;
        QSignalBlocker blocker(network);
        network->clear();
        if (networks.isEmpty())
            network->addItem("No local network");
        for (auto &net : networks) {
            const bool multiple = std::count_if(networks.begin(), networks.end(), [&](const Network &n) {
                return n.interface == net.interface;
            }) > 1;
            network->addItem(multiple ? net.address.toString() : net.interface);
            network->setItemData(
                network->count() - 1, net.interface + " · " + net.address.toString(), Qt::ToolTipRole);
        }
        network->setCurrentIndex(std::max(0, index));
    }
    if (lost) {
        renderFolders();
        message(this, "Sharing stopped",
            "The selected network is no longer available. Check the address before starting again.");
    }
    refreshState();
}

void Window::refreshState()
{
    bool live = smb.running();
    bool valid = password->text().size() >= 10 && !password->text().trimmed().isEmpty();
    const auto net = networks.value(network->currentIndex());
    lanName->setText(SmbSession::lanName(net));
    host->setText(net.address.isNull() ? "Unavailable" : net.address.toString());
    copyHost->setEnabled(!net.address.isNull());
    network->setEnabled(!live && !networks.isEmpty());
    username->setReadOnly(live);
    password->setReadOnly(live);
    generate->setEnabled(!live);
    accessHint->setText(live ? "Stop sharing to change your login or folders."
            : valid          ? "Use this password or set your own. It resets when you quit."
                             : "Enter a password with at least 10 characters.");
    start->setEnabled(
        live || (!folders.isEmpty() && username->hasAcceptableInput() && valid && !net.address.isNull()));
    status->setText(smb.running() && !smb.ready() ? "●  Starting SMB"
            : live                                ? "●  Sharing on"
                                                  : "●  Sharing off");
    status->setStyleSheet("font-weight:600; color:" + (live ? c.accent : c.muted));
    auto kind = live ? "stop" : "primary";
    if (start->objectName() != kind) {
        start->setObjectName(kind);
        start->setText(live ? " Stop sharing" : " Start sharing");
        start->setIcon(symbol(live ? "stop" : "play", "white"));
        start->style()->unpolish(start);
        start->style()->polish(start);
    }
    if (smb.running()) {
        note->setText(smb.ready() ? "LAN discovery is on  ·  Look for " + lanName->text()
                    + " under LAN / SMB. Closing this window ends sharing."
                                  : "Waiting for desktop authorization and Samba startup…");
    } else if (networks.isEmpty())
        note->setText("Connect to a private Wi-Fi or Ethernet network to start sharing.");
    else if (std::any_of(folders.begin(), folders.end(), [](auto &f) { return f.writable; }))
        note->setText("Read & write lets connected devices add, change and delete files in those folders.");
    else
        note->setText("Trusted LAN only   ·   Password required   ·   New folders are read-only");
}

void Window::toggle()
{
    if (smb.running())
        stopSharing();
    else
        startSharing();
    renderFolders();
}

void Window::help()
{
    message(this, "Connect a device",
        "1. Connect both devices to the same trusted local network. Select folders, start sharing and "
        "approve the system prompt.\n\n"
        "2. Open LAN or SMB in your device’s file explorer. Scan and select "
            + lanName->text()
            + ". Some file explorers show the address instead.\n\n"
              "3. Sign in as a registered user with the username and access password from Lantern Share. "
              "Leave the domain blank. Each folder appears as a separate share.\n\n"
              "Can’t find this PC? Add the server manually using smb://"
            + host->text()
            + " on port 445. Check network permissions, firewall rules and Wi-Fi isolation. Use SMB 2 or 3.");
}

void Window::stopSharing()
{
    const auto error = smb.stop();
    if (!error.isEmpty())
        message(this, "LAN sharing", error);
}

void Window::closeEvent(QCloseEvent *event)
{
    stopSharing();
    event->accept();
}

void Window::startSharing()
{
    auto error = SmbSession::check(folders, username->text());
    if (!error.isEmpty()) {
        message(this, "LAN sharing", error);
        return;
    }
    const auto net = networks.value(network->currentIndex());
    const auto address = net.address.toString();
    const auto networkRange = QHostAddress::parseSubnet(address + "/" + QString::number(net.prefix));
    if (net.address.isLoopback() || !net.accepts(net.address) || !net.accepts(networkRange.first)) {
        message(this, "LAN sharing", "Choose a private Wi-Fi or Ethernet network.");
        return;
    }

    QDialog dialog(this);
    const auto subnet = networkRange.first.toString() + "/" + QString::number(net.prefix);
    dialog.setWindowTitle("Lantern Share · LAN / SMB");
    dialog.setObjectName("firewallDialog");
    dialog.setMinimumWidth(552);
    auto box = new QVBoxLayout(&dialog);
    box->setContentsMargins(24, 22, 24, 22);
    box->setSpacing(12);
    auto paragraph = [&](QString text) {
        auto l = label(text, 14, false, c.muted);
        l->setWordWrap(true);
        l->setMinimumHeight(l->heightForWidth(dialog.minimumWidth() - 48));
        box->addWidget(l);
    };
    box->addWidget(label("Make " + lanName->text() + " discoverable?", 19, true));
    paragraph("Devices on " + subnet
        + " can find this PC. Sign in with your Lantern Share credentials. Use a trusted network because SMB "
          "2 transfers can be unencrypted.");
    box->addWidget(label("Why administrator access is needed", 15, true));
    paragraph("Python 3 starts a private Samba session on TCP 445 for files and UDP 137–138 for discovery. "
              "It mounts your selected folders privately and creates a temporary login. Your system Samba "
              "settings stay unchanged.");
    QFile config("/etc/ufw/ufw.conf");
    const bool ufw = config.open(QIODevice::ReadOnly) && config.readAll().split('\n').contains("ENABLED=yes");
    auto allow = new QCheckBox("Temporarily allow LAN / SMB through UFW");
    allow->setVisible(ufw);
    QFile rules("/etc/ufw/user.rules");
    const auto saved = ufw && rules.open(QIODevice::ReadOnly) ? rules.readAll() : QByteArray();
    const bool cifs = saved.contains("-A ufw-user-input -p udp -m multiport --dports 137,138 -j ACCEPT")
        && (saved.contains("-A ufw-user-input -p tcp -m multiport --dports 139,445 -j ACCEPT")
            || saved.contains("-A ufw-user-input -p tcp --dport 445 -j ACCEPT"));
    allow->setChecked(ufw && !cifs);
    box->addWidget(allow);
    if (ufw) {
        if (cifs)
            paragraph("UFW already lists SMB rules. You can leave this unchecked.");
        paragraph("Optional rules cover " + subnet + " on "
            + net.interface + ". Stopping or closing removes these rules and stops Samba.");
    } else
        paragraph("Stop sharing or close the app to stop Samba. If your firewall blocks discovery, allow the "
                  "listed ports from your local network.");
    auto view = new QPlainTextEdit;
    view->setReadOnly(true);
    view->setFixedHeight(114);
    view->setStyleSheet("background:" + c.subtle + ";border:1px solid " + c.border
        + ";border-radius:8px;padding:6px;font-family:monospace;font-size:12px;");
    auto describe = [&] {
        QString text = "pkexec /usr/bin/python3 -I -S -c <built-in helper>\n"
                       "smbpasswd -c <session>/smb.conf -s -a <desktop user>\n"
                       "smbd -F --no-process-group -s <session>/smb.conf\n"
                       "nmbd -F --no-process-group -s <session>/smb.conf";
        if (allow->isChecked())
            text += "\niptables -A ufw-user-input on " + net.interface + " from " + subnet + " to " + address
                + " TCP 445 and UDP 137,138 including UDP broadcasts. Remove with -D at exit.";
        view->setPlainText(text);
    };
    connect(allow, &QCheckBox::toggled, &dialog, describe);
    describe();
    box->addWidget(view);
    auto buttons = row();
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addStretch();
    auto cancel = button("Cancel", "add");
    auto launch = button("Start LAN sharing", "primary");
    buttons->addWidget(cancel);
    buttons->addWidget(launch);
    box->addLayout(buttons);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(launch, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.ensurePolished();
    dialog.setMinimumHeight(box->totalHeightForWidth(dialog.minimumWidth()));
    if (dialog.exec() != QDialog::Accepted || networks.value(network->currentIndex()) != net)
        return;
    QSettings().setValue("username", username->text());
    error = smb.start(net, folders, username->text(), password->text(), allow->isChecked());
    if (!error.isEmpty())
        message(this, "LAN sharing", error);
}
