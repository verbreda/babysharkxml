cmake_minimum_required(VERSION 3.13)

set(BABYSHARK_VERSION "1.0" CACHE STRING
    "Application and package version (numeric, optional leading v)")
string(REGEX REPLACE "^v" "" BABYSHARK_VERSION "${BABYSHARK_VERSION}")
if(NOT BABYSHARK_VERSION MATCHES "^[0-9]+(\\.[0-9]+)*$")
    message(FATAL_ERROR
        "BABYSHARK_VERSION must be a numeric version such as 1.0.0")
endif()

project(babysharkxml VERSION ${BABYSHARK_VERSION} LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
find_package(Curses REQUIRED)
find_program(XXD_BIN NAMES xxd)
if(NOT XXD_BIN)
    message(FATAL_ERROR "xxd is required to generate help.cpp")
endif()
find_path(PCAP_INCLUDE_DIR pcap.h)
find_library(PCAP_LIBRARY pcap)
if(NOT PCAP_INCLUDE_DIR OR NOT PCAP_LIBRARY)
    message(FATAL_ERROR "libpcap development files are required")
endif()

option(BABYSHARK_DEB_SETCAP
    "Grant capture capabilities to the installed binary in the DEB postinst"
    ON)

file(GLOB CPP_SOURCES CONFIGURE_DEPENDS src/*.cpp)
set(CORE_SOURCES ${CPP_SOURCES})
list(REMOVE_ITEM CORE_SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.24")
    set(CMAKE_COLOR_DIAGNOSTICS ON)
endif()

option(BABYSHARK_WERROR "Treat compiler warnings as errors" OFF)
if(BABYSHARK_WERROR)
    add_compile_options(-Werror)
endif()

option(BABYSHARK_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
if(BABYSHARK_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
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
target_compile_options(babysharkcore PRIVATE -Wall -Wextra -Wvla)
target_link_libraries(babysharkcore
    PUBLIC pcap_iface_mgr ${PCAP_LIBRARY} ${CURSES_LIBRARIES} Threads::Threads)

# Build main executable
add_executable(${CMAKE_PROJECT_NAME} src/main.cpp ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE src pages/src)
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -Wall -Wextra -Wvla)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE pageslib babysharkcore)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/help.cpp
    DEPENDS ${CMAKE_SOURCE_DIR}/help.txt
    COMMAND ${CMAKE_COMMAND} -E env XXD_BIN=${XXD_BIN}
            ${CMAKE_SOURCE_DIR}/scripts/gen_help_cpp.sh
            ${CMAKE_SOURCE_DIR}/help.txt ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)

if(BUILD_TESTING)
    add_executable(babyshark_packet_tests tests/packet_tests.cpp)
    target_link_libraries(babyshark_packet_tests PRIVATE babysharkcore)
    target_compile_options(babyshark_packet_tests PRIVATE -Wall -Wextra -Wvla)
    target_compile_definitions(babyshark_packet_tests PRIVATE
        BABYSHARK_CONFIG_DIR="${CMAKE_SOURCE_DIR}/configs")
    add_test(NAME packet_regressions COMMAND babyshark_packet_tests)

    add_executable(babyshark_signal_tests
        tests/signal_tests.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/help.cpp)
    target_link_libraries(babyshark_signal_tests PRIVATE pageslib babysharkcore)
    target_compile_options(babyshark_signal_tests PRIVATE -Wall -Wextra -Wvla)
    add_test(NAME signal_shutdown COMMAND babyshark_signal_tests)

    add_executable(babyshark_ui_geometry_tests tests/ui_geometry_tests.cpp)
    target_link_libraries(babyshark_ui_geometry_tests PRIVATE pageslib babysharkcore)
    target_compile_options(babyshark_ui_geometry_tests PRIVATE -Wall -Wextra -Wvla)
    add_test(NAME ui_geometry COMMAND babyshark_ui_geometry_tests)
endif()

#Install instructions for main executable
install(TARGETS ${CMAKE_PROJECT_NAME}
COMPONENT linapp
DESTINATION "/usr/sbin"
CONFIGURATIONS Release Debug)

# Parser and view configuration files used at runtime.
install(DIRECTORY ${CMAKE_SOURCE_DIR}/configs/
    DESTINATION "/usr/share/babysharkxml/configs"
    FILES_MATCHING PATTERN "*.xml")

install(FILES ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_SOURCE_DIR}/README.md
    DESTINATION "/usr/share/doc/babysharkxml")

# Build debian package
SET(CPACK_GENERATOR "DEB")
SET(CPACK_PACKAGE_NAME "babysharkxml")
SET(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
SET(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
SET(CPACK_PACKAGE_VENDOR "David Verbree")
SET(CPACK_PACKAGE_CONTACT "David Verbree <david@verbree.org>")
SET(CPACK_PACKAGE_DESCRIPTION_SUMMARY
  "Text-based network monitoring and packet debug tool (XML-configured)")
SET(CPACK_DEBIAN_PACKAGE_MAINTAINER "David Verbree <david@verbree.org>")
SET(CPACK_DEBIAN_PACKAGE_SECTION "net")
SET(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
SET(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
# Generate runtime dependencies from the linked binary.
SET(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
SET(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "")
if(BABYSHARK_DEB_SETCAP)
    # libcap2-bin provides setcap for the postinst. The postinst must be
    # shipped as Debian control metadata (not run at build/install time).
    SET(CPACK_DEBIAN_PACKAGE_DEPENDS "libcap2-bin")
    LIST(APPEND CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
         "${CMAKE_SOURCE_DIR}/scripts/postinst")
endif()
INCLUDE(CPack)

