cmake_minimum_required(VERSION 3.12)
project(twNetIO VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(SOURCES
    src/global.c
    src/error.c
    src/log.c
    src/session.c
    src/request.c
    src/response.c
)

add_library(netio STATIC ${SOURCES})

target_include_directories(netio
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

find_package(CURL 7.68.0 REQUIRED)

target_link_libraries(netio PUBLIC CURL::libcurl)

target_compile_options(netio PRIVATE
    $<$<CONFIG:Debug>:-g -O0 -Wall -Wextra -Wpedantic>
    $<$<CONFIG:Release>:-O3 -DNDEBUG>
)

# Install rules
include(GNUInstallDirs)

install(TARGETS netio
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/twNetIO
    FILES_MATCHING PATTERN "*.h"
)

# pkg-config
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/netio.pc.in
    ${CMAKE_CURRENT_BINARY_DIR}/netio.pc
    @ONLY
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/netio.pc
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)
