include(FetchContent)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP OFF
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(unit_tests
    test_index.cpp
    test_index_leaf_node.cpp
    test_page.cpp
)

target_include_directories(unit_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(unit_tests
    PRIVATE
        GTest::gtest_main
        donut-db-lib
)

include(GoogleTest)
gtest_discover_tests(unit_tests)
