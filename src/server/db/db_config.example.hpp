#pragma once

#include <string>

// 复制为 db_config.local.hpp 后填写本机数据库连接信息。
static const std::string server = "127.0.0.1";
static const std::string user = "chat_user";
static const std::string password = "CHANGE_ME";
static const std::string dbname = "chat";
static const unsigned int port = 3306;
