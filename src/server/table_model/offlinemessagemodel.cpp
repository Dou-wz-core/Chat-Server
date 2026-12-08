#include"offlinemessagemodel.hpp"

    // 存储用户的离线消息  
    bool OfflineMsgModel::insert(int userid, std::string msg)
    {
        // 离线消息存储
        // 组装sql语句,存储到用户id对应的离线消息表中
        MySQL mysql;
        if (!mysql.connect())
            return false;

        string escaped(msg.size() * 2 + 1, '\0');
        unsigned long escapedLength = mysql_real_escape_string(
            mysql.getConnection(), &escaped[0], msg.c_str(),
            static_cast<unsigned long>(msg.size()));
        escaped.resize(escapedLength);

        string sql = "insert into `OfflineMessage`(userid, message) values(" +
                     to_string(userid) + ", '" + escaped + "')";
        return mysql.update(sql);
    }

    // 查询用户的离线消息
    vector<std::string> OfflineMsgModel::query(int userid)
    {
        // 实现查询离线消息的逻辑
        vector<std::string> msgs;
        char sql[1024] = {0};
        sprintf(sql, "select message from `OfflineMessage` where userid = %d", userid);
        MySQL mysql;
        if (mysql.connect())
        {
            MYSQL_RES *res = mysql.query(sql);
            if (res != nullptr)
            {
                // 从结果集中获取所有离线消息
                MYSQL_ROW row;
                while ((row = mysql_fetch_row(res)) != nullptr)
                {
                    msgs.push_back(row[0]);
                }
                mysql_free_result(res);
            }
        }
        return msgs;
    }
    
    // 删除用户的离线消息
    void OfflineMsgModel::remove(int userid)
    {
        // 实现删除离线消息的逻辑
        char sql[1024] = {0};
        sprintf(sql, "delete from `OfflineMessage` where userid = %d", userid);

        MySQL mysql;
        if (mysql.connect())
            mysql.update(sql);
    }