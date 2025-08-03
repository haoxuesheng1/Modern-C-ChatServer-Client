aux_source_directory(./  SRC_SERVER_LIST)

# 生成动(SHARED)/静(STATIC)态库
add_library(ChatServer STATIC ${SRC_SERVER_LIST})

target_link_libraries(ChatServer muduo_net muduo_base mysqlclient hiredis pthread)