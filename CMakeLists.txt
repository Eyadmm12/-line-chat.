cmake_minimum_required(VERSION 3.16)
project(line_chat VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
                    -Wstrict-prototypes -Wmissing-prototypes -Werror)
if(WIN32)
  add_compile_definitions(_WIN32_WINNT=0x0A00 __USE_MINGW_ANSI_STDIO=1)
  add_link_options(-static)
else()
  add_compile_definitions(_POSIX_C_SOURCE=200809L)
endif()
include_directories(${CMAKE_SOURCE_DIR}/include)

add_library(lc_net STATIC src/net.c)
if(WIN32)
  target_link_libraries(lc_net PUBLIC ws2_32)
endif()

add_library(lc_core STATIC src/protocol.c src/line_buffer.c src/ring_buffer.c
            src/history.c src/nick_table.c src/scheduler.c)

add_library(lc_server STATIC src/server.c src/commands.c)
target_link_libraries(lc_server PUBLIC lc_core lc_net)
add_executable(chat_server src/server_main.c)
target_link_libraries(chat_server PRIVATE lc_server)

add_executable(chat_client src/client_main.c)
target_link_libraries(chat_client PRIVATE lc_core lc_net)
if(NOT WIN32)
  find_package(Threads REQUIRED)
  target_link_libraries(chat_client PRIVATE Threads::Threads)
endif()

if(WIN32)
  add_executable(chat_gui WIN32 src/gui_main.c)
  target_compile_definitions(chat_gui PRIVATE UNICODE _UNICODE)
  target_link_options(chat_gui PRIVATE -municode)
  target_link_libraries(chat_gui PRIVATE lc_core lc_net user32 gdi32)
endif()
