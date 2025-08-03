#pragma once
#include "model.hpp"
#include <vector>
#include <memory>

// 前置声明
class MySQL;

/**
 * @brief 用户数据访问接口
 */
class UserDAO {
public:
    virtual ~UserDAO() = default;
    
    /// 插入新用户
    virtual bool insertUser(User &user) = 0;
    
    /// 根据ID查询用户
    virtual std::unique_ptr<User> queryUserById(int id) = 0;
    
    /// 更新用户信息
    virtual bool updateUser(const User &user) = 0;
    
    /// 重置所有用户状态为离线
    virtual void resetState() = 0;
};

/**
 * @brief 好友关系数据访问接口
 */
class FriendDAO {
public:
    virtual ~FriendDAO() = default;
    
    /// 添加好友关系
    virtual void insertFriend(int userid, int friendid) = 0;
    
    /// 查询用户好友列表
    virtual std::vector<User> queryFriendByUserid(int userid) = 0;
};

/**
 * @brief 群组数据访问接口
 */
class GroupDAO {
public:
    virtual ~GroupDAO() = default;
    
    /// 创建群组
    virtual bool createGroup(Group& group) = 0;
    
    /// 添加用户到群组
    virtual void addGroup(int userid, int groupid, std::string role) = 0;
    
    /// 查询用户加入的群组
    virtual std::vector<Group> queryGroups(int userid) = 0;
    
    /// 查询群组成员（排除指定用户）
    virtual std::vector<int> queryGroupUsers(int userid, int groupid) = 0;
};

/**
 * @brief 离线消息数据访问接口
 */
class OfflineMessageDAO {
public:
    virtual ~OfflineMessageDAO() = default;
    
    /// 存储离线消息
    virtual void insertOfflineMessage(int userid, std::string msg) = 0;
    
    /// 删除用户的离线消息
    virtual void deleteOfflineMessage(int userid) = 0;
    
    /// 查询用户的离线消息
    virtual std::vector<std::string> queryOfflineMessageByUserid(int userid) = 0;
};

/**
 * @brief DAO工厂函数
 */
std::unique_ptr<UserDAO> createUserDAO();
std::unique_ptr<FriendDAO> createFriendDAO();
std::unique_ptr<GroupDAO> createGroupDAO();
std::unique_ptr<OfflineMessageDAO> createOfflineMessageDAO();