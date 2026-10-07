add_library(donut-db-lib
    src/buffer_pool_manager.cpp
    src/disk_manager.cpp
    src/lru_replacer.cpp
    src/page.cpp
)

target_include_directories(donut-db-lib
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_include_directories(donut-db-lib
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)
