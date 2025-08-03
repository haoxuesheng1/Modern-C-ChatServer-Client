#pragma once
#include <string>
#include <vector>
#include <utility>

/**
 * @brief 用户实体类
 */
class User {
public:
    /// 使用默认参数构造函数
    User(int id = -1, 
         std::string name = "", 
         std::string pwd = "", 
         std::string state = "offline");
    
    // 使用移动语义的setter
    void setId(int id) noexcept { _id = id; }
    void setName(std::string name) { _name = std::move(name); }
    void setPwd(std::string pwd) { _password = std::move(pwd); }
    void setState(std::string state) { _state = std::move(state); }
    
    // noexcept getter
    int getId() const noexcept { return _id; }
    const std::string& getName() const noexcept { return _name; }
    const std::string& getPwd() const noexcept { return _password; }
    const std::string& getState() const noexcept { return _state; }

protected:
    int _id;                ///< 用户ID
    std::string _name;      ///< 用户名
    std::string _password;  ///< 密码
    std::string _state;     ///< 在线状态
};

/**
 * @brief 群组成员类，继承自User
 */
class GroupUser : public User {
public:
    void setRole(std::string role) { _role = std::move(role); }
    const std::string& getRole() const noexcept { return _role; }
    
private:
    std::string _role;  ///< 在群组中的角色
};

/**
 * @brief 群组实体类
 */
class Group {
public:
    Group(int id = -1, std::string name = "", std::string desc = "");
    
    void setId(int id) noexcept { _id = id; }
    void setName(std::string name) { _name = std::move(name); }
    void setDesc(std::string desc) { _desc = std::move(desc); }
    
    int getId() const noexcept { return _id; }
    const std::string& getName() const noexcept { return _name; }
    const std::string& getDesc() const noexcept { return _desc; }
    std::vector<GroupUser>& getUsers() noexcept { return _users; }
    
private:
    int _id;                    ///< 群组ID
    std::string _name;          ///< 群组名称
    std::string _desc;          ///< 群组描述
    std::vector<GroupUser> _users; ///< 群组成员
};