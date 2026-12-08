#include"db.hpp"

#include "db_config.local.hpp"

    // 初始化数据库连接
    MySQL::MySQL()
    {
        _conn = mysql_init(nullptr);
        if (_conn == nullptr)
        {
            LOG_ERROR << "mysql_init failed";
        }
    }
    // 释放数据库连接资源
    MySQL::~MySQL()
    {
        if(_conn != nullptr) 
        {
            mysql_close(_conn);
        }
    }
    // 连接数据库
    bool MySQL::connect()
    {
        MYSQL* p = mysql_real_connect(_conn, server.c_str(), user.c_str(), 
                                      password.c_str(), dbname.c_str(), port, nullptr, 0);
        if(p != nullptr)
        {
            // 设置字符集
            mysql_query(_conn, "set names gbk");
            // 打印连接成功日志
            LOG_INFO << "connect mysql success!";
        }
        else
            LOG_ERROR << "connect mysql failed: " << mysql_error(_conn);   // 打印连接失败日志
        return p != nullptr;
    }
    // 更新操作
    bool MySQL::update(string sql)
    {
        if(mysql_query(_conn, sql.c_str()))
        {
            LOG_ERROR << __FILE__ << ":" << __LINE__ << " " << sql
                      << " 更新失败: " << mysql_error(_conn);
            return false;
        }
        return true;
    }
    // 查询操作
    MYSQL_RES *MySQL::query(string sql)
    {
        if(mysql_query(_conn, sql.c_str()))
        {
            LOG_ERROR << __FILE__ << ":" << __LINE__ << " " << sql
                      << " 查询失败: " << mysql_error(_conn);
            return nullptr;
        }
        return mysql_store_result(_conn);
    }
    // 获取连接
    MYSQL* MySQL::getConnection()
    {
        return _conn;
    }