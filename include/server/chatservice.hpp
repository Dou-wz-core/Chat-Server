// 业务逻辑类，负责处理聊天服务器的业务逻辑，包括用户登录、注册、消息处理等功能。
#ifndef CHATSERVICE_H
#define CHATSERVICE_H

#include<unordered_map>
#include<mutex>
#include<functional>
#include "muduo/net/TcpConnection.h"
#include "muduo/base/Logging.h"
#include "json.hpp"
#include "public.hpp"
#include<iostream>
#include<functional>
#include<memory>

#include "usermodel.hpp"
#include "offlinemessagemodel.hpp"
#include "friendmodel.hpp"
#include "groupmodel.hpp"
#include "redis.hpp"

using namespace std;
using namespace muduo;
using namespace muduo::net;
using json = nlohmann::json;

// 处理消息的事件回调方法类型
using MsgHandler = std::function<void(const TcpConnectionPtr&, json&, Timestamp)>;

// 聊天服务器业务类：聊天业务和用户业务
class ChatService
{
public:
    // 获取单例对象的接口函数
    static ChatService* instance(); // 获取单例对象
    // 登录业务
    void login(const TcpConnectionPtr& conn, json& js, Timestamp time);
    // 注册业务
    void reg(const TcpConnectionPtr& conn, json& js, Timestamp time);
    // 注销业务
    void logout(const TcpConnectionPtr& conn, json& js, Timestamp time);


    // 服务器异常退出，业务重置方法
    void reset();
    // 处理客户端断开连接
    void clientClose(const TcpConnectionPtr& conn);
    // 获取消息对应的处理器
    MsgHandler getHandler(int msgid);
    
    // 一对一聊天业务
    void oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time);
    // 添加好友业务
    void addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 创建群组业务
    void createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    // 加入群组业务
    void addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    // 群组聊天业务
    void groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 处理客户端异常退出
    void handleClientCloseException(const TcpConnectionPtr& conn);
    // 处理Redis订阅到的跨服务器消息
    void handleRedisSubscribeMessage(int userid, string message);



private:
    // 存储 消息id 及其对应的 业务处理回调
    unordered_map<int, MsgHandler> _msgHandlerMap; 
    // 存储在线用户的通信连接
    unordered_map<int, TcpConnectionPtr> _userConnMap;
    // 互斥锁，保证_userConnMap的线程安全
    mutex _userConnMapMutex;
    
    ChatService();
    ~ChatService();

    // 数据库操作对象 
    UserModel _userModel;       // User表操作类对象  
    OfflineMsgModel _offlineMsgModel;   // OfflineMsg表操作类对象   
    FriendModel _friendModel;   // Friend表操作类对象
    GroupModel _groupModel;     // Group/GroupUser表操作类对象

    // redis操作对象
    Redis _redis; 
};


#endif