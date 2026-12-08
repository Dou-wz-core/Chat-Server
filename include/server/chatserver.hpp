// 服务器
#ifndef CHATSERVER_H
#define CHATSERVER_H

#include "muduo/net/TcpServer.h"
#include "muduo/net/EventLoop.h"
#include "muduo/net/TcpConnection.h"
#include "muduo/net/Buffer.h"
#include <iostream>
using namespace std;
using namespace muduo;
using namespace muduo::net;

// 聊天服务器的主类：网络通信、连接和消息接收
class ChatServer
{
public:
    // 初始化服务器对象
    ChatServer(EventLoop* loop,         // 事件循环对象
               const InetAddress& listenAddr,   // IP + Port
               const string& nameArg);  // 服务器名字

    // 启动服务
    void start();

private:
    // 上报连接相关信息的回调函数
    void onConnection(const TcpConnectionPtr&);
    // 上报读写事件相关信息的回调函数
    void onMessage(const TcpConnectionPtr&,
                     Buffer*,
                     Timestamp);

    EventLoop* _loop;  // 指向事件循环对象的指针
    TcpServer _server; // 组合的muduo库的TcpServer类对象
};

#endif // CHATSERVER_H