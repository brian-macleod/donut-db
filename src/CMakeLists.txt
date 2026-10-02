add_library(donut-db-lib ${LIB_TYPE}
    page.cpp
    page.h
    page_header.h
    page_slot.h
)

target_include_directories(donut-db-lib
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)

add_executable(donut-db
    main.cpp
)

target_link_libraries(donut-db
    PRIVATE
        donut-db-lib
)