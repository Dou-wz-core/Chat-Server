#include"chatserver.hpp"
#include"chatservice.hpp"
#include"muduo/net/Channel.h"
#include"muduo/net/EventLoop.h"
#include<arpa/inet.h>
#include<cstdint>
#include<fcntl.h>
#include<iostream>
#include<signal.h>
#include<unistd.h>

namespace
{
    int signalPipeWriteFd = -1;

    bool parsePort(const char* text, std::uint16_t& port)
    {
        if (text == nullptr || *text == '\0')
        {
            return false;
        }

        unsigned int value = 0;
        for (const char* digit = text; *digit != '\0'; ++digit)
        {
            if (*digit < '0' || *digit > '9')
            {
                return false;
            }

            value = value * 10 + static_cast<unsigned int>(*digit - '0');
            if (value > 65535)
            {
                return false;
            }
        }

        if (value == 0)
        {
            return false;
        }

        port = static_cast<std::uint16_t>(value);
        return true;
    }

    // 处理服务器退出信号
    void signalHandler(int)
    {
        // 信号处理函数只负责通知事件循环，不直接执行数据库和业务清理
        const char signalByte = 1;
        if (signalPipeWriteFd != -1)
        {
            // 将信号写入管道，通知事件循环处理
            ssize_t result = write(signalPipeWriteFd, &signalByte, sizeof(signalByte));
            (void)result;   // 忽略write的返回值，避免编译器警告
        }
    }
}

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        std::cerr << "用法: " << argv[0] << " <IPv4地址> <端口>\n"
                  << "示例: " << argv[0] << " 0.0.0.0 6000" << std::endl;
        return 1;
    }

    in_addr listenIp{};
    if (inet_pton(AF_INET, argv[1], &listenIp) != 1)
    {
        std::cerr << "无效的IPv4地址: " << argv[1] << std::endl;
        return 1;
    }

    std::uint16_t port = 0;
    if (!parsePort(argv[2], port))
    {
        std::cerr << "无效端口号: " << argv[2] << "（请输入1到65535之间的整数）" << std::endl;
        return 1;
    }

    // 创建自管道，将退出信号安全地转交给事件循环处理
    int signalPipe[2];
    if (pipe(signalPipe) == -1) { return 1; }   // 创建管道失败，退出程序       

    // 设置管道读端为非阻塞，避免事件循环回调被阻塞
    int flags = fcntl(signalPipe[0], F_GETFL, 0);   // 获取当前文件状态标志
    // 如果获取文件状态标志失败，或者设置非阻塞失败，则关闭管道并退出程序
    if (flags == -1 || fcntl(signalPipe[0], F_SETFL, flags | O_NONBLOCK) == -1)
    {
        close(signalPipe[0]);
        close(signalPipe[1]);
        return 1;
    }

    // 保存管道写端的文件描述符，供信号处理函数使用
    signalPipeWriteFd = signalPipe[1];  
    // 配置信号配置结构体
    struct sigaction action {};         
    action.sa_handler = signalHandler;  // 设置信号处理函数为signalHandler
    sigemptyset(&action.sa_mask);       // 清空信号集，确保在处理信号时不屏蔽其他信号
    action.sa_flags = 0;                // 设置为默认行为，不使用特殊标志
    // 注册服务器退出信号
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);
    /*
    int sigaction(
        int signum,
        const struct sigaction* action,
        struct sigaction* oldAction
    );
    */

    // 服务器启动时清理上次异常退出遗留的在线状态（也会做resetState()，将所有用户状态重置为离线）
    ChatService::instance();

    // 1.创建事件循环对象
    EventLoop loop;
    // 2.创建InetAddress对象，设置IP和Port
    InetAddress listenAddr(argv[1], port);
    // 3.创建服务器对象
    ChatServer server(&loop, listenAddr, "ChatServer");

    // 退出信号到达后，在事件循环线程中执行清理工作
    Channel signalChannel(&loop, signalPipe[0]);
    signalChannel.setReadCallback([&](Timestamp)
    {
        char signalByte;
        // 读取管道中的信号字节，确保管道被清空
        while (read(signalPipe[0], &signalByte, sizeof(signalByte)) > 0) {}
        
        LOG_INFO << "服务器收到退出信号";
        ChatService::instance()->reset();   // 清理在线用户状态和数据库状态
        loop.quit();    // 退出事件循环，结束服务器运行
    });
    // 启用管道读事件的监听
    signalChannel.enableReading();  

    // 4.启动服务器
    server.start();
    // 5.启动事件循环
    loop.loop();

    // 关闭信号管道并释放相关资源
    signalChannel.disableAll();
    close(signalPipe[0]);
    close(signalPipe[1]);
    signalPipeWriteFd = -1;
}