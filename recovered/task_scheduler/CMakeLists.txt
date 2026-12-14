cmake_minimum_required(VERSION 3.20)
project(NeptuneTaskScheduler LANGUAGES CXX)
add_library(neptune_task_scheduler STATIC task_scheduler.cpp
  ../read_tasks/read_tasks.cpp ../read_task_tables/read_task_tables.cpp
  ../secondary_tasks/secondary_tasks.cpp ../spatial_tasks/spatial_tasks.cpp
  ../reference_tasks/reference_tasks.cpp ../object_catalog/object_catalog.cpp)
target_compile_features(neptune_task_scheduler PUBLIC cxx_std_17)
add_library(task_scheduler_probe SHARED task_scheduler_probe.cpp)
target_link_libraries(task_scheduler_probe PRIVATE neptune_task_scheduler)
foreach(t neptune_task_scheduler task_scheduler_probe)
  if(MSVC)
    target_compile_options(${t} PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
  endif()
endforeach()
if(MINGW)
  target_link_options(task_scheduler_probe PRIVATE -static)
endif()
