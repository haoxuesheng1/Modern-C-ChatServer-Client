#pragma once
#include <muduo/net/TcpConnection.h>
#include <unordered_map>
#include <functional>
#include <mutex>
#include <memory>
#include "model.hpp"
#include "dao.hpp"
#include "redis.hpp"

using namespace muduo;
using namespace muduo::net;

#include <nlohmann/json.hpp>
using json = nlohmann::json;

/**
 * @brief 聊天服务核心类
 * 
 * 实现单例模式，处理所有业务逻辑
 */
class ChatService {
public:
    /// 获取单例实例
    static ChatService& instance();
    
    // 禁止拷贝和移动
    ChatService(const ChatService&) = delete;
    ChatService& operator=(const ChatService&) = delete;
    ChatService(ChatService&&) = delete;
    ChatService& operator=(ChatService&&) = delete;
    
    // 业务处理方法
    void login(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void reg(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void loginOut(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void queryUserInfo(const TcpConnectionPtr& conn, json& js, Timestamp time);
    
    // 系统方法
    void handleRedisSubscribeMessage(int userid, std::string msg);
    void clientCloseException(const TcpConnectionPtr& conn);
    void reset();
    
    /// 消息处理器类型定义
    using MsgHandler = std::function<void(const TcpConnectionPtr&, json&, Timestamp)>;
    
    /// 获取消息处理器
    MsgHandler getHandler(int msgid);

    /// 发送错误响应
    void sendErrorResponse(const TcpConnectionPtr& conn, const std::string& message);  
private:
    /// 私有构造函数
    ChatService();
    
    std::unordered_map<int, MsgHandler> _msgHandlerMap; ///< 消息处理器映射
    std::unordered_map<int, TcpConnectionPtr> _userConnMap; ///< 在线用户连接映射
    std::mutex _connMutex; ///< 连接映射的互斥锁
    
    // DAO接口
    std::unique_ptr<UserDAO> _userDAO;
    std::unique_ptr<OfflineMessageDAO> _offlineMsgDAO;
    std::unique_ptr<FriendDAO> _friendDAO;
    std::unique_ptr<GroupDAO> _groupDAO;
    
    Redis _redis; ///< Redis客户端
};