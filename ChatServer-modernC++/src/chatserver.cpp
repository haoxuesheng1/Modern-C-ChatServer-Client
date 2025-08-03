#include "chatserver.hpp"
#include "chatservice.hpp"
#include <functional>
#include <nlohmann/json.hpp>
#include <muduo/base/Logging.h>

using namespace std::placeholders;
using json = nlohmann::json;

ChatServer::ChatServer(EventLoop* loop,
                       const InetAddress& listenAddr,
                       const std::string& nameArg) :
    _server(loop, listenAddr, nameArg),
    _loop(loop)
{
    // 设置连接回调
    _server.setConnectionCallback(
        std::bind(&ChatServer::onConnection, this, _1));
    
    // 设置消息回调
    _server.setMessageCallback(
        std::bind(&ChatServer::onMessage, this, _1, _2, _3));
    
    // 设置线程数（I/O线程）
    _server.setThreadNum(4);
}

void ChatServer::start() {
    _server.start();
}

void ChatServer::onConnection(const TcpConnectionPtr& conn) {
    if (!conn->connected()) {
        // 客户端断开连接
        ChatService::instance().clientCloseException(conn);
    }
}

void ChatServer::onMessage(const TcpConnectionPtr& conn,
                           Buffer* buf,
                           Timestamp time) {
    std::string msg = buf->retrieveAllAsString();
    
    try {
        json js = json::parse(msg);
        
        // 验证消息格式
        if (!js.contains("msgid") || !js["msgid"].is_number()) {
            LOG_ERROR << "无效消息格式: 缺少msgid或类型错误";
            ChatService::instance().sendErrorResponse(conn, "Invalid message format");
            return;
        }
        
        int msgid = js["msgid"].get<int>();
        auto handler = ChatService::instance().getHandler(msgid);
        handler(conn, js, time);
    } catch (const json::parse_error& e) {
        LOG_ERROR << "JSON解析错误: " << e.what() << "\n原始消息: " << msg;
        ChatService::instance().sendErrorResponse(conn, "JSON parse error");
    } catch (const std::exception& e) {
        LOG_ERROR << "消息处理异常: " << e.what();
    }
}