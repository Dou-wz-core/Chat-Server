# 定义SRC_LIST变量，存储当前目录下所有的源文件
aux_source_directory(. SRC_LIST)
# DB_LIST变量，存储当前目录下db子目录下所有的源文件
aux_source_directory(./db DB_LIST)
# TABLE_MODEL_LIST变量，存储当前目录下table_model子目录下所有的源文件
aux_source_directory(./table_model TABLE_MODEL_LIST)
# REDIS_LIST变量，存储当前目录下redis子目录下所有的源文件
aux_source_directory(./redis REDIS_LIST)

# 指定生成可执行文件
add_executable(ChatServer ${SRC_LIST} ${DB_LIST} ${TABLE_MODEL_LIST} ${REDIS_LIST})
# 指定可执行ChatServer目标程序，需要链接的.so库文件
target_link_libraries(ChatServer muduo_net muduo_base mysqlclient hiredis pthread)