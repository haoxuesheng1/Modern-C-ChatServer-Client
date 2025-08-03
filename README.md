# 实时聊天系统



这是一个基于 Qt 的客户端和 C++ 服务端的实时聊天系统，提供一对一聊天、群组聊天、好友管理等核心功能。系统采用模块化设计，支持跨平台运行，并包含完整的离线消息处理机制。

## 功能特性

### 核心功能
- ✅ 用户注册与登录
- ✅ 一对一实时聊天
- ✅ 群组创建与管理
- ✅ 好友添加与管理
- ✅ 在线状态显示
- ✅ 离线消息支持
- 🚀 跨服务器消息路由
- 🌐 多语言支持

## 技术栈

### 客户端
- **框架**: Qt 5.15+
- **语言**: C++17
- **UI**: QWidgets
- **网络**: QtNetwork
- **数据库**: SQLite

### 服务端
- **语言**: C++17
- **网络**: Muduo
- **数据库**: MySQL 8.0+
- **缓存**: Redis
- **序列化**: JSON
  

### 基础设施
- **构建系统**: CMake
- **版本控制**: Git
- **持续集成**: GitHub Actions

## 快速开始

### 先决条件
- Qt 5.15+ (客户端)
- CMake 3.12+
- MySQL 8.0+
- Redis 6.0+
- nginx (建议配置)
- C++17 兼容编译器

### 安装步骤

```bash
# 克隆仓库
git clone https://github.com/haoxuesheng1/Modern-Cpp-ChatServer-Client.git
cd Modern-Cpp-ChatServer-Client

# 构建服务端
cd server
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4

# 构建客户端
cd ../../client
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
```

### 数据库配置

```bash
# 创建数据库
mysql -u root -p < database/init.sql
```

### 运行系统

```bash
# 启动服务端
./server/build/chat-server

# 启动客户端
./client/build/chat-client
```

## 系统架构

### 客户端聊天时的消息流

```mermaid
sequenceDiagram
    participant User
    participant UI as 用户界面
    participant Logic as 业务逻辑
    participant Network as 网络模块
    
    User->>UI: 在聊天窗口输入消息
    UI->>Logic: 获取消息内容
    Logic->>Logic: 格式化消息(时间戳、样式)
    Logic->>UI: 在聊天窗口右侧显示消息
    UI->>Network: 发送消息到服务器
```

### 服务器聊天时的消息流

```mermaid
sequenceDiagram
    participant Network as 网络模块
    participant Handler as 消息处理器
    participant DB as 数据库
    participant Redis
    
    Network->>Handler: 收到聊天消息
    Handler->>Handler: 解析消息类型
    
    alt 一对一消息 (ONE_CHAT_MSG)
        Handler->>DB: 查询接收者状态
        DB-->>Handler: 返回状态
        
        alt 接收者在线
            Handler->>Redis: 查询接收者连接位置
            Redis-->>Handler: 返回服务器ID
            
            alt 在本服务器
                Handler->>Network: 转发给接收者
            else 在其他服务器
                Handler->>Redis: 发布消息到接收者频道
                Redis->>其他服务器: 转发消息
            end
            
        else 接收者离线
            Handler->>DB: 存储离线消息
        end
        
    else 群组消息 (GROUP_CHAT_MSG)
        Handler->>DB: 查询群组成员
        DB-->>Handler: 返回成员列表
        
        loop 每个成员
            Handler->>DB: 查询成员状态
            DB-->>Handler: 返回状态
            
            alt 成员在线
                Handler->>Redis: 查询成员连接位置
                Redis-->>Handler: 返回服务器ID
                
                alt 在本服务器
                    Handler->>Network: 转发给成员
                else 在其他服务器
                    Handler->>Redis: 发布消息到成员频道
                    Redis->>其他服务器: 转发消息
                end
                
            else 成员离线
                Handler->>DB: 存储离线消息(针对该成员)
            end
        end
    end
    
    Handler->>Network: 发送响应给发送者
```

## 消息协议

### 消息类型

| 消息ID | 名称             | 描述               |
|--------|------------------|--------------------|
| 1      | LOGIN_MSG        | 登录请求           |
| 2      | LOGIN_MSG_ACK    | 登录响应           |
| 3      | REG_MSG          | 注册请求           |
| 4      | REG_MSG_ACK      | 注册响应           |
| 5      | ONE_CHAT_MSG     | 一对一聊天消息     |
| 6      | ADD_FRIEND_MSG   | 添加好友请求       |
| 7      | CREATE_GROUP_MSG | 创建群组请求       |
| 8      | ADD_GROUP_MSG    | 加入群组请求       |
| 9      | GROUP_CHAT_MSG   | 群组聊天消息       |
| 10     | LOGINOUT_MSG     | 注销请求           |
| 11     | QUERY_USER_INFO  | 查询用户信息       |
| 12     | USER_INFO_ACK    | 用户信息响应       |

### 消息格式示例

**登录请求**:
```json
{
  "msgid": 1,
  "id": 1001,
  "password": "hashed_password"
}
```

**一对一消息**:
```json
{
  "msgid": 5,
  "from": 1001,
  "toid": 1002,
  "content": "Hello!",
  "timestamp": "2023-07-15T14:35:00Z"
}
```

## 项目结构

```
Modern-Cpp-ChatServer-Client/
├── client/                     # 客户端代码目录
│   ├── CMakeLists.txt          # 客户端CMake配置文件
│   ├── main.cpp                # 客户端程序入口
│   ├── mainwindow.h            # 主窗口及相关类定义
│   ├── mainwindow.cpp          # 主窗口及相关类实现
│   └── mainwindow.ui           # 主窗口UI设计文件（这里默认为空（Qt-creator自动生成））
└── ChatServer-modernC++/       # 服务器端代码目录
    ├── CMakeLists.txt          # 服务器根目录CMake配置
    ├── include/                # 头文件目录
    │   ├── model.hpp           # 用户、群组等数据模型定义
    │   ├── dao.hpp             # 数据访问接口定义
    │   ├── public.hpp          # 公共枚举（消息类型等）定义
    │   ├── chatservice.hpp     # 聊天服务核心类定义
    │   ├── chatserver.hpp      # 聊天服务器类声明（基于muduo）
    │   ├── redis.hpp           # Redis客户端相关声明
    │   └── db.hpp              # MySQL数据库连接类定义
    ├── src/                    # 源文件目录
    │   ├── CMakeLists.txt      # 服务器源文件CMake配置
    │   ├── model.cpp           # 数据模型实现
    │   ├── dao.cpp             # 数据访问接口实现
    │   ├── chatsevice.cpp      # 聊天服务核心逻辑实现
    │   ├── chatserver.cpp      # 聊天服务器实现
    │   ├── redis.cpp           # Redis实现
    │   └── db.cpp              # 数据库连接实现
    ├── third_party/            # 第三方依赖
    │   └── nlohmann/           # JSON库
    │       └── json.hpp
    └── test/                   # 测试代码目录
        ├── CMakeLists.txt      # 服务器程序入口CMake配置
        └── main.cpp            # 服务器程序入口（含多服务器启动逻辑）
```
