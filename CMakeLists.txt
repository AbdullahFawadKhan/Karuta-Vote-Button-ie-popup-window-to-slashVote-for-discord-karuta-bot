cmake_minimum_required(VERSION 3.16)
project(pageforge_lite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_ASAN "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(BUILD_TESTS "Build GoogleTest unit tests" ON)

add_library(pageforge_core
    src/policies.cpp
    src/buffer_pool.cpp
    src/extendible_hash.cpp
    src/bplus_tree.cpp
)
target_include_directories(pageforge_core PUBLIC src)
target_compile_options(pageforge_core PRIVATE -Wall -Wextra -Wpedantic)

if(ENABLE_ASAN)
    target_compile_options(pageforge_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(pageforge_core PUBLIC -fsanitize=address,undefined)
endif()

add_executable(sim src/sim_main.cpp)
target_link_libraries(sim PRIVATE pageforge_core)

add_executable(index_sim src/index_sim_main.cpp)
target_link_libraries(index_sim PRIVATE pageforge_core)

if(BUILD_TESTS)
    include(CTest)
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        )
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(pageforge_tests tests/test_pageforge.cpp)
    target_link_libraries(pageforge_tests PRIVATE pageforge_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(pageforge_tests)
endif()
