# Chat-Server

基于 muduo 网络库的 C++ 聊天项目，包含服务端和命令行客户端，使用 MySQL、Redis 和 JSON 消息。

## 构建依赖

- Linux、C++ 编译器和 CMake。
- muduo、MySQL 客户端开发库、hiredis 和 pthread。
- JSON 头文件已包含在 `thirdparty/` 中。

## 数据库配置

首次克隆后，复制数据库配置模板：

```bash
cp src/server/db/db_config.example.hpp src/server/db/db_config.local.hpp
```

编辑 `src/server/db/db_config.local.hpp`，填写本机数据库地址、账号、密码、数据库名和端口。
该文件已加入 `.gitignore`，真实连接信息仅保留在本机。
修改连接配置后需要重新编译。

运行前需准备项目使用的 MySQL 数据表以及 Redis 服务。
`sql/` 中的现有脚本用于修改表结构，不是完整的数据库初始化脚本。

## 编译

在项目根目录执行：

```bash
cmake -S . -B build
cmake --build build -j2
```

程序输出到 `bin/ChatServer` 和 `bin/ChatClient`。

## 运行

服务端：

```bash
./bin/ChatServer 0.0.0.0 6000
```

另开终端启动客户端，将地址和端口改为实际服务端地址：

```bash
./bin/ChatClient 127.0.0.1 6000
```

## 文件说明

- `include/`、`src/`：项目头文件和源代码。
- `thirdparty/`：第三方 JSON 头文件。
- `sql/`：已有数据库表结构迁移脚本。
- `test/`：测试源代码和流程图。

构建目录、编译产物、日志、编辑器本机配置、本地数据库配置和含账号信息的手工测试记录不纳入版本控制。
