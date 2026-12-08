cmake_minimum_required(VERSION 3.16)
project(db_scratch VERSION 1.0 LANGUAGES CXX)

set(CMAKE_BUILD_TYPE Debug)

# -------------------------
# Common
# -------------------------

set(COMMON_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/storage_manager/headers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/query_manager/headers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/catalog_manager/headers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/transaction_manager
    ${CMAKE_CURRENT_SOURCE_DIR}/proto
)

find_package(Protobuf CONFIG REQUIRED)

# -------------------------
# DB Daemon
# -------------------------

add_executable(db_daemon
    daemon.cpp

    proto/client_server_common.pb.cc

    src/server_helpers.cpp

    src/storage_manager/access_methods.cpp
    src/storage_manager/buffer_manager.cpp
    src/storage_manager/disk_operator.cpp
    src/storage_manager/heap_writer.cpp
    src/storage_manager/index_writer.cpp
    src/storage_manager/insert.cpp

    src/query_manager/lexer.cpp
    src/query_manager/parser.cpp
    src/query_manager/planner.cpp

    src/catalog_manager/schema_manager.cpp

    src/transaction_manager/transaction_manager.cpp
    src/transaction_manager/lock_manager.cpp

    src/wal/wal.cpp
)
option(GIVE_PERF "Enable performance logging" OFF)

if(GIVE_PERF)
    target_compile_definitions(db_daemon PRIVATE GIVE_PERF)
endif()

target_include_directories(db_daemon PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(db_daemon PRIVATE cxx_std_17)

# -------------------------
# TUI Client
# -------------------------

add_executable(db_client
    client.cpp

    src/server_helpers.cpp
    proto/client_server_common.pb.cc

    tui/base_elements.cpp
    tui/components.cpp
    tui/input_handler.cpp
    tui/renderer.cpp
)

target_include_directories(db_client PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(db_client PRIVATE cxx_std_17)

# -------------------------
# Warnings
# -------------------------

if(MSVC)
    target_compile_options(db_daemon PRIVATE /W4)
    target_compile_options(db_client PRIVATE /W4)
else()
    target_compile_options(db_daemon PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(db_client PRIVATE -Wall -Wextra -Wpedantic)
endif()

# -------------------------
# Protobuf
# -------------------------

target_link_libraries(db_daemon PRIVATE protobuf::libprotobuf)
target_link_libraries(db_client PRIVATE protobuf::libprotobuf)

# -------------------------
# Tests
# -------------------------

find_package(GTest REQUIRED)
enable_testing()

add_executable(buffer_manager_test
    tests/storage_manager_test.cpp
    src/storage_manager/buffer_manager.cpp
)

target_include_directories(buffer_manager_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(buffer_manager_test PRIVATE cxx_std_17)

target_link_libraries(buffer_manager_test
    PRIVATE
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(buffer_manager_test)

add_executable(lexer_test
    tests/lexer_test.cpp
    src/query_manager/lexer.cpp
)

target_include_directories(lexer_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(lexer_test PRIVATE cxx_std_17)

target_link_libraries(lexer_test
    PRIVATE
    GTest::gtest_main
)

gtest_discover_tests(lexer_test)

add_executable(parser_test
    tests/parser_test.cpp
    src/query_manager/parser.cpp
    src/query_manager/lexer.cpp
    src/catalog_manager/schema_manager.cpp
)

target_include_directories(parser_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(parser_test PRIVATE cxx_std_17)

target_link_libraries(parser_test
    PRIVATE
    GTest::gtest_main
)

gtest_discover_tests(parser_test)

add_executable(schema_manager_test
    tests/schema_manager_test.cpp
    src/catalog_manager/schema_manager.cpp
)

target_include_directories(schema_manager_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(schema_manager_test PRIVATE cxx_std_17)

target_link_libraries(schema_manager_test
    PRIVATE
    GTest::gtest_main
)

gtest_discover_tests(schema_manager_test)


find_package(Threads REQUIRED)

add_executable(concurrency_test
    tests/concurrency_test.cpp
    src/transaction_manager/lock_manager.cpp
)

target_include_directories(concurrency_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(concurrency_test PRIVATE cxx_std_17)

target_link_libraries(concurrency_test
    PRIVATE
    GTest::gtest_main
    Threads::Threads
)

gtest_discover_tests(concurrency_test)

add_executable(planner_filter_test
    tests/planner_filter_test.cpp
)

target_include_directories(planner_filter_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(planner_filter_test PRIVATE cxx_std_17)

target_link_libraries(planner_filter_test
    PRIVATE
    GTest::gtest_main
)

gtest_discover_tests(planner_filter_test)


add_executable(wal_test
    tests/wal_test.cpp
    src/storage_manager/buffer_manager.cpp
    src/wal/wal.cpp
)

target_include_directories(wal_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(wal_test PRIVATE cxx_std_17)

target_link_libraries(wal_test
    PRIVATE
    GTest::gtest_main
    Threads::Threads
)

gtest_discover_tests(wal_test)


add_executable(worker_lifecycle_test
    tests/worker_lifecycle_test.cpp
    proto/client_server_common.pb.cc
)

target_include_directories(worker_lifecycle_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(worker_lifecycle_test PRIVATE cxx_std_17)

target_link_libraries(worker_lifecycle_test
    PRIVATE
    GTest::gtest_main
    Threads::Threads
    protobuf::libprotobuf
)

gtest_discover_tests(worker_lifecycle_test)


add_executable(buffer_pool_concurrency_test
    tests/buffer_pool_concurrency_test.cpp
    src/storage_manager/buffer_manager.cpp
)

target_include_directories(buffer_pool_concurrency_test PRIVATE
    ${COMMON_INCLUDE_DIRS}
)

target_compile_features(buffer_pool_concurrency_test PRIVATE cxx_std_17)

target_link_libraries(buffer_pool_concurrency_test
    PRIVATE
    GTest::gtest_main
    Threads::Threads
)

gtest_discover_tests(buffer_pool_concurrency_test)
