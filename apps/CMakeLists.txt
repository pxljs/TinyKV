add_executable(TinyKV_app main.cpp)

# 链接核心库，自动继承其 PUBLIC 的头文件路径
target_link_libraries(TinyKV_app PRIVATE TinyKV_lib)

apply_my_compile_settings(TinyKV_app)