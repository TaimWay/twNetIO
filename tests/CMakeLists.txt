cmake_minimum_required(VERSION 3.12)
project(twNetIO-tests VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Find cmocka
find_package(cmocka QUIET)
if(NOT cmocka_FOUND)
    find_library(CMOCKA_LIBRARY cmocka)
    find_path(CMOCKA_INCLUDE_DIR cmocka.h)
    if(CMOCKA_LIBRARY AND CMOCKA_INCLUDE_DIR)
        add_library(cmocka::cmocka UNKNOWN IMPORTED)
        set_target_properties(cmocka::cmocka PROPERTIES
            IMPORTED_LOCATION "${CMOCKA_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${CMOCKA_INCLUDE_DIR}"
        )
    else()
        message(FATAL_ERROR "cmocka not found. Install it via your package manager or vcpkg.")
    endif()
endif()

# Test sources
set(TEST_SOURCES
    test_main.c
    test_global.c
    test_error.c
    test_session.c
    test_response.c
    test_request.c
)

# Source files from parent
set(NETIO_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/global.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/error.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/log.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/session.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/request.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/response.c
)

add_executable(tests ${TEST_SOURCES} ${NETIO_SOURCES})

target_include_directories(tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

find_package(CURL 7.68.0 REQUIRED)

target_link_libraries(tests
    cmocka::cmocka
    CURL::libcurl
)

target_compile_options(tests PRIVATE -g -O0 -Wall -Wextra)

# Coverage (GCC/Clang only)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tests PRIVATE --coverage)
    target_link_options(tests PRIVATE --coverage)
endif()

enable_testing()
add_test(NAME twNetIO-unit-and-integration COMMAND tests)
