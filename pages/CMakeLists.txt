cmake_minimum_required(VERSION 3.13)

file(GLOB CPP_SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(pageslib STATIC ${CPP_SOURCES})
target_include_directories(pageslib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/../pcap_iface_mgr/include
    ${CURSES_INCLUDE_DIRS})
target_compile_options(pageslib PRIVATE -Wall -Wextra)
