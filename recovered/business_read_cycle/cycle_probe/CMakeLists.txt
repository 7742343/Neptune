cmake_minimum_required(VERSION 3.20)
project(NeptuneBusinessCycle LANGUAGES CXX)
set(root ../..)
add_library(neptune_business_cycle SHARED
  ../cycle.cpp ../task_bindings.cpp ../actor_visitors.cpp ../actor_consume.cpp ../bone_reads.cpp ../object_reads.cpp
  ${root}/business_frame/business_frame.cpp ${root}/memory_batch/memory_batch.cpp
  ${root}/frame_reads/frame_reads.cpp ${root}/frame_results/frame_results.cpp ${root}/frame_followup/frame_followup.cpp
  ${root}/peripheral_reads/peripheral_reads.cpp ${root}/peripheral_results/peripheral_results.cpp
  ${root}/pointer_transform/pointer_transform.cpp ${root}/native_primitives/primitives.cpp
  ${root}/object_catalog/object_catalog.cpp ${root}/draw_commands/draw_commands.cpp
  ${root}/draw_commands/formatted_text.cpp ${root}/text_format/text_format.cpp
  ${root}/task_scheduler/task_scheduler.cpp ${root}/read_tasks/read_tasks.cpp ${root}/read_task_tables/read_task_tables.cpp
  ${root}/basic_task_stages/basic_task_stages.cpp ${root}/entity_task_stages/entity_task_stages.cpp
  ${root}/object_task_stages/object_task_stages.cpp ${root}/object_task_reset/object_task_reset.cpp
  ${root}/remaining_task_stages/remaining_task_stages.cpp ${root}/remaining_task_stages/selected_stages.cpp
  ${root}/remaining_task_stages/auxiliary_stages.cpp ${root}/remaining_task_stages/primary_object_stages.cpp
  ${root}/remaining_task_stages/rotation_math.cpp
  ${root}/selected_task_advance/selected_task_advance.cpp
  ${root}/primary_task_advance/primary_task_advance.cpp ${root}/primary_task_reset/primary_task_reset.cpp
  ${root}/identity_task_stages/identity_task_stages.cpp ${root}/identity_task_advance/identity_task_advance.cpp
  ${root}/auxiliary_tasks/auxiliary_tasks.cpp ${root}/auxiliary_task_advance/auxiliary_task_advance.cpp
  ${root}/secondary_tasks/secondary_tasks.cpp ${root}/secondary_task_stages/secondary_task_stages.cpp
  ${root}/spatial_tasks/spatial_tasks.cpp
  ${root}/cluster_tasks/cluster_tasks.cpp ${root}/cluster_task_stages/cluster_task_stages.cpp ${root}/cluster_task_advance/cluster_task_advance.cpp
  ${root}/reference_tasks/reference_tasks.cpp ${root}/split_task_stages/split_task_stages.cpp
  ${root}/classification_tables/classification_tables.cpp ${root}/startup_environment/startup_environment.cpp)
set_target_properties(neptune_business_cycle PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
# Deliberate boundary-only sequencing oracle. These stubs are test-only and
# are NOT linked into neptune_business_cycle or any application target.
add_library(cycle_sequence_probe SHARED ../cycle.cpp ../sequence_probe.cpp)
add_executable(cycle_native_consumer ../native_consumer.cpp)
target_link_libraries(cycle_native_consumer PRIVATE neptune_business_cycle)
foreach(t neptune_business_cycle cycle_sequence_probe cycle_native_consumer)
  target_compile_features(${t} PUBLIC cxx_std_20)
  if(MSVC)
    target_compile_options(${t} PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
  endif()
  if(MINGW)
    target_link_options(${t} PRIVATE -static)
    if(t STREQUAL "neptune_business_cycle")
      # Export recovered object-code symbols, not static runtime archive symbols.
      # Otherwise downstream native consumers collide on _Unwind_Resume.
      target_link_options(${t} PRIVATE -Wl,--exclude-libs,libgcc.a:libgcc_eh.a:libstdc++.a)
    endif()
  endif()
endforeach()
