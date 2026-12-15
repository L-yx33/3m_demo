add_executable(m3core_test test_main.cpp)
target_link_libraries(m3core_test PRIVATE m3core)
target_compile_options(m3core_test PRIVATE ${M3_WARNINGS})
add_test(NAME m3core_test COMMAND m3core_test)
