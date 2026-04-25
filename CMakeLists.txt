cmake_minimum_required(VERSION 3.20)
project(TinyKV VERSION 1.0.0 LANGUAGES CXX)

# 设置 C++ 标准为 C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------
# 编译器特定的编译选项配置
# ---------------------------------------------------------
function(apply_my_compile_settings target_name)
    if(MSVC)
        # /W4: 高级别警告, /WX: 警告转错误
        target_compile_options(${target_name} PRIVATE /W4 /WX)
        
        # 只在非 Release 模式下开启 ASan (抓虫用，性能测试不用)
        if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
            target_compile_options(${target_name} PRIVATE /fsanitize=address)
            target_link_options(${target_name} PRIVATE /INFERASANLIBS)
        endif()
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Werror)
        if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
            target_compile_options(${target_name} PRIVATE -fsanitize=address)
            target_link_options(${target_name} PRIVATE -fsanitize=address)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------
# 1. 定义我们的核心库 Target (TinyKV_lib)
# ---------------------------------------------------------
add_library(TinyKV_lib INTERFACE)

# 为核心库指定头文件搜索路径
# PUBLIC 表示：谁链接了 TinyKV_lib，谁就能包含 include 里的头文件
target_include_directories(TinyKV_lib INTERFACE 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# ---------------------------------------------------------
# 2. 添加子目录
# ---------------------------------------------------------
# 开启测试支持
enable_testing()
include(FetchContent)

FetchContent_Declare(
    googletest
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/googletest
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

FetchContent_Declare(
    google_benchmark
    URL https://github.com/google/benchmark/archive/refs/heads/main.zip
)
FetchContent_MakeAvailable(google_benchmark)

add_subdirectory(benchmarks)
add_subdirectory(apps)
add_subdirectory(tests)