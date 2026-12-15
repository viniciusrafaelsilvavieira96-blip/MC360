cmake_minimum_required(VERSION 3.25)
project(MC360 C)

add_executable(MC360
    src/main.c
    src/client.c
    src/net.c
    src/proto.c
)

set_target_properties(MC360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(MC360 PRIVATE -Wall -Wextra)

if(XSDK)
  # Console: o workflow baixa a zlib em third_party/zlib (o xsdk nao traz zlib).
  set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  add_subdirectory(third_party/zlib EXCLUDE_FROM_ALL)
  target_link_libraries(MC360 PRIVATE zlibstatic)
  target_include_directories(MC360 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib
    ${CMAKE_CURRENT_BINARY_DIR}/third_party/zlib)
  xsdk_add_xex(MC360 NAME "MC360")
else()
  # PC (teste local)
  find_package(ZLIB REQUIRED)
  target_link_libraries(MC360 PRIVATE ZLIB::ZLIB)
endif()
