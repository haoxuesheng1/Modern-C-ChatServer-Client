#pragma once

/**
 * @brief 消息类型枚举
 * 
 * 定义了系统中使用的所有消息类型，使用强类型枚举增强类型安全
 */
enum class MsgType : int {
    LOGIN_MSG = 1,      ///< 登录请求消息
    LOGIN_MSG_ACK,      ///< 登录响应消息
    REG_MSG,            ///< 注册请求消息
    REG_MSG_ACK,        ///< 注册响应消息
    ONE_CHAT_MSG,       ///< 一对一聊天消息
    ADD_FRIEND_MSG,     ///< 添加好友请求
    CREATE_GROUP_MSG,   ///< 创建群组请求
    ADD_GROUP_MSG,      ///< 加入群组请求
    GROUP_CHAT_MSG,     ///< 群聊消息
    LOGINOUT_MSG,       ///< 注销请求
    QUERY_USER_INFO,    ///< 查询用户信息请求
    USER_INFO_ACK       ///< 用户信息响应
};