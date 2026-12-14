cmake_minimum_required(VERSION 3.16)
project(neptune_inferred_primitives LANGUAGES CXX)

add_library(neptune_inferred_primitives STATIC primitives.cpp)
target_compile_features(neptune_inferred_primitives PUBLIC cxx_std_17)
target_include_directories(neptune_inferred_primitives PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(neptune_primitives_probe probe.cpp)
target_link_libraries(neptune_primitives_probe PRIVATE neptune_inferred_primitives)

foreach(target neptune_inferred_primitives neptune_primitives_probe)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()
