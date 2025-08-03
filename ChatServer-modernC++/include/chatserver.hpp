#pragma once
#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>

using namespace muduo;
using namespace muduo::net;

/**
 * @brief 聊天服务器类
 * 
 * 基于muduo网络库的TCP服务器封装
 */
class ChatServer {
public:
    /// 构造函数
    ChatServer(EventLoop* loop,
               const InetAddress& listenAddr,
               const std::string& nameArg);
    
    /// 启动服务器
    void start();

private:
    /// 新连接回调
    void onConnection(const TcpConnectionPtr& conn);
    
    /// 消息到达回调
    void onMessage(const TcpConnectionPtr& conn,
                   Buffer* buf,
                   Timestamp time);
    
    TcpServer _server; ///< muduo TCP服务器
    EventLoop* _loop;  ///< 事件循环
};