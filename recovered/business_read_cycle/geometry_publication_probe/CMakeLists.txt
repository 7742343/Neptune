cmake_minimum_required(VERSION 3.20)
project(NeptuneGeometryPublicationProbe LANGUAGES CXX)
add_library(geometry_cache_probe SHARED ../geometry_cache_probe.cpp ../geometry_cache.cpp)
add_library(geometry_publication_build SHARED ../geometry_publication_probe.cpp ../geometry_gate.cpp ../actor_selection.cpp ../actor_visitors.cpp ../../auxiliary_task_advance/auxiliary_task_advance.cpp ../../auxiliary_tasks/auxiliary_tasks.cpp ../../identity_task_stages/identity_task_stages.cpp ../../business_frame/business_frame.cpp ../../memory_batch/memory_batch.cpp ../../position_sharing_reset/position_sharing_reset.cpp ../geometry_publication.cpp ../geometry_cache.cpp ../geometry_ray.cpp
 ../../text_format_ansi/text_format_ansi.cpp ../../text_format/text_format.cpp
 ../../persistent_messages/persistent_messages.cpp ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp
 ../../config_defaults/config_storage.cpp ../../config_defaults/config_file.cpp ../../config_defaults/config_controller.cpp ../../config_defaults/config_defaults.cpp ../../config_defaults/config_tables.cpp ../../startup_environment/startup_environment.cpp)
foreach(target geometry_cache_probe geometry_publication_build)
  target_compile_features(${target} PUBLIC cxx_std_20)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
  endif()
  if(MINGW)
    target_link_options(${target} PRIVATE -static)
  endif()
endforeach()

if(NOT MSVC)
  set_source_files_properties(../../text_format_ansi/text_format_ansi.cpp PROPERTIES COMPILE_OPTIONS "-fno-tree-vectorize")
endif()
