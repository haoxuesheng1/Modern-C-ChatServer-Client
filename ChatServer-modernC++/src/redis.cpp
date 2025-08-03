#include "redis.hpp"
#include <muduo/base/Logging.h>
#include <iostream>

// Redis连接删除器实现
void Redis::RedisContextDeleter::operator()(redisContext* ctx) const noexcept {
    if (ctx) {
        redisFree(ctx);
        LOG_DEBUG << "Redis connection closed";
    }
}

Redis::Redis() : 
    _publish_context(nullptr, RedisContextDeleter()),
    _subcribe_context(nullptr, RedisContextDeleter())
{}

bool Redis::connect() {
    // 创建发布连接
    _publish_context.reset(redisConnect("127.0.0.1", 6379));
    if (!_publish_context || _publish_context->err) {
        LOG_ERROR << "Connect redis publish context failed: " 
                 << (_publish_context ? _publish_context->errstr : "unknown error");
        return false;
    }
    
    // 创建订阅连接
    _subcribe_context.reset(redisConnect("127.0.0.1", 6379));
    if (!_subcribe_context || _subcribe_context->err) {
        LOG_ERROR << "Connect redis subscribe context failed: " 
                 << (_subcribe_context ? _subcribe_context->errstr : "unknown error");
        return false;
    }
    
    // 启动监听线程
    _observer_thread = std::thread([this] {
        this->observer_channel_message();
    });
    _observer_thread.detach();
    
    LOG_INFO << "Redis connection established";
    return true;
}

bool Redis::publish(int channel, const std::string& message) {
    redisReply* reply = static_cast<redisReply*>(
        redisCommand(_publish_context.get(), "PUBLISH %d %s", channel, message.c_str())
    );
    
    if (!reply) {
        LOG_ERROR << "Publish command failed";
        return false;
    }
    
    freeReplyObject(reply);
    return true;
}

bool Redis::subscribe(int channel) {
    // 使用管道发送命令
    if (redisAppendCommand(_subcribe_context.get(), "SUBSCRIBE %d", channel) == REDIS_ERR) {
        LOG_ERROR << "Subscribe command failed";
        return false;
    }
    
    // 发送所有缓冲命令
    int done = 0;
    while (!done) {
        if (redisBufferWrite(_subcribe_context.get(), &done) == REDIS_ERR) {
            LOG_ERROR << "Subscribe buffer write failed";
            return false;
        }
    }
    
    return true;
}

bool Redis::unsubscribe(int channel) {
    if (redisAppendCommand(_subcribe_context.get(), "UNSUBSCRIBE %d", channel) == REDIS_ERR) {
        LOG_ERROR << "Unsubscribe command failed";
        return false;
    }
    
    int done = 0;
    while (!done) {
        if (redisBufferWrite(_subcribe_context.get(), &done) == REDIS_ERR) {
            LOG_ERROR << "Unsubscribe buffer write failed";
            return false;
        }
    }
    
    return true;
}

void Redis::observer_channel_message() {
    redisReply* reply = nullptr;
    while (redisGetReply(_subcribe_context.get(), (void**)&reply) == REDIS_OK) {
        // 订阅消息格式: [message, channel, content]
        if (reply && reply->element && reply->elements == 3) {
            if (reply->element[0]->type == REDIS_REPLY_STRING &&
                std::string(reply->element[0]->str) == "message") 
            {
                int channel = std::stoi(reply->element[1]->str);
                std::string content = reply->element[2]->str;
                
                if (_notify_message_handler) {
                    _notify_message_handler(channel, content);
                }
            }
        }
        
        freeReplyObject(reply);
    }
    
    LOG_WARN << "Redis observer thread terminated";
}

void Redis::init_notify_handler(std::function<void(int, std::string)> fn) {
    _notify_message_handler = std::move(fn);
}