cmake_minimum_required(VERSION 3.10)

project(RedisLite VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# Collect sources
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

# Changed to RedisLite
add_executable(redis-lite ${SOURCES})

target_include_directories(redis-lite PRIVATE include)
target_link_libraries(redis-lite PRIVATE Threads::Threads)