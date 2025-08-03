/*
    下面提供两种方式启动服务器，可根据具体情况修改；
    只要开启多个服务器，均可以在Linux系统上配置nginx的TCP负载均衡使其自动为客户端分配该服务器；
    配置nginx的TCP负载均衡具体方法请自行网上学习。
*/

#include "chatserver.hpp"
#include "chatservice.hpp"
#include <muduo/base/Logging.h>
#include <iostream>
#include <csignal>
#include <cstdlib>

// SIGINT信号处理
void resetHandler(int) {
    ChatService::instance().reset();
    exit(0);
}


/*
    自动开启多个服务器，若要配置其相应的IP地址和端口号，请在以下代码上自行修改
    开启操作："./~/ChatServer/bin/app"。
*/

#if 0
int main()
{
    signal(SIGINT, resetHandler);
    LOG_INFO << "服务器启动中...";

    // 第一个服务器，监听 8888 端口
    InetAddress listenAddr1(8888); // 监听 8888 端口
    EventLoop loop1;               // 事件循环对象（Reactor 核心）
    // 创建 ChatServer，绑定地址和事件循环，指定服务器名称
    ChatServer server1(&loop1, listenAddr1, "ChatServer1");
    server1.start();

    // 第二个服务器，监听 8889 端口
    InetAddress listenAddr2(8889);
    EventLoop loop2;
    ChatServer server2(&loop2, listenAddr2, "ChatServer2");
    server2.start();

    // 运行事件循环
    std::thread t1([&]() { loop1.loop(); });
    std::thread t2([&]() { loop2.loop(); });

    t1.join();
    t2.join();

    return EXIT_SUCCESS;
}
#endif


/*
    手动选择开启服务器数量及其相应的IP地址和端口号;
    形如"./~/ChatServer/bin/app 127.0.0.1 6000"。
*/

#if 1
int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "用法: " << argv[0] << " <IP地址> <端口号>\n";
        return EXIT_FAILURE;
    }
    
    // 注册信号处理
    signal(SIGINT, resetHandler);
    
    // 配置日志
    muduo::Logger::setLogLevel(muduo::Logger::INFO);
    LOG_INFO << "服务器启动中...";
    
    // 解析命令行参数
    const char* ip = argv[1];
    uint16_t port = static_cast<uint16_t>(std::atoi(argv[2]));
    
    // 创建事件循环
    muduo::net::EventLoop loop;
    muduo::net::InetAddress listenAddr(ip, port);
    
    // 创建服务器
    ChatServer server(&loop, listenAddr, "ChatServer");
    server.start();
    
    LOG_INFO << "服务器已启动, 监听地址: " << ip << ":" << port;
    
    // 进入事件循环
    loop.loop();
    
    return EXIT_SUCCESS;
}
#endif