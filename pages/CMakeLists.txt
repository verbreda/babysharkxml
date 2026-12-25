cmake_minimum_required(VERSION 3.13)

file(GLOB CPP_SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(pageslib STATIC ${CPP_SOURCES})
target_include_directories(pageslib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src
    ${CURSES_INCLUDE_DIRS})
target_link_libraries(pageslib PUBLIC pcap_iface_mgr)
target_compile_options(pageslib PRIVATE -Wall -Wextra -Wvla)
