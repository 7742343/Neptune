cmake_minimum_required(VERSION 3.16)
project(neptune_inferred_startup_flow LANGUAGES CXX)

add_library(neptune_inferred_startup_flow STATIC startup_flow.cpp)
target_compile_features(neptune_inferred_startup_flow PUBLIC cxx_std_17)
target_include_directories(neptune_inferred_startup_flow PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(neptune_startup_flow_probe probe.cpp)
target_link_libraries(neptune_startup_flow_probe PRIVATE neptune_inferred_startup_flow)

foreach(target neptune_inferred_startup_flow neptune_startup_flow_probe)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()
