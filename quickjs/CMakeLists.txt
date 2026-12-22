cmake_minimum_required(VERSION 3.6.0)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -DANDROID_STL=c++_static -DANDROID_TOOLCHAIN=clang -DDEBUGGER_SERVER_PORT=${DEBUGGER_SERVER_PORT}")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DQUICKJS")
include_directories(
    src/main/c/quickjs
)
add_library( fastdev_quickjs_runtime

             # Sets the library as a shared library.
             SHARED

             # Provides a relative path to your source file(s).
             src/main/c/quickjs_runtime.cpp

            src/main/c/quickjs/cutils.c
            src/main/c/quickjs/dtoa.c
            src/main/c/quickjs/libregexp.c
            src/main/c/quickjs/libunicode.c
            src/main/c/quickjs/quickjs.c
    )

# The flags of the QuickJS Makefile; -fwrapv keeps signed overflow wrapping, as the engine expects.
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DCONFIG_VERSION=\\\"2026-06-04\\\" -D_GNU_SOURCE -funsigned-char -fwrapv")

find_library(log-lib log)
target_link_libraries(fastdev_quickjs_runtime ${log-lib})

target_link_options(fastdev_quickjs_runtime PRIVATE "-Wl,-z,common-page-size=65536" "-Wl,-z,max-page-size=65536")

set(CMAKE_SHARED_LINKER_FLAGS
        "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,common-page-size=65536 -Wl,-z,max-page-size=65536"
)

if(MSVC)
    # https://github.com/ekibun/flutter_qjs/issues/7
    target_compile_options(fastdev_quickjs_runtime PRIVATE "/Oi-")
endif()