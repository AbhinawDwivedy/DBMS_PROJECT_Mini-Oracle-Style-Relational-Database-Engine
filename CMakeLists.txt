cmake_minimum_required(VERSION 3.16)
project(MiniOracleDB VERSION 1.0.0 LANGUAGES CXX)

# C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
if(MSVC)
    add_compile_options(/W4 /WX- /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Collect source files
file(GLOB_RECURSE COMMON_SOURCES "src/common/*.cpp")
file(GLOB_RECURSE STORAGE_SOURCES "src/storage/*.cpp")
file(GLOB_RECURSE INDEX_SOURCES "src/index/*.cpp")
file(GLOB_RECURSE PARSER_SOURCES "src/parser/*.cpp")
file(GLOB_RECURSE CATALOG_SOURCES "src/catalog/*.cpp")
file(GLOB_RECURSE OPTIMIZER_SOURCES "src/optimizer/*.cpp")
file(GLOB_RECURSE EXECUTION_SOURCES "src/execution/*.cpp")
file(GLOB_RECURSE TRANSACTION_SOURCES "src/transaction/*.cpp")
file(GLOB_RECURSE RECOVERY_SOURCES "src/recovery/*.cpp")

# Create static library
add_library(minidb_core STATIC
    ${COMMON_SOURCES}
    ${STORAGE_SOURCES}
    ${INDEX_SOURCES}
    ${PARSER_SOURCES}
    ${CATALOG_SOURCES}
    ${OPTIMIZER_SOURCES}
    ${EXECUTION_SOURCES}
    ${TRANSACTION_SOURCES}
    ${RECOVERY_SOURCES}
)

# Main executable
add_executable(minidb src/main.cpp)
target_link_libraries(minidb minidb_core)

# Tests
enable_testing()
add_subdirectory(tests)

# Tools
add_subdirectory(tools)

# Create data directories
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/data/tables)
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/data/indexes)
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/data/logs)
