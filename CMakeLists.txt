cmake_minimum_required(VERSION 3.16)
project(CacheScope VERSION 1.0.0 LANGUAGES CXX)

option(CACHESCOPE_BUILD_TESTS "Build CacheScope tests" ON)

add_library(cachescope
    src/cache.cpp
    src/trace.cpp
)
target_include_directories(cachescope PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(cachescope PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(cachescope PRIVATE /W4 /permissive-)
else()
    target_compile_options(cachescope PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(cachescope_cli src/main.cpp)
target_link_libraries(cachescope_cli PRIVATE cachescope)
set_target_properties(cachescope_cli PROPERTIES OUTPUT_NAME cachescope)

if(CACHESCOPE_BUILD_TESTS)
    enable_testing()
    add_executable(cachescope_tests tests/test_cache.cpp)
    target_link_libraries(cachescope_tests PRIVATE cachescope)
    add_test(NAME cachescope_tests COMMAND cachescope_tests)
endif()
