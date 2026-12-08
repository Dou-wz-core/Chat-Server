#include"chatservice.hpp"
#include<vector>

namespace
{
    // 发送错误消息的辅助函数
    void sendError(const TcpConnectionPtr& conn, int ackMsgId, const string& message)
    {
        json response;
        response["msgid"] = ackMsgId;
        response["errno"] = 1;
        response["errmsg"] = message;
        conn->send(response.dump() + "\n");
    }
}

// 获取单例对象的接口函数(线程安全的懒汉式单例模式)
ChatService* ChatService::instance()
{
    static ChatService service;
    return &service;
}

// 注册消msgid息以及绑定对应的Handler回调操作
ChatService::ChatService()
{
    if (!_userModel.resetState())
    {
        LOG_ERROR << "failed to reset all user states";
    }

    // 用户基本业务相关事件处理回调注册
    _msgHandlerMap.insert({LOGIN_MSG,  std::bind(&ChatService::login, this, _1, _2, _3)});
    _msgHandlerMap.insert({REG_MSG, std::bind(&ChatService::reg, this, _1, _2, _3)});
    _msgHandlerMap.insert({LOGOUT_MSG, std::bind(&ChatService::logout, this, _1, _2, _3)});
    _msgHandlerMap.insert({ONE_CHAT_MSG, std::bind(&ChatService::oneChat, this, _1, _2, _3)});
    _msgHandlerMap.insert({ADD_FRIEND_MSG, std::bind(&ChatService::addFriend, this, _1, _2, _3)});
    
    // 群组相关业务的注册
    _msgHandlerMap.insert({CREATE_GROUP_MSG, std::bind(&ChatService::createGroup, this, _1, _2, _3)});
    _msgHandlerMap.insert({ADD_GROUP_MSG, std::bind(&ChatService::addGroup, this, _1, _2, _3)});
    _msgHandlerMap.insert({GROUP_CHAT_MSG, std::bind(&ChatService::groupChat, this, _1, _2, _3)});
    
    // 连接redis服务器
    if (_redis.connect())
    {
        // 设置上报消息的回调
        _redis.init_notify_handler(std::bind(&ChatService::handleRedisSubscribeMessage, this, _1, _2));
    }
    else
        LOG_ERROR << "Redis connection failed!";


}

// 服务器异常退出，业务重置方法
void ChatService::reset()
{
    // 清理在线用户连接
    {
        lock_guard<mutex> lock(_userConnMapMutex);
        _userConnMap.clear();
    }
    // 将数据库中的用户状态全部重置为离线
    if (!_userModel.resetState())
    {
        LOG_ERROR << "failed to reset all user states during shutdown";
    }
}

ChatService::~ChatService() = default;

// 处理登录业务
void ChatService::login(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    // 检查json中是否包含必要的字段
    if (!js.contains("id") || !js["id"].is_number_integer())
    {
        sendError(conn, LOGIN_MSG_ACK, "登录消息缺少整数类型的id");
        return;
    }
    if (!js.contains("password") || !js["password"].is_string())
    {
        sendError(conn, LOGIN_MSG_ACK, "登录消息缺少字符串类型的password");
        return;
    }

    // 获取用户id和密码并查询数据库
    int id = js["id"].get<int>();
    string password = js["password"];
    User user = _userModel.query(id);
    if (user.getId() == id && user.getsPwd() == password)
    {
        if(user.getState() == "online")
        {
            // 用户已经登录，不允许重复登录
            json js;
            js["msgid"] = LOGIN_MSG_ACK;
            js["errno"] = 2;            // 2表示用户已经登录
            js["errmsg"] = "该账户已经登录，请重新输入账号";
            conn->send(js.dump() + "\n");
            return;
        }
        // 登录成功
        user.setState("online");
        _userModel.updateState(user); // 更新用户状态为在线
        {
            // 线程安全地存储用户的连接信息
            lock_guard<mutex> lock(_userConnMapMutex);
            _userConnMap[user.getId()] = conn;
        }

        // id用户登录成功后，向redis订阅channel(id)
        _redis.subscribe(id);

        // 发送登录成功的响应消息，栈上json对象隔离，会在函数返回时自动销毁
        json js;
        js["msgid"] = LOGIN_MSG_ACK;
        js["errno"] = 0;
        js["errmsg"] = "登录成功";
        js["id"] = user.getId();
        js["name"] = user.getName();
        
        // 查询用户的离线消息并返回给客户端
        vector<string> offlineMsgs = _offlineMsgModel.query(user.getId());
        if (!offlineMsgs.empty())
        {
            js["offlinemsg"] = offlineMsgs;
            // 删除用户的离线消息
            _offlineMsgModel.remove(user.getId());
        }

        // 查询用户的好友信息并返回给客户端
        vector<User> friends = _friendModel.query(user.getId());
        if (!friends.empty())
        {
            js["friends"] = json::array();  // 初始化为一个空的JSON数组
            // 遍历好友列表，将每个好友的信息打包为JSON对象并添加到返回JSON中
            for (const auto& friendUser : friends)
            {
                json friendJson;
                friendJson["id"] = friendUser.getId();
                friendJson["name"] = friendUser.getName();
                friendJson["state"] = friendUser.getState();
                js["friends"].push_back(friendJson);
            }
        }

        // 发送登录成功的响应消息给客户端
        conn->send(js.dump() + "\n");
    }
    else
    {
        // 登录失败
        json js;
        js["msgid"] = LOGIN_MSG_ACK;
        js["errno"] = 1;
        js["errmsg"] = "用户名或密码错误";
        conn->send(js.dump() + "\n");
    }
}  

// 处理注册业务     name, password
void ChatService::reg(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    if (!js.contains("name") || !js["name"].is_string())
    {
        sendError(conn, REG_MSG_ACK, "注册消息缺少字符串类型的name");
        return;
    }
    if (!js.contains("password") || !js["password"].is_string())
    {
        sendError(conn, REG_MSG_ACK, "注册消息缺少字符串类型的password");
        return;
    }

    string name = js["name"];
    string password = js["password"];
    User user;
    user.setName(name);
    user.setPassword(password);
    bool state = _userModel.insert(user);
    if (state)
    {
        // 注册成功
        json js;
        js["msgid"] = REG_MSG_ACK;
        js["errno"] = 0;
        js["id"] = user.getId();
        // conn->send()函数是muduo库的TcpConnection类提供的发送数据的接口函数
        conn->send(js.dump() + "\n");  // dump()函数是json库提供的将json对象转换为字符串的接口函数
    }
    else
    {
        // 注册失败
        json js;
        js["msgid"] = REG_MSG_ACK;
        js["errno"] = 1;
        conn->send(js.dump() + "\n");
    }

}

// 处理注销业务（用户退出登录，但不一定断开TCP连接）
void ChatService::logout(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    if (!js.contains("id") || !js["id"].is_number_integer())
    {
        sendError(conn, LOGOUT_MSG_ACK, "注销消息缺少整数类型的id");
        return;
    }

    // 获取用户id
    int id = js["id"].get<int>();
    bool isCurrentConnection = false;
    {
        // 检查当前连接是否已经登录该用户
        lock_guard<mutex> lock(_userConnMapMutex);
        auto it = _userConnMap.find(id);
        if (it != _userConnMap.end() && it->second == conn)
        {
            isCurrentConnection = true;
            _userConnMap.erase(it);
        }
    }

    // 用户注销，在redis中取消订阅channel(id)
    _redis.unsubscribe(id);

    if (!isCurrentConnection)
    {
        sendError(conn, LOGOUT_MSG_ACK, "当前连接未登录该用户");
        return;
    }

    // 更新用户状态为离线
    User user = _userModel.query(id);
    if (user.getId() != id)
    {
        sendError(conn, LOGOUT_MSG_ACK, "用户不存在");
        return;
    }
    user.setState("offline");

    if (!_userModel.updateState(user))
    {
        sendError(conn, LOGOUT_MSG_ACK, "注销失败，请稍后重试");
        return;
    }

    // 发送注销成功的响应消息
    json response;
    response["msgid"] = LOGOUT_MSG_ACK;
    response["errno"] = 0;
    response["errmsg"] = "注销成功";
    conn->send(response.dump() + "\n");
}

// 处理客户端断开TCP连接/退出
void ChatService::clientClose(const TcpConnectionPtr& conn)
{
    int id = -1;
    {
        // 线程安全地查找_userConnMap中的用户连接并移除
        lock_guard<mutex> lock(_userConnMapMutex);
        for (auto it = _userConnMap.begin(); it != _userConnMap.end(); ++it)
        {
            if (it->second == conn)
            {
                // 找到了对应的用户连接，获取用户id并从_userConnMap中移除
                id = it->first;
                _userConnMap.erase(it);
                break;
            }
        }
    }   // 释放锁，避免在更新用户状态时持有锁，防止潜在的死锁问题

    // 用户注销，在redis中取消订阅channel(id)
    _redis.unsubscribe(id);

    if (id == -1)
        return; // 没有找到对应的用户连接，直接返回

    // 更新用户状态为离线
    User user = _userModel.query(id);
    if (user.getId() == id)
    {
        user.setState("offline");
        _userModel.updateState(user);
    }
}

// 根据msgid获取消息对应的处理器
MsgHandler ChatService::getHandler(int msgid)
{
    auto it = _msgHandlerMap.find(msgid);
    // msgid没有对应的事件处理回调，记录错误日志
    if (it == _msgHandlerMap.end())
    {
        LOG_ERROR << "msgid:" << msgid << " can not find handler!";
        // 返回一个默认的处理器，空操作
        return [=](const TcpConnectionPtr& conn, json& js, Timestamp time)
        {
            LOG_DEBUG << "msgid:" << msgid << " can not find handler!";
            sendError(conn, ERROR_MSG, "不支持的msgid: " + to_string(msgid));
        };
    }
    else
        return it->second;  // 返回对应的处理器
}

// 一对一聊天业务
void ChatService::oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int toid = js["to"].get<int>();  // 获取消息接收者的id
    User user = _userModel.query(toid);
    if (user.getId() != toid)
    {
        sendError(conn, ONE_CHAT_MSG_ACK, "接收用户不存在");
        return;
    }

    // 获取接收者的连接信息
    TcpConnectionPtr targetConn;     
    {
        // 线程安全地查找接收者的连接信息
        lock_guard<mutex> lock(_userConnMapMutex);
        auto it = _userConnMap.find(toid);
        if (it != _userConnMap.end())
        {
            targetConn = it->second;
        }
    }   // 释放锁，避免在发送消息时持有锁_userConnMapMutex

    // toid在线，转发消息
    if (targetConn) 
    {
        targetConn->send(js.dump() + "\n");    // dump()将json对象转换为字符串
    }
    else if (user.getState() == "online")
    {
        // 接收者在线但连接不在本服务器，通过Redis转发
        if (!_redis.publish(toid, js.dump()))
        {
            sendError(conn, ONE_CHAT_MSG_ACK, "对方在线，但消息转发失败");
            return;
        }
    }
    else
    {
        // toid不在线，存储离线消息到离线消息表中
        if (!_offlineMsgModel.insert(toid, js.dump()))
        {
            sendError(conn, ONE_CHAT_MSG_ACK, "对方不在线，离线消息保存失败");
            return;
        }
        LOG_DEBUG << "用户" << toid << "不在线，消息已存储为离线消息";
    }

    json response;
    response["msgid"] = ONE_CHAT_MSG_ACK;
    response["errno"] = 0;
    response["errmsg"] = targetConn || user.getState() == "online"
                             ? "消息已转发给在线用户"
                             : "对方不在线，消息已保存";
    conn->send(response.dump() + "\n");
}

// 将其他服务器通过Redis发布的消息转发给本机在线用户
void ChatService::handleRedisSubscribeMessage(int userid, string message)
{
    TcpConnectionPtr targetConn;
    {
        lock_guard<mutex> lock(_userConnMapMutex);
        auto it = _userConnMap.find(userid);
        if (it != _userConnMap.end())
            targetConn = it->second;
    }

    if (targetConn)
        targetConn->send(message + "\n");
    else
        LOG_DEBUG << "Redis消息接收用户" << userid << "当前没有本机连接";
}

// 添加好友业务
void ChatService::addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = js["id"].get<int>();         // 获取发送者id 
    int friendid = js["friendid"].get<int>(); // 获取好友id
    // friend关系存储到数据库中
    if (!_friendModel.insert(userid, friendid))
    {
        sendError(conn, ADD_FRIEND_MSG_ACK, "添加好友失败，请检查用户编号或关系是否已存在");
        return;
    }

    // 发送添加好友成功的响应消息
    json response;
    response["msgid"] = ADD_FRIEND_MSG_ACK;
    response["errno"] = 0;
    response["errmsg"] = "添加好友成功";
    conn->send(response.dump() + "\n");
}

/*群组聊天相关业务*/
// 创建群组业务
void ChatService::createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{   
    int userid = js["id"].get<int>();     // 获取创建者id
    string groupName = js["groupname"];   // 群组名称
    string groupDesc = js["groupdesc"];   // 群组描述
    // 组装群组信息
    Group group;
    group.setName(groupName);
    group.setDesc(groupDesc);

    // 创建群组并将群组信息存储到数据库中
    if (_groupModel.createGroup(group))
    {
        // 创建群组成功，将创建者加入群组并设置为创建者
        if (!_groupModel.addGroup(group.getId(), userid, "creator"))
        {
            json response;
            response["msgid"] = CREATE_GROUP_MSG_ACK;
            response["errno"] = 1;
            response["errmsg"] = "群组已创建，但创建者加入群组失败";
            response["groupid"] = group.getId();
            conn->send(response.dump() + "\n");
            return;
        }

        // 发送创建群组成功的响应消息
        json response;
        response["msgid"] = CREATE_GROUP_MSG_ACK;
        response["errno"] = 0;
        response["errmsg"] = "创建群组成功";
        response["groupid"] = group.getId();
        conn->send(response.dump() + "\n");
    }
    else
    {
        // 创建群组失败，发送错误响应消息
        sendError(conn, CREATE_GROUP_MSG_ACK, "创建群组失败，请稍后重试");
    }
}

// 加入群组业务
void ChatService::addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = js["id"].get<int>();         // 获取加入者id
    int groupid = js["groupid"].get<int>();   // 获取群组id

    // 将用户加入群组，设置为普通成员
    if (!_groupModel.addGroup(groupid, userid, "normal"))
    {
        sendError(conn, ADD_GROUP_MSG_ACK, "加入群组失败，请确认群号有效且尚未加入");
        return;
    }

    // 发送加入群组成功的响应消息
    json response;
    response["msgid"] = ADD_GROUP_MSG_ACK;
    response["errno"] = 0;
    response["errmsg"] = "加入群组成功";
    conn->send(response.dump() + "\n");
}

// 群组聊天业务
void ChatService::groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = js["id"].get<int>();         // 获取发送者id
    int groupid = js["groupid"].get<int>();   // 获取群组id
    // 查询群组成员id，除了发送者自己
    vector<int> groupUsers = _groupModel.queryGroupUsers(userid, groupid);
    if (groupUsers.empty())
    {
        sendError(conn, GROUP_CHAT_MSG_ACK, "没有其他群成员，群消息未发送");
        return;
    }

    int onlineCount = 0;
    int offlineCount = 0;
    int failedCount = 0;
    const string message = js.dump();

    // 遍历群组成员，将消息发送给每个成员
    for (int id : groupUsers)
    {
        // 查找成员的连接信息
        TcpConnectionPtr targetConn;
        {
            lock_guard<mutex> lock(_userConnMapMutex);
            auto it = _userConnMap.find(id);
            if (it != _userConnMap.end())
                targetConn = it->second;
        }
            
        // 成员在线，转发消息
        if (targetConn)
        {
            targetConn->send(js.dump() + "\n");
            ++onlineCount;
        }
        else
        {
            User member = _userModel.query(id);
            if (member.getId() != id)
            {
                ++failedCount;
                LOG_ERROR << "群成员" << id << "不存在，无法投递群聊消息";
            }
            else if (member.getState() == "online")
            {
                // 成员在线但连接不在本服务器，通过Redis发布消息
                if (_redis.publish(id, message))
                    ++onlineCount;
                else
                    ++failedCount;
            }
            // 成员不在线，存储离线消息到离线消息表中
            else if (_offlineMsgModel.insert(id, message))
            {
                ++offlineCount;
                LOG_DEBUG << "用户" << id << "不在线，群聊消息已存储为离线消息";
            }
            else
                ++failedCount;
        }
    }   

    json response;
    response["msgid"] = GROUP_CHAT_MSG_ACK;
    response["errno"] = failedCount == 0 ? 0 : 1;
    response["errmsg"] = failedCount == 0
                             ? "群聊消息处理完成：在线发送" + to_string(onlineCount) +
                                   "人，离线保存" + to_string(offlineCount) + "人"
                             : "群聊消息部分处理：投递失败" +
                                   to_string(failedCount) + "人";
    conn->send(response.dump() + "\n");
}

