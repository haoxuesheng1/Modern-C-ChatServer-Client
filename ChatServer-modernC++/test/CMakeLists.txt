# 搜索源文件
aux_source_directory(./ SRC_LIST)

# 生成可执行程序
add_executable(app ${SRC_LIST})

target_link_libraries(app ChatServer)