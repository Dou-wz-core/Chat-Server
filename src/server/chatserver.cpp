#include"chatserver.hpp"
#include<functional>
#include<string>
#include"json.hpp"
#include"chatservice.hpp"
#include"muduo/base/Logging.h"
using namespace std;
using namespace placeholders;
using json = nlohmann::json;

// 初始化服务器对象
ChatServer::ChatServer(EventLoop* loop,         // 事件循环对象
                       const InetAddress& listenAddr,    // IP + Port
                       const string& nameArg)   // 服务器名字
     : _loop(loop),
       _server(loop, listenAddr, nameArg)
    {
     // 注册用户连接的创建和断开回调
     _server.setConnectionCallback(std::bind(&ChatServer::onConnection,
                                     this, _1));
     // 注册用户读写事件回调
     _server.setMessageCallback(std::bind(&ChatServer::onMessage, 
                                     this, _1 ,_2, _3));
    
     // 设置服务器端的线程数量 1个I/O线程 3个worker线程
     _server.setThreadNum(4);
    }

// 启动服务
void ChatServer::start()
{
    _server.start();
}

// 上报连接相关信息的回调函数
void ChatServer::onConnection(const TcpConnectionPtr& conn)
{
    if (conn->connected())
    {
        LOG_INFO << "新连接建立: " << conn->peerAddress().toIpPort();
    }
    // 客户端断开连接
    else
    {
        LOG_INFO << "连接断开: " << conn->peerAddress().toIpPort();
        ChatService::instance()->clientClose(conn);
        conn->shutdown(); // 主动关闭连接
        // _loop->quit();  // 退出事件循环
    }
}       
// 上报读写事件相关信息的回调函数
void ChatServer::onMessage(const TcpConnectionPtr& conn,
                           Buffer* buffer,     
                           Timestamp time)
{
    while (const char* eol = buffer->findEOL())
    {
        // 处理粘包问题，按行读取数据
        string buf(buffer->peek(), eol);    // 读取一行数据
        buffer->retrieve(eol - buffer->peek() + 1); // 将缓冲区中已读取的数据删除
        if (buf.empty() || buf == "\r")     // 过滤空行
            continue;

        try
        {
            // 解析json数据
            json js = json::parse(buf);
            // 检查解析后的json是否为对象类型 {...}
            if (!js.is_object())
            {
                LOG_ERROR << "message must be a JSON object";
                json response = {
                    {"msgid", ERROR_MSG},
                    {"errno", 1},
                    {"errmsg", "消息必须是JSON对象"}
                };
                conn->send(response.dump() + "\n");
                continue;
            }
            // 检查msgid是否存在且为整数类型
            if (!js.contains("msgid") || !js["msgid"].is_number_integer())
            {
                LOG_ERROR << "message must contain an integer msgid";
                json response = {
                    {"msgid", ERROR_MSG},
                    {"errno", 1},
                    {"errmsg", "消息必须包含整数类型的msgid"}
                };
                conn->send(response.dump() + "\n");
                continue;
            }

            // 解析成功
            // 根据msgid获取对应的处理器
            auto msgHandler = ChatService::instance()->getHandler(js["msgid"].get<int>());
            msgHandler(conn, js, time);
        }
        // 处理json解析错误异常：json不合法 {"..."
        catch (const json::parse_error& error)
        {
            LOG_ERROR << "invalid JSON message: " << error.what();
            json response = {
                {"msgid", ERROR_MSG},
                {"errno", 1},
                {"errmsg", "JSON格式错误"}
            };
            conn->send(response.dump() + "\n");
        }
        // 处理json类型错误异常
        catch (const json::type_error& error)
        {
            LOG_ERROR << "invalid JSON message type: " << error.what();
            json response = {
                {"msgid", ERROR_MSG},
                {"errno", 1},
                {"errmsg", "JSON字段类型错误"}
            };
            conn->send(response.dump() + "\n");
        }
    }
}
