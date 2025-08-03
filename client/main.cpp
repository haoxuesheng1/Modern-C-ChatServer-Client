#include "mainwindow.h"
#include <QApplication>
#include <QStyleFactory>
#include <QPalette>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 设置应用程序样式
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(53,53,53));
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, QColor(25,25,25));
    darkPalette.setColor(QPalette::AlternateBase, QColor(53,53,53));
    darkPalette.setColor(QPalette::ToolTipBase, Qt::white);
    darkPalette.setColor(QPalette::ToolTipText, Qt::white);
    darkPalette.setColor(QPalette::Text, Qt::white);
    darkPalette.setColor(QPalette::Button, QColor(53,53,53));
    darkPalette.setColor(QPalette::ButtonText, Qt::white);
    darkPalette.setColor(QPalette::BrightText, Qt::red);
    darkPalette.setColor(QPalette::Link, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::Highlight, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::HighlightedText, Qt::black);
    app.setPalette(darkPalette);
    //设置应用全局样式表的位置
    app.setStyleSheet(
        "QToolTip { color: #ffffff; background-color: #2a82da; border: 1px solid white; }"
        "QLineEdit { placeholder-text-color: #bbbbbb; }"  // 新增：所有QLineEdit的提示文本样式
        "QTextEdit { placeholder-text-color: #bbbbbb; }"  // 消息输入框（QTextEdit）的提示文本样
        );

    LoginDialog loginDialog;
    MainWindow mainWindow;
    mainWindow.hide(); // 确保主窗口初始隐藏

    QObject::connect(&loginDialog, &LoginDialog::loginRequest, [&](int id, const QString &password){
        QJsonObject data;
        data["id"] = id;
        data["password"] = password;
        mainWindow.sendMessage(LOGIN_MSG, data);
    });

    QObject::connect(&loginDialog, &LoginDialog::registerRequest, [&](const QString &name, const QString &password){
        QJsonObject data;
        data["name"] = name;
        data["password"] = password;
        mainWindow.sendMessage(REG_MSG, data);
    });

    // 添加登录成功时的窗口切换逻辑
    QObject::connect(&mainWindow, &MainWindow::loginSuccess, [&]() {
        loginDialog.hide();        // 隐藏登录窗口
        mainWindow.show();         // 显示主窗口
        mainWindow.activateWindow(); // 激活窗口
    });

    loginDialog.show();

    return app.exec();
}
