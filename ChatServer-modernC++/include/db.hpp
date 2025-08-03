#pragma once
#include <mysql/mysql.h>
#include <memory>
#include <string>
#include <system_error>

/**
 * @brief MySQL数据库连接类
 * 
 * 封装MySQL连接操作，使用智能指针管理资源，确保异常安全
 */
class MySQL {
public:
    /// 默认构造函数
    MySQL();
    
    /// 连接数据库
    bool connect();
    
    /// 执行更新操作
    bool update(const std::string& sql);
    
    /// 执行查询操作，返回结果集
    std::unique_ptr<MYSQL_RES, void(*)(MYSQL_RES*)> query(const std::string& sql);
    
    /// 获取底层连接指针
    MYSQL* getConnection() const noexcept { return _conn.get(); }

private:
    // 自定义删除器用于释放MYSQL连接
    struct MysqlDeleter {
        void operator()(MYSQL* conn) const noexcept;
    };
    
    std::unique_ptr<MYSQL, MysqlDeleter> _conn; ///< 智能指针管理连接
};