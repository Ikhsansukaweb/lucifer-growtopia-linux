cmake_minimum_required(VERSION 3.16)
project(zephyr-desktop CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED gtk+-3.0)

set(ZEPHYR_CORE_LIB "${CMAKE_SOURCE_DIR}/../target/debug/libzephyr_core.so")

add_executable(zephyr-desktop src/main.cpp)
target_include_directories(zephyr-desktop PRIVATE
    ${GTK_INCLUDE_DIRS} src)
target_link_libraries(zephyr-desktop PRIVATE
    ${GTK_LIBRARIES} ${ZEPHYR_CORE_LIB} -lpthread -ldl -lm)
target_compile_options(zephyr-desktop PRIVATE ${GTK_CFLAGS_OTHER} -Wall -Wextra)

install(TARGETS zephyr-desktop RUNTIME DESTINATION bin)
