add_executable(unit_tests test_kv_store.cpp)

target_link_libraries(unit_tests PRIVATE TinyKV_lib gtest_main)

include(GoogleTest)
gtest_discover_tests(unit_tests)