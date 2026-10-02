cmake_minimum_required(VERSION 3.16)

project(donut-db LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(LIB_TYPE "STATIC" CACHE STRING "Library type: STATIC or SHARED")

add_subdirectory(src)

option(BUILD_TESTING "Build unit tests" ON)
if (BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
