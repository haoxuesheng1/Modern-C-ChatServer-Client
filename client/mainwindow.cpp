#include "mainwindow.h"
// 添加必要的布局和部件头文件
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QInputDialog>
#include <QMessageBox>
#include <QSettings>
#include <QDateTime>
#include <QJsonParseError>
#include <QJsonValue>
#include <QJsonArray>
#include <QListWidgetItem>
#include <QMenuBar>
#include <QStatusBar>
#include <QTimer>
#include <QCloseEvent>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("登录/注册");
    setFixedSize(300, 200);

    QVBoxLayout *layout = new QVBoxLayout(this);

    QLabel *titleLabel = new QLabel("聊天室登录", this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-size: 18px; font-weight: bold; margin-bottom: 15px;");

    userIdEdit = new QLineEdit(this);
    userIdEdit->setPlaceholderText("用户ID");

    passwordEdit = new QLineEdit(this);
    passwordEdit->setPlaceholderText("密码");
    passwordEdit->setEchoMode(QLineEdit::Password);

    loginBtn = new QPushButton("登录", this);
    registerBtn = new QPushButton("注册", this);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    btnLayout->addWidget(loginBtn);
    btnLayout->addWidget(registerBtn);

    layout->addWidget(titleLabel);
    layout->addWidget(userIdEdit);
    layout->addWidget(passwordEdit);
    layout->addLayout(btnLayout);

    connect(loginBtn, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
    connect(registerBtn, &QPushButton::clicked, this, &LoginDialog::onRegisterClicked);

    // 加载保存的登录信息
    QSettings settings;
    userIdEdit->setText(settings.value("user/id").toString());
    passwordEdit->setText(settings.value("user/password").toString());
}

LoginDialog::~LoginDialog() {}

void LoginDialog::onLoginClicked() {
    bool ok;
    int id = userIdEdit->text().toInt(&ok);
    if (!ok || id <= 0) {
        QMessageBox::warning(this, "错误", "请输入有效的用户ID");
        return;
    }

    if (passwordEdit->text().isEmpty()) {
        QMessageBox::warning(this, "错误", "请输入密码");
        return;
    }

    // 保存登录信息
    QSettings settings;
    settings.setValue("user/id", id);
    settings.setValue("user/password", passwordEdit->text());

    emit loginRequest(id, passwordEdit->text());
}

void LoginDialog::onRegisterClicked() {
    bool ok;
    // 1. 输入用户名
    QString name = QInputDialog::getText(this, "注册新用户", "用户名:", QLineEdit::Normal, "", &ok);
    if (!ok || name.isEmpty()) return;

    // 2. 弹出独立的密码输入框（新增逻辑）
    QString password = QInputDialog::getText(
        this, "注册新用户", "请输入密码:",
        QLineEdit::Password,  // 密码模式，显示*
        "", &ok
        );
    if (!ok || password.isEmpty()) {
        QMessageBox::warning(this, "错误", "请输入密码");
        return;
    }

    // 3. 确认密码（可选，增强安全性）
    QString confirmPassword = QInputDialog::getText(
        this, "注册新用户", "请确认密码:",
        QLineEdit::Password,
        "", &ok
        );
    if (!ok || confirmPassword != password) {
        QMessageBox::warning(this, "错误", "两次输入的密码不一致");
        return;
    }

    // 4. 发送注册请求（使用新输入的密码）
    emit registerRequest(name, password);
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), currentUser(nullptr) {
    setWindowTitle("聊天室");
    setMinimumSize(800, 600);

    createMenus();
    createStatusBar();
    createMainWidgets();

    connect(&socket, &QTcpSocket::connected, this, &MainWindow::onConnected);
    connect(&socket, &QTcpSocket::disconnected, this, &MainWindow::onDisconnected);
    connect(&socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
            this, &MainWindow::onSocketError);
    connect(&socket, &QTcpSocket::readyRead, this, &MainWindow::onReadyRead);

    // 尝试连接服务器
    connectToServer();
    // 初始状态隐藏
    this->hide();

}

MainWindow::~MainWindow() {
    delete currentUser;
}

void MainWindow::setUser(User *user) {
    // 先判断是否为同一个用户，避免释放后使用
    if (currentUser == user) return;

    if (currentUser) {
        delete currentUser;
        currentUser = nullptr; // 避免悬空指针
    }
    currentUser = user;

    // 确保user指针有效再使用
    if (user) {
        setWindowTitle(QString("聊天室 - %1 (ID: %2)").arg(user->getName()).arg(user->getId()));
        statusBar()->showMessage(QString("已登录 - 用户: %1").arg(user->getName()));
    }
}

void MainWindow::setFriends(const QVector<User> &friends) {
    friendList->clear();
    friendListData.clear(); // 清空旧数据
    for (const User &friendUser : friends) {
        QString statusIcon = friendUser.getState() == "online" ? "🟢" : "⚪";
        friendList->addItem(QString("%1 %2 (ID: %3)").arg(statusIcon, friendUser.getName()).arg(friendUser.getId()));
        // 存储好友数据
        friendListData[friendUser.getId()] = friendUser.getName();
    }
}

void MainWindow::setGroups(const QVector<Group> &groups) {
    groupList->clear();
    for (const Group &group : groups) {
        groupList->addItem(QString("👥 %1 (ID: %2)").arg(group.getName()).arg(group.getId()));
        // 同时更新 groupMap
        groupMap[group.getId()] = group.getName();
    }
}

void MainWindow::connectToServer() {
    statusBar()->showMessage("正在连接服务器...");
    socket.connectToHost("127.0.0.1", 6000);
}

void MainWindow::sendMessage(int msgType, const QJsonObject &data) {
    if (socket.state() != QTcpSocket::ConnectedState) {
        QMessageBox::warning(this, "错误", "未连接到服务器");
        return;
    }

    QJsonObject json;
    json["msgid"] = msgType;

    // 合并数据
    for (auto it = data.begin(); it != data.end(); ++it) {
        json[it.key()] = it.value();
    }

    QJsonDocument doc(json);
    QByteArray jsonData = doc.toJson(QJsonDocument::Compact) + '\0';
    socket.write(jsonData);
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (currentUser) {
        // 发送注销消息
        QJsonObject data;
        data["id"] = currentUser->getId();
        sendMessage(LOGINOUT_MSG, data);
    }
    event->accept();
}

void MainWindow::onConnected() {
    statusBar()->showMessage("已连接到服务器");
}

void MainWindow::onDisconnected() {
    statusBar()->showMessage("与服务器断开连接");
    QTimer::singleShot(3000, this, &MainWindow::connectToServer);
}

void MainWindow::onSocketError(QAbstractSocket::SocketError error) {
    statusBar()->showMessage(QString("网络错误: %1").arg(socket.errorString()));
    if (socket.state() != QTcpSocket::ConnectedState) {
        QTimer::singleShot(5000, this, &MainWindow::connectToServer);
    }
}

void MainWindow::onReadyRead() {
    qDebug() << "有数据可读，可用字节数:" << socket.bytesAvailable();
    while (socket.canReadLine()) {
        QByteArray data = socket.readLine().trimmed();
        qDebug() << "收到服务器数据:" << data;
        if (data.isEmpty()) continue;

        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(data, &error);
        if (error.error != QJsonParseError::NoError) {
            qWarning() << "JSON parse error:" << error.errorString();
            continue;
        }

        processMessage(doc.object());
    }
    // 添加额外的数据读取（非行模式）
    if (socket.bytesAvailable() > 0) {
        QByteArray extraData = socket.readAll();
        qDebug() << "收到额外数据（非行模式）:" << extraData;
    }
}

void MainWindow::onFriendListDoubleClicked(QListWidgetItem *item) {
    QString text = item->text();
    int start = text.lastIndexOf("ID:") + 3;
    int end = text.indexOf(")", start);
    if (start < 0 || end < 0) return;

    bool ok;
    int friendId = text.mid(start, end - start).trimmed().toInt(&ok);
    if (!ok || friendId <= 0) return;

    openChatTab(friendId, text.split(" ")[1]);
}

void MainWindow::onGroupListDoubleClicked(QListWidgetItem *item) {
    QString text = item->text();
    int start = text.lastIndexOf("ID:") + 3;
    int end = text.indexOf(")", start);
    if (start < 0 || end < 0) return;

    bool ok;
    int groupId = text.mid(start, end - start).trimmed().toInt(&ok);
    if (!ok || groupId <= 0) return;

    openGroupChatTab(groupId, text.split(" ")[1]);
}

void MainWindow::onSendMessage() {
    if (chatTabs->currentWidget() == nullptr) {
        QMessageBox::warning(this, "错误", "请先双击好友或群组打开聊天窗口");
        return;
    }

    QString message = messageInput->toPlainText().trimmed();
    if (message.isEmpty()) {
        QMessageBox::information(this, "提示", "消息内容不能为空");
        return;
    }

    QVariant data = chatTabs->currentWidget()->property("chatInfo");
    if (!data.isValid()) {
        QMessageBox::warning(this, "错误", "请先选择聊天对象");
        return;
    }

    QJsonObject chatInfo = data.toJsonObject();
    int chatType = chatInfo["type"].toInt();
    int targetId = chatInfo["id"].toInt();

    if (chatType == 1) {
        sendChatMessage(targetId, message);
        appendMessage(currentUser->getId(), currentUser->getName(), message, "", targetId);
    } else if (chatType == 2) {
        sendGroupMessage(targetId, message);
        appendGroupMessage(currentUser->getId(), currentUser->getName(), message, targetId);
    }

    messageInput->clear();
}

void MainWindow::onAddFriend() {
    bool ok;
    int friendId = QInputDialog::getInt(this, "添加好友", "输入好友ID:", 0, 1, 1000000, 1, &ok);
    if (!ok) return;

    QJsonObject data;
    data["id"] = currentUser->getId();
    data["friendid"] = friendId;
    sendMessage(ADD_FRIEND_MSG, data);
}

void MainWindow::onCreateGroup() {
    bool ok;
    QString groupName = QInputDialog::getText(this, "创建群组", "群组名称:", QLineEdit::Normal, "", &ok);
    if (!ok || groupName.isEmpty()) return;

    QString groupDesc = QInputDialog::getText(this, "创建群组", "群组描述:", QLineEdit::Normal, "", &ok);
    if (!ok) return;

    QJsonObject data;
    data["id"] = currentUser->getId();
    data["groupname"] = groupName;
    data["groupdesc"] = groupDesc;
    sendMessage(CREATE_GROUP_MSG, data);
}

void MainWindow::onJoinGroup() {
    bool ok;
    int groupId = QInputDialog::getInt(this, "加入群组", "输入群组ID:", 0, 1, 1000000, 1, &ok);
    if (!ok) return;

    QJsonObject data;
    data["id"] = currentUser->getId();
    data["groupid"] = groupId;
    sendMessage(ADD_GROUP_MSG, data);
}

void MainWindow::onLogout() {
    if (currentUser) {
        QJsonObject data;
        data["id"] = currentUser->getId();
        sendMessage(LOGINOUT_MSG, data);
    }
    close();
}

// 实现发起新聊天的槽函数
void MainWindow::onStartNewChat() {
    bool ok;
    int userId = QInputDialog::getInt(
        this,
        "发起新聊天",
        "输入用户ID:",
        0,  // 默认值
        1,  // 最小值
        1000000,  // 最大值
        1,  // 步长
        &ok
        );

    if (!ok || userId <= 0) return;

    // 打开与指定用户的聊天
    openChatWithUser(userId);
}

// 打开与指定用户的聊天
void MainWindow::openChatWithUser(int userId) {
    // 检查是否已经是好友
    QString userName;
    if (friendListData.contains(userId)) {
        userName = friendListData[userId];
    } else {
        // 如果不是好友，显示"用户ID"
        userName = QString("用户 %1").arg(userId);
    }

    // 打开聊天标签页
    openChatTab(userId, userName);

    // 可选：发送查询用户信息的请求
    QJsonObject data;
    data["id"] = userId;
    sendMessage(QUERY_USER_INFO, data); // 需要定义QUERY_USER_INFO消息类型
}


void MainWindow::createMenus() {
    QMenu *fileMenu = menuBar()->addMenu("文件(&F)");
    QAction *logoutAction = fileMenu->addAction("注销(&L)");
    QAction *exitAction = fileMenu->addAction("退出(&X)");

    QMenu *friendMenu = menuBar()->addMenu("好友(&F)");
    QAction *addFriendAction = friendMenu->addAction("添加好友(&A)");

    QMenu *groupMenu = menuBar()->addMenu("群组(&G)");
    QAction *createGroupAction = groupMenu->addAction("创建群组(&C)");
    QAction *joinGroupAction = groupMenu->addAction("加入群组(&J)");

    QMenu *chatMenu = menuBar()->addMenu("聊天(&C)");
    QAction *newChatAction = chatMenu->addAction("发起新聊天(&N)");
    connect(newChatAction, &QAction::triggered, this, &MainWindow::onStartNewChat);

    connect(logoutAction, &QAction::triggered, this, &MainWindow::onLogout);
    connect(exitAction, &QAction::triggered, this, &QMainWindow::close);
    connect(addFriendAction, &QAction::triggered, this, &MainWindow::onAddFriend);
    connect(createGroupAction, &QAction::triggered, this, &MainWindow::onCreateGroup);
    connect(joinGroupAction, &QAction::triggered, this, &MainWindow::onJoinGroup);
}

void MainWindow::createStatusBar() {
    statusBar()->showMessage("准备连接服务器...");
}

void MainWindow::createMainWidgets() {
    QWidget *centralWidget = new QWidget(this);
    QHBoxLayout *mainLayout = new QHBoxLayout(centralWidget);

    // 左侧面板 (好友列表和群组列表)
    QWidget *leftPanel = new QWidget;
    QVBoxLayout *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);

    // 添加新聊天输入框
    QHBoxLayout *newChatLayout = new QHBoxLayout;
    QLineEdit *userIdInput = new QLineEdit;
    userIdInput->setPlaceholderText("输入用户ID");
    userIdInput->setValidator(new QIntValidator(1, 1000000, this));

    QPushButton *startChatBtn = new QPushButton("发起聊天");
    startChatBtn->setFixedWidth(80);

    newChatLayout->addWidget(userIdInput);
    newChatLayout->addWidget(startChatBtn);

    // 连接按钮信号
    connect(startChatBtn, &QPushButton::clicked, [this, userIdInput](){
        bool ok;
        int userId = userIdInput->text().toInt(&ok);
        if (ok && userId > 0) {
            openChatWithUser(userId);
            userIdInput->clear();
        }
    });

    // 按Enter键也可以触发
    connect(userIdInput, &QLineEdit::returnPressed, startChatBtn, &QPushButton::click);

    // 添加到左侧布局
    leftLayout->addLayout(newChatLayout);
    leftLayout->addSpacing(10);

    QLabel *friendLabel = new QLabel("好友列表");
    friendList = new QListWidget;
    friendList->setStyleSheet("QListWidget { border: none; }");
    connect(friendList, &QListWidget::itemDoubleClicked, this, &MainWindow::onFriendListDoubleClicked);

    QLabel *groupLabel = new QLabel("群组列表");
    groupList = new QListWidget;
    groupList->setStyleSheet("QListWidget { border: none; }");
    connect(groupList, &QListWidget::itemDoubleClicked, this, &MainWindow::onGroupListDoubleClicked);

    leftLayout->addWidget(friendLabel);
    leftLayout->addWidget(friendList);
    leftLayout->addWidget(groupLabel);
    leftLayout->addWidget(groupList);

    // 右侧聊天区域
    chatTabs = new QTabWidget;
    chatTabs->setTabsClosable(true);
    connect(chatTabs, &QTabWidget::tabCloseRequested, this, [this](int index){
        chatTabs->removeTab(index);
    });

    // 消息输入和发送区域
    QWidget *messageWidget = new QWidget;
    QVBoxLayout *messageLayout = new QVBoxLayout(messageWidget);

    messageInput = new QTextEdit;
    messageInput->setMaximumHeight(100);
    messageInput->setPlaceholderText("输入消息...");

    QPushButton *sendButton = new QPushButton("发送");
    sendButton->setFixedWidth(80);
    connect(sendButton, &QPushButton::clicked, this, &MainWindow::onSendMessage);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    buttonLayout->addWidget(sendButton);

    messageLayout->addWidget(messageInput);
    messageLayout->addLayout(buttonLayout);

    // 主布局
    mainLayout->addWidget(leftPanel, 1);
    mainLayout->addWidget(chatTabs, 3);
    mainLayout->addWidget(messageWidget, 1);

    setCentralWidget(centralWidget);

    // 使用QTextEdit的textChanged信号结合事件过滤器实现Enter发送（QTextEdit无returnPressed信号）
    messageInput->installEventFilter(this);
}

// 额外添加事件过滤器（在MainWindow类中实现，用于处理Enter键）
bool MainWindow::eventFilter(QObject *obj, QEvent *event) {
    if (obj == messageInput && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            if (keyEvent->modifiers() & Qt::ShiftModifier) {
                // Shift+Enter：换行
                return false; // 让事件继续传递，触发默认换行
            } else {
                // 单独Enter：发送消息
                onSendMessage();
                return true; // 拦截事件，避免添加多余换行
            }
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::processMessage(const QJsonObject &json) {
    int msgType = json["msgid"].toInt();

    switch (msgType) {
    case LOGIN_MSG_ACK:
        handleLoginResponse(json);
        break;
    case REG_MSG_ACK:
        handleRegisterResponse(json);
        break;
    case ONE_CHAT_MSG:
        handleChatMessage(json);
        break;
    case GROUP_CHAT_MSG:
        handleGroupMessage(json);
        break;
    case ADD_FRIEND_MSG:
        handleAddFriendResponse(json);
        break;
    case CREATE_GROUP_MSG:
        handleCreateGroupResponse(json);
        break;
    case ADD_GROUP_MSG:
        handleAddGroupResponse(json);
        break;
    case USER_INFO_ACK:
        handleUserInfoResponse(json);
        break;
    default:
        qWarning() << "Unknown message type:" << msgType;
    }
}

void MainWindow::handleLoginResponse(const QJsonObject &json) {
    qDebug() << "完整登录响应JSON:" << json;

    // 检查errno是否存在
    if (!json.contains("errno")) {
        qDebug() << "登录响应缺少errno字段";
        QMessageBox::critical(this, "登录失败", "服务器响应格式错误");
        return;
    }

    int errnoValue = json["errno"].toInt();
    qDebug() << "错误码:" << errnoValue;

    if (errnoValue != 0) {
        QString errmsg = json.contains("errmsg") ?
                             json["errmsg"].toString() : "未知错误";
        QMessageBox::critical(this, "登录失败", errmsg);
        return;
    }

    // 检查必要字段
    if (!json.contains("id") || !json.contains("name")) {
        qDebug() << "登录响应缺少必要字段";
        QMessageBox::critical(this, "登录失败", "服务器响应格式错误");
        return;
    }


    // 创建当前用户
    currentUser = new User;
    currentUser->setId(json["id"].toInt());
    currentUser->setName(json["name"].toString());
    setUser(currentUser);

    // 处理好友列表
    QVector<User> friends;
    QJsonArray friendArray = json["friends"].toArray();
    for (const QJsonValue &value : friendArray) {
        QJsonObject friendObj = value.toObject();
        if (friendObj.isEmpty()) {
            qDebug() << "好友信息格式错误";
            continue;
        }
        User friendUser;
        friendUser.setId(friendObj["id"].toInt());
        friendUser.setName(friendObj["name"].toString());
        friendUser.setState(friendObj["state"].toString());
        friends.append(friendUser);
    }
    setFriends(friends);

    // 处理群组列表
    QVector<Group> groups;
    QJsonArray groupArray = json["groups"].toArray();
    for (const QJsonValue &value : groupArray) {
        QJsonObject groupObj = value.toObject();
        Group group;
        group.setId(groupObj["id"].toInt());
        group.setName(groupObj["groupname"].toString());
        group.setDesc(groupObj["groupdesc"].toString());
        groups.append(group);
        // 同时更新 groupMap
        groupMap[group.getId()] = group.getName();
    }
    setGroups(groups);

    // 显示离线消息
    qDebug() << "开始处理离线消息...";
    qDebug() << "离线消息数组大小:" << json["offlinemsg"].toArray().size();
    QJsonArray offlineMsgArray = json["offlinemsg"].toArray();
    // 如果有离线消息，自动打开对应的聊天标签页
    bool hasOfflineMessages = false;
    for (const QJsonValue &value : offlineMsgArray) {
        QJsonObject msg = value.toObject();
        int msgType = msg["msgid"].toInt();

        if (msgType == ONE_CHAT_MSG) {
            qDebug() << "处理一对一消息";
            hasOfflineMessages = true;
            int fromId = msg["id"].toInt();
            QString fromName = msg["name"].toString();

            // 关键：自动打开聊天标签页
            // openChatTab(fromId, fromName);

            // 显示消息
            appendMessage(fromId, fromName, msg["msg"].toString(),
                          msg["time"].toString(), currentUser->getId());
        }
        else if (msgType == GROUP_CHAT_MSG) {
            qDebug() << "处理群聊消息";
            hasOfflineMessages = true;
            int groupId = msg["groupid"].toInt();
            QString groupName = groupMap.value(groupId, QString("群组 %1").arg(groupId));

            // 关键：自动打开群聊标签页
            openGroupChatTab(groupId, groupName);

            // 显示消息
            appendGroupMessage(msg["id"].toInt(), msg["name"].toString(),
                               msg["msg"].toString(), groupId, msg["time"].toString());
        }
    }

    // 如果没有离线消息，显示欢迎消息
    if (!hasOfflineMessages) {
        QMessageBox::information(this, "登录成功",
                                 QString("欢迎回来，%1！").arg(currentUser->getName()));
    }
    qDebug() << "登录成功，发送loginSuccess信号";
    // 发送登录成功信号
    emit loginSuccess();
}

void MainWindow::handleUserInfoResponse(const QJsonObject &json) {
    if (json["errno"].toInt() != 0) {
        QMessageBox::warning(this, "查询用户", "用户不存在: " + json["errmsg"].toString());
        return;
    }

    int userId = json["id"].toInt();
    QString userName = json["name"].toString();

    // 更新标签页标题
    for (int i = 0; i < chatTabs->count(); i++) {
        QWidget *widget = chatTabs->widget(i);
        QVariant data = widget->property("chatInfo");
        if (data.isValid()) {
            QJsonObject chatInfo = data.toJsonObject();
            if (chatInfo["type"].toInt() == 1 && chatInfo["id"].toInt() == userId) {
                // 更新标签页标题
                chatTabs->setTabText(i, QString("与 %1 聊天").arg(userName));

                // 更新存储的用户名
                if (!friendListData.contains(userId)) {
                    friendListData[userId] = userName;
                }
                break;
            }
        }
    }
}

void MainWindow::handleRegisterResponse(const QJsonObject &json) {
    if (json["errno"].toInt() != 0) {
        QMessageBox::critical(this, "注册失败", "用户名已存在");
        return;
    }

    QMessageBox::information(this, "注册成功",
                             QString("注册成功，您的用户ID为: %1\n请牢记此ID用于登录")
                                 .arg(json["id"].toInt()));
}

void MainWindow::handleChatMessage(const QJsonObject &json) {
    int fromId = json["id"].toInt();
    QString fromName = json["name"].toString();
    QString message = json["msg"].toString();
    int toId = json["toid"].toInt();
    QString time = json["time"].toString();

    // 确保消息显示在正确的标签页（发送方或接收方）
    int targetId = (fromId == currentUser->getId()) ? toId : fromId;
    appendMessage(fromId, fromName, message, time, targetId);

}

void MainWindow::handleGroupMessage(const QJsonObject &json) {
    int fromId = json["id"].toInt();
    QString fromName = json["name"].toString();
    QString message = json["msg"].toString();
    int groupId = json["groupid"].toInt();
    QString time = json["time"].toString();

    // 直接显示在群聊标签页
    appendGroupMessage(fromId, fromName, message, groupId, time);
}

void MainWindow::handleAddFriendResponse(const QJsonObject &json) {
    if (json["errno"].toInt() != 0) {
        QMessageBox::warning(this, "添加好友", "添加好友失败: " + json["errmsg"].toString());
        return;
    }

    int friendId = json["friendid"].toInt();
    QString friendName = json["friendname"].toString();

    // 添加到好友列表
    friendList->addItem(QString("🟢 %1 (ID: %2)").arg(friendName).arg(friendId));
    QMessageBox::information(this, "添加好友", QString("成功添加好友: %1 (ID: %2)").arg(friendName).arg(friendId));
}

void MainWindow::handleCreateGroupResponse(const QJsonObject &json) {
    if (json["errno"].toInt() != 0) {
        QMessageBox::warning(this, "创建群组", "创建群组失败: " + json["errmsg"].toString());
        return;
    }

    int groupId = json["groupid"].toInt();
    QString groupName = json["groupname"].toString();

    // 添加到群组列表
    groupList->addItem(QString("👥 %1 (ID: %2)").arg(groupName).arg(groupId));
    QMessageBox::information(this, "创建群组", QString("成功创建群组: %1 (ID: %2)").arg(groupName).arg(groupId));
}

void MainWindow::handleAddGroupResponse(const QJsonObject &json) {
    if (json["errno"].toInt() != 0) {
        QMessageBox::warning(this, "加入群组", "加入群组失败: " + json["errmsg"].toString());
        return;
    }

    int groupId = json["groupid"].toInt();
    QString groupName = json["groupname"].toString();

    // 添加到群组列表
    groupList->addItem(QString("👥 %1 (ID: %2)").arg(groupName).arg(groupId));
    QMessageBox::information(this, "加入群组", QString("成功加入群组: %1 (ID: %2)").arg(groupName).arg(groupId));
}

void MainWindow::openChatTab(int friendId, const QString &friendName) {
    // 检查是否已打开该聊天
    for (int i = 0; i < chatTabs->count(); i++) {
        QWidget *widget = chatTabs->widget(i);
        QVariant data = widget->property("chatInfo");
        if (data.isValid()) {
            QJsonObject chatInfo = data.toJsonObject();
            if (chatInfo["type"].toInt() == 1 && chatInfo["id"].toInt() == friendId) {
                chatTabs->setCurrentIndex(i);
                return;
            }
        }
    }

    // 创建新聊天标签页
    QTextEdit *chatView = new QTextEdit;
    chatView->setReadOnly(true);
    chatView->setStyleSheet("background-color: #f0f0f0;");

    // 为聊天区域设置独立调色板（文本为黑色）
    QPalette chatPalette = chatView->palette();
    chatPalette.setColor(QPalette::Text, Qt::black);  // 仅聊天内容用黑色
    chatView->setPalette(chatPalette);

    // 存储聊天信息
    QJsonObject chatInfo;
    chatInfo["type"] = 1; // 个人聊天
    chatInfo["id"] = friendId;
    chatInfo["name"] = friendName;
    chatView->setProperty("chatInfo", chatInfo);

    int tabIndex = chatTabs->addTab(chatView, QString("与 %1 聊天").arg(friendName));
    chatTabs->setCurrentIndex(tabIndex);
}

void MainWindow::openGroupChatTab(int groupId, const QString &groupName) {
    // 检查是否已打开该群聊
    for (int i = 0; i < chatTabs->count(); i++) {
        QWidget *widget = chatTabs->widget(i);
        QVariant data = widget->property("chatInfo");
        if (data.isValid()) {
            QJsonObject chatInfo = data.toJsonObject();
            if (chatInfo["type"].toInt() == 2 && chatInfo["id"].toInt() == groupId) {
                chatTabs->setCurrentIndex(i);
                return;
            }
        }
    }

    // 创建新群聊标签页
    QTextEdit *chatView = new QTextEdit;
    chatView->setReadOnly(true);
    chatView->setStyleSheet("background-color: #f0f0f0;");

    // 为聊天区域设置独立调色板（文本为黑色）
    QPalette chatPalette = chatView->palette();
    chatPalette.setColor(QPalette::Text, Qt::black);  // 仅聊天内容用黑色
    chatView->setPalette(chatPalette);

    // 存储聊天信息
    QJsonObject chatInfo;
    chatInfo["type"] = 2; // 群组聊天
    chatInfo["id"] = groupId;
    chatInfo["name"] = groupName;
    chatView->setProperty("chatInfo", chatInfo);

    int tabIndex = chatTabs->addTab(chatView, QString("群聊: %1").arg(groupName));
    chatTabs->setCurrentIndex(tabIndex);
}


void MainWindow::appendMessage(int fromId, const QString &fromName, const QString &message,
                               const QString &time, int targetId)
{
    QString formattedTime = time.isEmpty() ? QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") : time;
    QString formattedMessage;

    // 关键修复：正确判断消息是否来自当前用户
    bool isCurrentUser = (currentUser && fromId == currentUser->getId());

    if (isCurrentUser) {
        formattedMessage = QString("<div style='margin: 5px; text-align: right;'>"
                                   "<span style='color: #888; font-size: small;'>%1</span><br>"
                                   "<span style='background-color: #dcf8c6; padding: 5px; border-radius: 5px;'>"
                                   "%2</span></div>")
                               .arg(formattedTime, message);
    } else {
        formattedMessage = QString("<div style='margin: 5px;'>"
                                   "<b>%1</b> <span style='color: #888; font-size: small;'>%2</span><br>"
                                   "<span style='background-color: #ffffff; padding: 5px; border-radius: 5px;'>"
                                   "%3</span></div>")
                               .arg(fromName, formattedTime, message);
    }

    // 查找正确的聊天标签页
    bool tabFound = false;
    for (int i = 0; i < chatTabs->count(); i++) {
        QWidget *widget = chatTabs->widget(i);
        QVariant data = widget->property("chatInfo");
        if (data.isValid()) {
            QJsonObject chatInfo = data.toJsonObject();
            int chatType = chatInfo["type"].toInt();
            int chatId = chatInfo["id"].toInt();

            // 一对一聊天：标签页ID应该等于目标ID
            if (chatType == 1 && chatId == targetId) {
                QTextEdit *chatView = qobject_cast<QTextEdit*>(widget);
                if (chatView) {
                    chatView->append(formattedMessage);
                    tabFound = true;
                    // 如果是当前用户发送的消息，激活标签页
                    if (isCurrentUser) {
                        chatTabs->setCurrentIndex(i);
                    }
                }
                break;
            }
        }
    }

    // 没有找到标签页时，创建新的
    if (!tabFound) {
        // 关键修复：使用正确的名称创建标签页
        QString displayName = isCurrentUser ?
                                  friendListData.value(targetId, QString("用户 %1").arg(targetId)) :
                                  fromName;

        openChatTab(targetId, displayName);
        QTextEdit *chatView = qobject_cast<QTextEdit*>(chatTabs->widget(chatTabs->count() - 1));
        if (chatView) {
            chatView->append(formattedMessage);
        }
    }
}

void MainWindow::appendGroupMessage(int fromId, const QString &fromName, const QString &message,
                                    int groupId, const QString &time)
{
    QString formattedTime = time.isEmpty() ? QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") : time;
    QString formattedMessage;

    // 关键修复：正确判断消息是否来自当前用户
    bool isCurrentUser = (currentUser && fromId == currentUser->getId());

    if (isCurrentUser) {
        formattedMessage = QString("<div style='margin: 5px; text-align: right;'>"
                                   "<span style='color: #888; font-size: small;'>%1</span><br>"
                                   "<span style='background-color: #dcf8c6; padding: 5px; border-radius: 5px;'>"
                                   "%2</span></div>")
                               .arg(formattedTime, message);
    } else {
        formattedMessage = QString("<div style='margin: 5px;'>"
                                   "<b>%1</b> <span style='color: #888; font-size: small;'>%2</span><br>"
                                   "<span style='background-color: #ffffff; padding: 5px; border-radius: 5px;'>"
                                   "%3</span></div>")
                               .arg(fromName, formattedTime, message);
    }

    // 查找群聊标签页
    bool tabFound = false;
    for (int i = 0; i < chatTabs->count(); i++) {
        QWidget *widget = chatTabs->widget(i);
        QVariant data = widget->property("chatInfo");
        if (data.isValid()) {
            QJsonObject chatInfo = data.toJsonObject();
            if (chatInfo["type"].toInt() == 2 && chatInfo["id"].toInt() == groupId) {
                QTextEdit *chatView = qobject_cast<QTextEdit*>(widget);
                if (chatView) {
                    chatView->append(formattedMessage);
                    tabFound = true;
                    // 如果是当前用户发送的消息，激活标签页
                    if (isCurrentUser) {
                        chatTabs->setCurrentIndex(i);
                    }
                }
                break;
            }
        }
    }

    // 没有找到标签页时，创建群聊标签页
    if (!tabFound) {
        openGroupChatTab(groupId, groupMap.value(groupId, QString("群组 %1").arg(groupId)));
        QTextEdit *chatView = qobject_cast<QTextEdit*>(chatTabs->widget(chatTabs->count() - 1));
        if (chatView) {
            chatView->append(formattedMessage);
        }
    }
}


void MainWindow::sendChatMessage(int friendId, const QString &message) {
    QJsonObject data;
    data["msgid"] = ONE_CHAT_MSG;
    data["id"] = currentUser->getId();
    data["name"] = currentUser->getName();
    data["toid"] = friendId;
    data["msg"] = message;
    data["time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");

    // 移除本地显示，由服务器回传时处理
    sendMessage(ONE_CHAT_MSG, data);
}

void MainWindow::sendGroupMessage(int groupId, const QString &message) {
    QJsonObject data;
    data["msgid"] = GROUP_CHAT_MSG; // 确保包含 msgid
    data["id"] = currentUser->getId();
    data["name"] = currentUser->getName();
    data["groupid"] = groupId;
    data["msg"] = message;
    data["time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
    sendMessage(GROUP_CHAT_MSG, data);
}
