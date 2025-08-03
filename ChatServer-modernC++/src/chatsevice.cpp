#include "chatservice.hpp"
#include "public.hpp"
#include <muduo/base/Logging.h>
#include <algorithm>
#include <memory>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// 单例实例获取
ChatService& ChatService::instance() {
    static ChatService service;
    return service;
}

// 私有构造函数
ChatService::ChatService() :
    _userDAO(createUserDAO()),
    _offlineMsgDAO(createOfflineMessageDAO()),
    _friendDAO(createFriendDAO()),
    _groupDAO(createGroupDAO())
{
    // 注册消息处理器 (使用lambda表达式)
    _msgHandlerMap = {
        {static_cast<int>(MsgType::LOGIN_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                login(conn, js, time); 
            }},
        {static_cast<int>(MsgType::LOGINOUT_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                loginOut(conn, js, time); 
            }},
        {static_cast<int>(MsgType::REG_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                reg(conn, js, time); 
            }},
        {static_cast<int>(MsgType::ONE_CHAT_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                oneChat(conn, js, time); 
            }},
        {static_cast<int>(MsgType::ADD_FRIEND_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                addFriend(conn, js, time); 
            }},
        {static_cast<int>(MsgType::QUERY_USER_INFO), 
            [this](const auto& conn, auto& js, auto time) { 
                queryUserInfo(conn, js, time); 
            }},
        {static_cast<int>(MsgType::CREATE_GROUP_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                createGroup(conn, js, time); 
            }},
        {static_cast<int>(MsgType::ADD_GROUP_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                addGroup(conn, js, time); 
            }},
        {static_cast<int>(MsgType::GROUP_CHAT_MSG), 
            [this](const auto& conn, auto& js, auto time) { 
                groupChat(conn, js, time); 
            }}
    };
    
    // 连接Redis
    if (_redis.connect()) {
        // 设置Redis消息回调 (使用lambda捕获this)
        _redis.init_notify_handler([this](int userid, std::string msg) {
            this->handleRedisSubscribeMessage(userid, std::move(msg)); // C++11 move语义
        });
    }
}

// 登录业务
void ChatService::login(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int id = 0;
    std::string pwd;
    
    try {
        id = js["id"].get<int>();
        pwd = js["password"].get<std::string>();
    } catch (const json::exception& e) {
        LOG_ERROR << "登录请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid login request");
        return;
    }
    
    auto user = _userDAO->queryUserById(id);
    json response;
    response["msgid"] = static_cast<int>(MsgType::LOGIN_MSG_ACK);
    
    if (user && user->getPwd() == pwd) {
        if (user->getState() == "online") {
            // 用户已在线
            response["errno"] = 2;
            response["errmsg"] = "该账号已登录，请勿重复登录";
        } else {
            // 登录成功
            {
                std::lock_guard<std::mutex> lock(_connMutex);
                _userConnMap[id] = conn; // 存储连接
            }
            
            // 订阅Redis频道
            _redis.subscribe(id);
            
            // 更新用户状态
            user->setState("online");
            _userDAO->updateUser(*user);
            
            response["errno"] = 0;
            response["id"] = user->getId();
            response["name"] = user->getName();
            
            // 加载离线消息
            auto offlineMsgs = _offlineMsgDAO->queryOfflineMessageByUserid(id);
            if (!offlineMsgs.empty()) {
                json offlineMsgArray = json::array();
                for (auto& msg : offlineMsgs) {
                    // 移除可能的换行符
                    if (!msg.empty() && msg.back() == '\n') {
                        msg.pop_back();
                    }
                    try {
                        // 尝试解析为JSON
                        offlineMsgArray.push_back(json::parse(msg));
                    } catch (const json::parse_error& e) {
                        // 无法解析则作为纯文本处理
                        offlineMsgArray.push_back(msg);
                        LOG_WARN << "离线消息无法解析为JSON: " << msg;
                    }
                }
                response["offlinemsg"] = offlineMsgArray;
                _offlineMsgDAO->deleteOfflineMessage(id);
            }
            
            // 加载好友列表
            auto friends = _friendDAO->queryFriendByUserid(id);
            if (!friends.empty()) {
                json friendsJson = json::array();
                for (auto& f : friends) {
                    friendsJson.push_back({
                        {"id", f.getId()},
                        {"name", f.getName()},
                        {"state", f.getState()}
                    });
                }
                response["friends"] = std::move(friendsJson); // C++11 移动语义
            }
            
            // 加载群组信息
            auto groups = _groupDAO->queryGroups(id);
            if (!groups.empty()) {
                json groupsJson = json::array();
                for (auto& group : groups) {
                    json groupJson = {
                        {"id", group.getId()},
                        {"groupname", group.getName()},
                        {"groupdesc", group.getDesc()}
                    };
                    
                    json usersJson = json::array();
                    for (auto& user : group.getUsers()) {
                        usersJson.push_back({
                            {"id", user.getId()},
                            {"name", user.getName()},
                            {"state", user.getState()},
                            {"role", user.getRole()}
                        });
                    }
                    groupJson["users"] = std::move(usersJson);
                    groupsJson.push_back(std::move(groupJson));
                }
                response["groups"] = std::move(groupsJson);
            }
        }
    } else {
        // 登录失败
        response["errno"] = 1;
        response["errmsg"] = "用户名或密码错误";
    }
    
    conn->send(response.dump() + '\n');
}

// 注册业务
void ChatService::reg(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    std::string name, pwd;
    
    try {
        name = js["name"].get<std::string>();
        pwd = js["password"].get<std::string>();
    } catch (const json::exception& e) {
        LOG_ERROR << "注册请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid registration request");
        return;
    }
    
    User user;
    user.setName(name);
    user.setPwd(pwd);
    user.setState("offline");
    
    bool success = _userDAO->insertUser(user);
    json response;
    response["msgid"] = static_cast<int>(MsgType::REG_MSG_ACK);
    
    if (success) {
        response["errno"] = 0;
        response["id"] = user.getId();
        LOG_INFO << "新用户注册: " << name << " (ID: " << user.getId() << ")";
    } else {
        response["errno"] = 1;
        response["errmsg"] = "注册失败";
    }
    
    conn->send(response.dump() + '\n');
}

// 一对一聊天
void ChatService::oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    // 参数校验
    if (!js.contains("toid") || !js["toid"].is_number() ||
        !js.contains("id") || !js["id"].is_number() ||
        !js.contains("msg") || !js["msg"].is_string()) 
    {
        LOG_ERROR << "单聊消息格式错误";
        sendErrorResponse(conn, "Invalid one-to-one chat message");
        return;
    }
    
    int toid = 0, fromid = 0;
    std::string msg;
    
    try {
        toid = js["toid"].get<int>();
        fromid = js["id"].get<int>();
        msg = js["msg"].get<std::string>();
    } catch (const json::exception& e) {
        LOG_ERROR << "单聊消息解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid one-to-one chat message");
        return;
    }
    
    LOG_DEBUG << "单聊消息: " << fromid << " -> " << toid << ": " << msg;
    
    // 尝试直接发送给在线用户
    {
        std::lock_guard<std::mutex> lock(_connMutex);
        auto it = _userConnMap.find(toid);
        if (it != _userConnMap.end()) {
            it->second->send(js.dump() + '\n');
            return;
        }
    }
    
    // 检查目标用户是否在线（可能在另一个服务器）
    auto user = _userDAO->queryUserById(toid);
    if (user && user->getState() == "online") {
        // 通过Redis发布消息
        _redis.publish(toid, js.dump());
    } else {
        // 存储为离线消息
        _offlineMsgDAO->insertOfflineMessage(toid, js.dump());
    }
}

// 添加好友
void ChatService::addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0, friendid = 0;
    
    try {
        userid = js["id"].get<int>();
        friendid = js["friendid"].get<int>();
    } catch (const json::exception& e) {
        LOG_ERROR << "添加好友请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid add friend request");
        return;
    }
    
    // 检查用户是否存在
    auto user = _userDAO->queryUserById(friendid);
    if (!user) {
        sendErrorResponse(conn, "User does not exist");
        return;
    }
    
    // 存储好友关系（双向）
    _friendDAO->insertFriend(userid, friendid);
    _friendDAO->insertFriend(friendid, userid);
    
    LOG_INFO << "添加好友: " << userid << " <-> " << friendid;
}

// 创建群组
void ChatService::createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0;
    std::string name, desc;
    
    try {
        userid = js["id"].get<int>();
        name = js["groupname"].get<std::string>();
        desc = js["groupdesc"].get<std::string>();
    } catch (const json::exception& e) {
        LOG_ERROR << "创建群组请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid create group request");
        return;
    }
    
    Group group(-1, name, desc);
    if (_groupDAO->createGroup(group)) {
        // 创建者加入群组
        _groupDAO->addGroup(userid, group.getId(), "creator");
        LOG_INFO << "创建群组: " << name << " (ID: " << group.getId() << ") by " << userid;
        
        // 返回成功响应
        json response;
        response["msgid"] = static_cast<int>(MsgType::CREATE_GROUP_MSG) + 1; // ACK
        response["errno"] = 0;
        response["groupid"] = group.getId();
        conn->send(response.dump() + '\n');
    } else {
        sendErrorResponse(conn, "Failed to create group");
    }
}

// 加入群组
void ChatService::addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0, groupid = 0;
    
    try {
        userid = js["id"].get<int>();
        groupid = js["groupid"].get<int>();
    } catch (const json::exception& e) {
        LOG_ERROR << "加入群组请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid join group request");
        return;
    }
    
    // 检查群组是否存在
    // 实际项目中应该添加群组存在性检查
    _groupDAO->addGroup(userid, groupid, "normal");
    LOG_INFO << "用户加入群组: " << userid << " -> " << groupid;
}

// 群聊
void ChatService::groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0, groupid = 0;
    std::string msg;
    
    try {
        userid = js["id"].get<int>();
        groupid = js["groupid"].get<int>();
        msg = js["msg"].get<std::string>();
    } catch (const json::exception& e) {
        LOG_ERROR << "群聊消息解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid group chat message");
        return;
    }
    
    LOG_DEBUG << "群聊消息: " << userid << " @ " << groupid << ": " << msg;
    
    // 获取群组成员（不包括自己）
    auto userIds = _groupDAO->queryGroupUsers(userid, groupid);
    
    if (userIds.empty()) {
        LOG_WARN << "群组 " << groupid << " 无其他成员";
        return;
    }
    
    // 加锁范围仅限于连接映射表的访问
    std::unordered_map<int, TcpConnectionPtr> localConnMap;
    {
        std::lock_guard<std::mutex> lock(_connMutex);
        localConnMap = _userConnMap; // 复制当前连接映射表
    }
    
    for (int id : userIds) {
        // 在线用户直接发送
        auto it = localConnMap.find(id);
        if (it != localConnMap.end()) {
            it->second->send(js.dump() + '\n');
        } else {
            // 检查是否在线（可能在其它服务器）
            auto user = _userDAO->queryUserById(id);
            if (user && user->getState() == "online") {
                _redis.publish(id, js.dump());
            } else {
                // 存储为离线消息
                _offlineMsgDAO->insertOfflineMessage(id, js.dump());
            }
        } 
    }
}

// 注销
void ChatService::loginOut(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0;
    
    try {
        userid = js["id"].get<int>();
    } catch (const json::exception& e) {
        LOG_ERROR << "注销请求解析失败: " << e.what();
        return;
    }
    
    {
        std::lock_guard<std::mutex> lock(_connMutex);
        auto it = _userConnMap.find(userid);
        if (it != _userConnMap.end()) {
            _userConnMap.erase(it);
        }
    }
    
    // 取消订阅
    _redis.unsubscribe(userid);
    
    // 更新用户状态
    if (auto user = _userDAO->queryUserById(userid)) {
        user->setState("offline");
        _userDAO->updateUser(*user);
        LOG_INFO << "用户注销: " << userid;
    }
}

// 查询用户信息
void ChatService::queryUserInfo(const TcpConnectionPtr& conn, json& js, Timestamp time) {
    int userid = 0;
    
    try {
        userid = js["id"].get<int>();
    } catch (const json::exception& e) {
        LOG_ERROR << "查询用户请求解析失败: " << e.what();
        sendErrorResponse(conn, "Invalid user query");
        return;
    }
    
    auto user = _userDAO->queryUserById(userid);
    json response;
    response["msgid"] = static_cast<int>(MsgType::USER_INFO_ACK);
    
    if (user) {
        response["errno"] = 0;
        response["id"] = user->getId();
        response["name"] = user->getName();
        response["state"] = user->getState();
    } else {
        response["errno"] = 1;
        response["errmsg"] = "用户不存在";
    }
    
    conn->send(response.dump() + '\n');
}

// 处理Redis订阅消息
void ChatService::handleRedisSubscribeMessage(int userid, std::string msg) {
    // 移除末尾换行符
    if (!msg.empty() && msg.back() == '\n') {
        msg.pop_back();
    }
    
    TcpConnectionPtr conn;
    {
        std::lock_guard<std::mutex> lock(_connMutex);
        auto it = _userConnMap.find(userid);
        if (it != _userConnMap.end()) {
            conn = it->second;
        }
    }
    
    if (conn && conn->connected()) {
        conn->send(msg + '\n');
    } else {
        // 用户已下线，存储为离线消息
        _offlineMsgDAO->insertOfflineMessage(userid, std::move(msg));
        LOG_DEBUG << "Redis消息转为离线: " << userid;
    }
}

// 客户端异常断开
void ChatService::clientCloseException(const TcpConnectionPtr& conn) {
    int userid = -1;
    {
        std::lock_guard<std::mutex> lock(_connMutex);
        for (auto it = _userConnMap.begin(); it != _userConnMap.end(); ++it) {
            if (it->second == conn) {
                userid = it->first;
                _userConnMap.erase(it);
                break;
            }
        }
    }
    
    if (userid != -1) {
        // 取消订阅
        _redis.unsubscribe(userid);
        
        // 更新用户状态
        if (auto user = _userDAO->queryUserById(userid)) {
            user->setState("offline");
            _userDAO->updateUser(*user);
            LOG_INFO << "客户端异常断开: " << userid << " 状态更新为离线";
        }
    }
}

// 重置服务状态
void ChatService::reset() {
    _userDAO->resetState();
    LOG_INFO << "重置所有用户状态为离线";
}

// 获取消息处理器
ChatService::MsgHandler ChatService::getHandler(int msgid) {
    if (auto it = _msgHandlerMap.find(msgid); it != _msgHandlerMap.end()) { // C++17 if初始化
        return it->second;
    }
    
    // 返回默认处理器
    return [&](const TcpConnectionPtr& conn, json& js, Timestamp) {
        LOG_ERROR << "未找到消息处理器, msgid: " << msgid;
        json response;
        response["error"] = "Unsupported message type";
        conn->send(response.dump() + '\n');
    };
}

// 发送错误响应
void ChatService::sendErrorResponse(const TcpConnectionPtr& conn, const std::string& message) {
    json response;
    response["error"] = message;
    conn->send(response.dump() + '\n');
}