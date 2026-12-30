cmake_minimum_required(VERSION 3.21)
file(STRINGS VERSION PARALLAX_VERSION LIMIT_COUNT 1)
project(parallax-chess VERSION ${PARALLAX_VERSION} LANGUAGES CXX
        DESCRIPTION "Terminal chess with a perspective ASCII board")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
if(WIN32)
  message(FATAL_ERROR "Only POSIX terminals and processes are implemented so far.")
endif()

add_library(parallax_core STATIC
  src/app.cpp src/board_view.cpp src/chess.cpp src/game.cpp
  src/terminal_posix.cpp src/uci_engine_posix.cpp)
target_include_directories(parallax_core PUBLIC include)
# pipe2 is a GNU/BSD extension.
target_compile_definitions(parallax_core PRIVATE _GNU_SOURCE)
target_compile_options(parallax_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(parallax-chess src/main.cpp)
target_link_libraries(parallax-chess PRIVATE parallax_core)
target_compile_definitions(parallax-chess PRIVATE PARALLAX_VERSION="${PROJECT_VERSION}")

include(CTest)
if(BUILD_TESTING)
  add_executable(parallax-tests tests/tests.cpp)
  target_link_libraries(parallax-tests PRIVATE parallax_core)
  add_test(NAME parallax COMMAND parallax-tests WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
  set_tests_properties(parallax PROPERTIES TIMEOUT 120)
endif()

include(GNUInstallDirs)
install(TARGETS parallax-chess RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES README.md LICENSE CHANGELOG.md THIRD_PARTY_NOTICES.md
        DESTINATION ${CMAKE_INSTALL_DOCDIR})

set(CPACK_GENERATOR TGZ DEB)
set(CPACK_PACKAGE_NAME parallax-chess)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME parallax-chess-linux-${CMAKE_SYSTEM_PROCESSOR})
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Parallax Chess contributors")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_SUGGESTS stockfish)
include(CPack)
