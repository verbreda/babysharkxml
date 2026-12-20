cmake_minimum_required(VERSION 3.13)
project(babysharkxml VERSION 1.0 LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
find_package(Curses REQUIRED)
find_path(PCAP_INCLUDE_DIR pcap.h)
find_library(PCAP_LIBRARY pcap)
if(NOT PCAP_INCLUDE_DIR OR NOT PCAP_LIBRARY)
    message(FATAL_ERROR "libpcap development files are required")
endif()

file(GLOB CPP_SOURCES CONFIGURE_DEPENDS src/*.cpp)
set(CORE_SOURCES ${CPP_SOURCES})
list(REMOVE_ITEM CORE_SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.24")
    set(CMAKE_COLOR_DIAGNOSTICS ON)
endif()

add_compile_definitions(VERSION=\"${CMAKE_PROJECT_VERSION}\")

# Shared pcap/interface library, vendored as the third_party/pcap_iface_mgr
# submodule. Build its tests only when building it standalone.
set(PCAP_IFACE_MGR_BUILD_TESTS OFF CACHE BOOL
    "Build pcap_iface_mgr tests" FORCE)
add_subdirectory(third_party/pcap_iface_mgr
                 ${CMAKE_CURRENT_BINARY_DIR}/pcap_iface_mgr)

add_subdirectory(pages)

add_library(babysharkcore STATIC ${CORE_SOURCES})
target_include_directories(babysharkcore
    PUBLIC src pages/src ${PCAP_INCLUDE_DIR} ${CURSES_INCLUDE_DIRS})
target_compile_options(babysharkcore PRIVATE
    -Wall -Wextra
    $<$<CONFIG:Release>:-Werror>)
target_link_libraries(babysharkcore
    PUBLIC pcap_iface_mgr ${PCAP_LIBRARY} ${CURSES_LIBRARIES} Threads::Threads)

# Build main executable
add_executable(${CMAKE_PROJECT_NAME} src/main.cpp ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE src pages/src)
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -Wall -Wextra)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE pageslib babysharkcore)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/help.cpp
    DEPENDS ${CMAKE_SOURCE_DIR}/help.txt
    COMMAND ${CMAKE_SOURCE_DIR}/scripts/gen_help_cpp.sh ${CMAKE_SOURCE_DIR}/help.txt ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)

if(BUILD_TESTING)
    add_executable(babyshark_packet_tests tests/packet_tests.cpp)
    target_link_libraries(babyshark_packet_tests PRIVATE babysharkcore)
    target_compile_options(babyshark_packet_tests PRIVATE -Wall -Wextra)
    target_compile_definitions(babyshark_packet_tests PRIVATE
        BABYSHARK_CONFIG_DIR="${CMAKE_SOURCE_DIR}/babyshark_cfgs")
    add_test(NAME packet_regressions COMMAND babyshark_packet_tests)

    add_executable(babyshark_signal_tests
        tests/signal_tests.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)
    target_link_libraries(babyshark_signal_tests PRIVATE pageslib babysharkcore)
    target_compile_options(babyshark_signal_tests PRIVATE -Wall -Wextra)
    add_test(NAME signal_shutdown COMMAND babyshark_signal_tests)
endif()

#Install instructions for main executable
install(TARGETS ${CMAKE_PROJECT_NAME}
COMPONENT linapp
DESTINATION "/usr/sbin"
CONFIGURATIONS Release Debug)

install(CODE
    "execute_process(COMMAND ${CMAKE_SOURCE_DIR}/scripts/postinst)"
    COMPONENT linapp)

# Build debian package
SET(CPACK_GENERATOR "DEB")
SET(CPACK_DEBIAN_PACKAGE_MAINTAINER "David Verbree") #required
SET(CPACK_DEBIAN_PACKAGE_DEPENDS "libpcap-dev (>=1.0), libncurses-dev (>=6.0), libc6-dev (>=2.0)")
SET(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_SOURCE_DIR}/scripts/postinst;")
INCLUDE(CPack)

