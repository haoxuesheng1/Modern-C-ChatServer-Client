#include "db.hpp"
#include <muduo/base/Logging.h>
#include <cstdio>

// 数据库配置
namespace {
    constexpr const char* server = "127.0.0.1";
    constexpr const char* user = "root";
    constexpr const char* password = "123456";
    constexpr const char* dbname = "chat";
}

// MySQL连接删除器实现
void MySQL::MysqlDeleter::operator()(MYSQL* conn) const noexcept {
    if (conn) {
        mysql_close(conn);
        LOG_DEBUG << "MySQL connection closed";
    }
}

MySQL::MySQL() : 
    _conn(mysql_init(nullptr), MysqlDeleter()) 
{
    if (!_conn) {
        LOG_FATAL << "MySQL init error: " << mysql_error(nullptr);
    }
}

bool MySQL::connect() {
    MYSQL* p = mysql_real_connect(
        _conn.get(), 
        server, 
        user, 
        password, 
        dbname, 
        3306, 
        nullptr, 
        0
    );
    
    if (p) {
        // 设置UTF8编码
        if (mysql_set_character_set(_conn.get(), "utf8mb4") != 0) {
            LOG_ERROR << "Set charset failed: " << mysql_error(_conn.get());
            return false;
        }
        LOG_INFO << "MySQL connection established";
        return true;
    }
    
    LOG_ERROR << "Connect MySQL failed: " << mysql_error(_conn.get());
    return false;
}

bool MySQL::update(const std::string& sql) {
    if (mysql_query(_conn.get(), sql.c_str()) != 0) {
        LOG_ERROR << "Update failed: " << mysql_error(_conn.get()) 
                 << "\nSQL: " << sql;
        return false;
    }
    return true;
}

auto MySQL::query(const std::string& sql) 
    -> std::unique_ptr<MYSQL_RES, void(*)(MYSQL_RES*)> 
{
    if (mysql_query(_conn.get(), sql.c_str()) != 0) {
        LOG_ERROR << "Query failed: " << mysql_error(_conn.get()) 
                 << "\nSQL: " << sql;
        return {nullptr, mysql_free_result};
    }
    
    // 获取并存储结果集
    MYSQL_RES* res = mysql_store_result(_conn.get());
    if (!res) {
        // 查询成功但无结果集（如UPDATE/INSERT）
        if (mysql_field_count(_conn.get()) == 0) {
            return {nullptr, mysql_free_result};
        }
        LOG_ERROR << "Store result failed: " << mysql_error(_conn.get());
        return {nullptr, mysql_free_result};
    }
    
    return {res, mysql_free_result};
}