#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTcpSocket>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QListWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QDialog>
#include <QSettings>
#include <QCloseEvent>
#include <QTimer>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QInputDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QVector>
#include <QLabel>            // 添加
#include <QLineEdit>         // 添加
#include <QPushButton>       // 添加
#include <QVBoxLayout>       // 添加
#include <QHBoxLayout>       // 添加
#include <QApplication>      // 添加
#include <QAbstractSocket>   // 添加
#include <QDateTime>
#include <QMap>

// 消息类型定义
enum MsgType {
    LOGIN_MSG = 1,      // 登录消息
    LOGIN_MSG_ACK,      // 登录响应消息
    REG_MSG,            // 注册消息
    REG_MSG_ACK,        // 注册响应消息
    ONE_CHAT_MSG,       // 聊天消息
    ADD_FRIEND_MSG,     // 添加好友
    CREATE_GROUP_MSG,   // 创建群组
    ADD_GROUP_MSG,      // 加入群组
    GROUP_CHAT_MSG,     // 群聊
    LOGINOUT_MSG,       // 注销
    QUERY_USER_INFO,    // 查询用户信息
    USER_INFO_ACK       // 用户信息响应
};

// 用户类
class User {
public:
    User() : id(0), state("offline") {}

    void setId(int id) { this->id = id; }
    void setName(const QString &name) { this->name = name; }
    void setState(const QString &state) { this->state = state; }

    int getId() const { return id; }
    QString getName() const { return name; }
    QString getState() const { return state; }

private:
    int id;
    QString name;
    QString state;
};

// 群组成员类
class GroupUser : public User {
public:
    void setRole(const QString &role) { this->role = role; }
    QString getRole() const { return role; }

private:
    QString role;
};

// 群组类
class Group {
public:
    void setId(int id) { this->id = id; }
    void setName(const QString &name) { this->name = name; }
    void setDesc(const QString &desc) { this->desc = desc; }
    QVector<GroupUser>& getUsers() { return users; }

    int getId() const { return id; }
    QString getName() const { return name; }
    QString getDesc() const { return desc; }

private:
    int id;
    QString name;
    QString desc;
    QVector<GroupUser> users;
};

// 登录对话框
class LoginDialog : public QDialog {
    Q_OBJECT

public:
    LoginDialog(QWidget *parent = nullptr);
    ~LoginDialog();

signals:
    void loginRequest(int id, const QString &password);
    void registerRequest(const QString &name, const QString &password);

private slots:
    void onLoginClicked();
    void onRegisterClicked();

private:
    QLineEdit *userIdEdit;
    QLineEdit *passwordEdit;
    QPushButton *loginBtn;
    QPushButton *registerBtn;
};

// 主窗口
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void setUser(User *user);
    void setFriends(const QVector<User> &friends);
    void setGroups(const QVector<Group> &groups);
    void connectToServer();
    void sendMessage(int msgType, const QJsonObject &data);

signals:
    void loginSuccess(); // 添加登录成功信号

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onConnected();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onReadyRead();
    void onFriendListDoubleClicked(QListWidgetItem *item);
    void onGroupListDoubleClicked(QListWidgetItem *item);
    void onSendMessage();
    void onAddFriend();
    void onCreateGroup();
    void onJoinGroup();
    void onLogout();
    void onStartNewChat();

private:
    void openChatWithUser(int userId);
    void createMenus();
    void createStatusBar();
    void createMainWidgets();
    void processMessage(const QJsonObject &json);
    void handleUserInfoResponse(const QJsonObject &json);
    void handleLoginResponse(const QJsonObject &json);
    void handleRegisterResponse(const QJsonObject &json);
    void handleChatMessage(const QJsonObject &json);
    void handleGroupMessage(const QJsonObject &json);
    void handleAddFriendResponse(const QJsonObject &json);
    void handleCreateGroupResponse(const QJsonObject &json);
    void handleAddGroupResponse(const QJsonObject &json);
    void openChatTab(int friendId, const QString &friendName);
    void openGroupChatTab(int groupId, const QString &groupName);
    void appendMessage(int fromId, const QString &fromName, const QString &message,
                       const QString &time, int targetId);
    void appendGroupMessage(int fromId, const QString &fromName, const QString &message,
                            int groupId, const QString &time = "");
    void sendChatMessage(int friendId, const QString &message);
    void sendGroupMessage(int groupId, const QString &message);

private:
    QTcpSocket socket;
    User *currentUser;
    QMap<int, QString> groupMap; // 群组ID到名称的映射
    // 添加好友列表数据存储
    QMap<int, QString> friendListData; // ID到名称的映射

    // UI组件
    QListWidget *friendList;
    QListWidget *groupList;
    QTabWidget *chatTabs;
    QTextEdit *messageInput;
};

#endif // MAINWINDOW_H
