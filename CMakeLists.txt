cmake_minimum_required(VERSION 3.25)
project(DebuggingTools LANGUAGES C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD_LIBRARIES "")
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_UNITY_BUILD ON)
set(CMAKE_UNITY_BUILD_BATCH_SIZE 0)
set(GM_DEBUGGINGTOOLS_VERSION 1)

###############################################################################
# LIBRARY

file(GLOB_RECURSE LIB_SOURCES CONFIGURE_DEPENDS
    src/*.c include/*.h public/include/*.h)

add_library(gmDebuggingTools SHARED ${LIB_SOURCES})

target_compile_definitions(gmDebuggingTools
    PRIVATE GM_DEBUGGINGTOOLS_VERSION=${GM_DEBUGGINGTOOLS_VERSION})

set_target_properties(gmDebuggingTools PROPERTIES
    PREFIX "lib"
    SUFFIX "-${GM_DEBUGGINGTOOLS_VERSION}${CMAKE_SHARED_LIBRARY_SUFFIX}")

target_compile_options(gmDebuggingTools
    PRIVATE -Wall -Werror -fno-tree-loop-distribute-patterns)
target_link_options(gmDebuggingTools
    PRIVATE -nostdlib -Wl,-e,DllMain
            "SHELL:-Xlinker --exclude-symbols=memcpy,memset")

target_include_directories(gmDebuggingTools
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/public/include>
           $<INSTALL_INTERFACE:include>
    PRIVATE include)

###############################################################################
# TESTS

file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
    test/*.c)

add_executable(gmTests ${TEST_SOURCES})

target_link_libraries(gmTests PRIVATE gmDebuggingTools)

target_include_directories(gmTests PRIVATE include)
enable_testing()
add_test(NAME gmTests COMMAND gmTests)

###############################################################################
# FORMAT CHECK

find_program(CLANG_FORMAT NAMES clang-format REQUIRED)
set(FORMAT_PARAMS --dry-run --Werror)

add_custom_target(formatCheck
    COMMAND ${CLANG_FORMAT} ${FORMAT_PARAMS} ${LIB_SOURCES} ${TEST_SOURCES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Checking formatting with clang-format"
    VERBATIM)

add_dependencies(gmDebuggingTools formatCheck)
add_dependencies(gmTests formatCheck)

install(TARGETS gmDebuggingTools)
install(DIRECTORY public/include/ DESTINATION include)
