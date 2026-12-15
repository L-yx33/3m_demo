set(M3_TEST_SOURCES
    test_board.cpp
    test_match_finder.cpp
    test_gravity_resolver.cpp
    test_board_fill.cpp
    test_deadlock_detector.cpp
    test_game_session.cpp
    test_object_pool.cpp
)

add_executable(m3core_test ${M3_TEST_SOURCES})

target_link_libraries(m3core_test PRIVATE m3core GTest::gtest_main)
target_include_directories(m3core_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(m3core_test PRIVATE ${M3_WARNINGS})

include(GoogleTest)
gtest_discover_tests(m3core_test)
