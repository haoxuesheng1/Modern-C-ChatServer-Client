#include "dao.hpp"
#include "db.hpp"
#include <cstdio>
#include <memory>

/****************************** UserDAO 实现 *******************************/

class MySQLUserDAO : public UserDAO {
public:
    bool insertUser(User &user) override;
    std::unique_ptr<User> queryUserById(int id) override;
    bool updateUser(const User &user) override;
    void resetState() override;
};

bool MySQLUserDAO::insertUser(User &user) {
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), 
        "INSERT INTO User(name, password, state) VALUES('%s', '%s', '%s')",
        user.getName().c_str(), user.getPwd().c_str(), user.getState().c_str());
    
    MySQL mysql;
    if (mysql.connect() && mysql.update(sql)) {
        // 获取插入的ID
        user.setId(mysql_insert_id(mysql.getConnection()));
        return true;
    }
    return false;
}

std::unique_ptr<User> MySQLUserDAO::queryUserById(int id) {
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), "SELECT * FROM User WHERE id = %d", id);
    
    MySQL mysql;
    if (mysql.connect()) {
        auto res = mysql.query(sql);
        if (res) {
            MYSQL_ROW row = mysql_fetch_row(res.get());
            if (row) {
                auto user = std::make_unique<User>();
                user->setId(atoi(row[0]));
                user->setName(row[1]);
                user->setPwd(row[2]);
                user->setState(row[3]);
                return user;
            }
        }
    }
    return nullptr;
}

bool MySQLUserDAO::updateUser(const User &user) {
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), 
        "UPDATE User SET state = '%s' WHERE id = %d", 
        user.getState().c_str(), user.getId());
    
    MySQL mysql;
    return mysql.connect() && mysql.update(sql);
}

void MySQLUserDAO::resetState() {
    const char* sql = "UPDATE User SET state = 'offline' WHERE state = 'online'";
    MySQL mysql;
    if (mysql.connect()) {
        mysql.update(sql);
    }
}

/****************************** FriendDAO 实现 *******************************/

class MySQLFriendDAO : public FriendDAO {
    public:
        void insertFriend(int userid, int friendid) override;
        std::vector<User> queryFriendByUserid(int userid) override;
    };
    
    void MySQLFriendDAO::insertFriend(int userid, int friendid) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "INSERT INTO Friend(userid, friendid) VALUES(%d, %d), (%d, %d)",
            userid, friendid, friendid, userid);
        
        MySQL mysql;
        if (mysql.connect()) {
            mysql.update(sql);
        }
    }
    
    std::vector<User> MySQLFriendDAO::queryFriendByUserid(int userid) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "SELECT a.id, a.name, a.state FROM User a "
            "INNER JOIN Friend b ON b.friendid = a.id "
            "WHERE b.userid = %d", 
            userid);
        
        std::vector<User> vec;
        MySQL mysql;
        if (mysql.connect()) {
            auto res = mysql.query(sql);
            if (res) {
                MYSQL_ROW row;
                while (row = mysql_fetch_row(res.get())) {
                    User user;
                    user.setId(atoi(row[0]));
                    user.setName(row[1]);
                    user.setState(row[2]);
                    vec.push_back(user);
                }
            }
        }
        return vec;
    }
    
    /****************************** GroupDAO 实现 ********************************/
    
    class MySQLGroupDAO : public GroupDAO {
    public:
        bool createGroup(Group& group) override;
        void addGroup(int userid, int groupid, std::string role) override;
        std::vector<Group> queryGroups(int userid) override;
        std::vector<int> queryGroupUsers(int userid, int groupid) override;
    };
    
    bool MySQLGroupDAO::createGroup(Group& group) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "INSERT INTO AllGroup(groupname, groupdesc) VALUES('%s', '%s')",
            group.getName().c_str(), group.getDesc().c_str());
        
        MySQL mysql;
        if (mysql.connect() && mysql.update(sql)) {
            group.setId(mysql_insert_id(mysql.getConnection()));
            return true;
        }
        return false;
    }
    
    void MySQLGroupDAO::addGroup(int userid, int groupid, std::string role) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "INSERT INTO GroupUser VALUES(%d, %d, '%s')", 
            groupid, userid, role.c_str());
        
        MySQL mysql;
        if (mysql.connect()) {
            mysql.update(sql);
        }
    }
    
    std::vector<Group> MySQLGroupDAO::queryGroups(int userid) {
        // 第一步：查询用户加入的群组信息
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "SELECT a.id, a.groupname, a.groupdesc "
            "FROM AllGroup a INNER JOIN GroupUser b "
            "ON b.groupid = a.id "
            "WHERE b.userid = %d", 
            userid);
        
        std::vector<Group> groupVec;
        MySQL mysql;
        if (mysql.connect()) {
            auto res = mysql.query(sql);
            if (res) {
                MYSQL_ROW row;
                while ((row = mysql_fetch_row(res.get()))) {
                    Group group;
                    group.setId(atoi(row[0]));
                    group.setName(row[1]);
                    group.setDesc(row[2]);
                    groupVec.push_back(group);
                }
            }
        }
    
        // 第二步：为每个群组查询成员信息
        for (Group &group : groupVec) {
            char sql[1024] = {0};
            snprintf(sql, sizeof(sql), 
                "SELECT a.id, a.name, a.state, b.grouprole "
                "FROM User a INNER JOIN GroupUser b "
                "ON b.userid = a.id "
                "WHERE b.groupid = %d", 
                group.getId());
            
            MySQL mysql;
            if (mysql.connect()) {
                auto res = mysql.query(sql);
                if (res) {
                    MYSQL_ROW row;
                    while ((row = mysql_fetch_row(res.get()))) {
                        GroupUser user;
                        user.setId(atoi(row[0]));
                        user.setName(row[1]);
                        user.setState(row[2]);
                        user.setRole(row[3]);
                        group.getUsers().push_back(user);
                    }
                }
            }
        }
        return groupVec;
    }
    
    std::vector<int> MySQLGroupDAO::queryGroupUsers(int userid, int groupid) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "SELECT userid FROM GroupUser "
            "WHERE groupid = %d AND userid != %d", 
            groupid, userid);
        
        std::vector<int> idVec;
        MySQL mysql;
        if (mysql.connect()) {
            auto res = mysql.query(sql);
            if (res) {
                MYSQL_ROW row;
                while ((row = mysql_fetch_row(res.get()))) {
                    idVec.push_back(atoi(row[0]));
                }
            }
        }
        return idVec;
    }
    
    /************************** OfflineMessageDAO 实现 ****************************/
    
    class MySQLOfflineMessageDAO : public OfflineMessageDAO {
    public:
        void insertOfflineMessage(int userid, std::string msg) override;
        void deleteOfflineMessage(int userid) override;
        std::vector<std::string> queryOfflineMessageByUserid(int userid) override;
    };
    
    void MySQLOfflineMessageDAO::insertOfflineMessage(int userid, std::string msg) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "INSERT INTO OfflineMessage VALUES(%d, '%s')", 
            userid, msg.c_str());
        
        MySQL mysql;
        if (mysql.connect()) {
            mysql.update(sql);
        }
    }
    
    void MySQLOfflineMessageDAO::deleteOfflineMessage(int userid) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "DELETE FROM OfflineMessage WHERE userid = %d", 
            userid);
        
        MySQL mysql;
        if (mysql.connect()) {
            mysql.update(sql);
        }
    }
    
    std::vector<std::string> MySQLOfflineMessageDAO::queryOfflineMessageByUserid(int userid) {
        char sql[1024] = {0};
        snprintf(sql, sizeof(sql), 
            "SELECT message FROM OfflineMessage WHERE userid = %d", 
            userid);
        
        std::vector<std::string> vec;
        MySQL mysql;
        if (mysql.connect()) {
            auto res = mysql.query(sql);
            if (res) {
                MYSQL_ROW row;
                while ((row = mysql_fetch_row(res.get()))) {
                    vec.push_back(row[0]);
                }
            }
        }
        return vec;
    }
    
    /***************************** DAO工厂函数 ***********************************/
    
    std::unique_ptr<UserDAO> createUserDAO() {
        return std::make_unique<MySQLUserDAO>();
    }
    
    std::unique_ptr<FriendDAO> createFriendDAO() {
        return std::make_unique<MySQLFriendDAO>();
    }
    
    std::unique_ptr<GroupDAO> createGroupDAO() {
        return std::make_unique<MySQLGroupDAO>();
    }
    
    std::unique_ptr<OfflineMessageDAO> createOfflineMessageDAO() {
        return std::make_unique<MySQLOfflineMessageDAO>();
    }