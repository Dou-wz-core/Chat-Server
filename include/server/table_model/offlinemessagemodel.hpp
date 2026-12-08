#ifndef OFFLINEMESSAGEMODEL_H
#define OFFLINEMESSAGEMODEL_H
#include"db.hpp"
#include<string>
#include<vector>
using namespace std;

// 离线消息表的操作类
class OfflineMsgModel
{
public:
    // 存储用户的离线消息  
    bool insert(int userid, std::string msg);
    // 查询用户的离线消息
    vector<std::string> query(int userid);
    // 删除用户的离线消息
    void remove(int userid);
};


#endif