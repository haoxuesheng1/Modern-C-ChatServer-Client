#pragma once
#include <hiredis/hiredis.h>
#include <functional>
#include <memory>
#include <thread>

/**
 * @brief Redis客户端封装类
 * 
 * 提供发布/订阅功能，使用智能指针管理资源
 */
class Redis {
public:
    Redis();
    
    /// 连接Redis服务器
    bool connect();
    
    /// 向指定通道发布消息
    bool publish(int channel, const std::string& message);
    
    /// 订阅指定通道
    bool subscribe(int channel);
    
    /// 取消订阅
    bool unsubscribe(int channel);
    
    /// 在独立线程中监听通道消息
    void observer_channel_message();
    
    /// 初始化消息通知回调
    void init_notify_handler(std::function<void(int, std::string)> fn);

private:
    // 自定义删除器用于释放Redis连接
    struct RedisContextDeleter {
        void operator()(redisContext* ctx) const noexcept;
    };
    
    std::unique_ptr<redisContext, RedisContextDeleter> _publish_context;  ///< 发布上下文
    std::unique_ptr<redisContext, RedisContextDeleter> _subcribe_context; ///< 订阅上下文
    std::function<void(int, std::string)> _notify_message_handler;       ///< 消息通知回调
    std::thread _observer_thread; ///< 监听线程
};