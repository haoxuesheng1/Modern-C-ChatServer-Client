cmake_minimum_required(VERSION 3.20)
project(chat)

include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(${PROJECT_SOURCE_DIR}/thirdparty)

# 指定库搜索路径（动/静态库所在目录）
link_directories(${PROJECT_SOURCE_DIR}/lib)

# 设置动/静态库输出路径
set(LIBRARY_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/lib)

# 设置可执行程序输出路径
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)


add_subdirectory(src)
add_subdirectory(test)