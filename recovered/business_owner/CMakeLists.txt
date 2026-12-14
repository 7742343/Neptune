cmake_minimum_required(VERSION 3.20)
project(NeptuneBusinessOwner LANGUAGES CXX)
# This target only compiles the shared assembly. The root application must link
# the actual application_owner and business_read_cycle implementations; it must
# not satisfy those symbols with the test boundary model from sequence_probe.
add_library(neptune_business_owner STATIC business_owner.cpp frame_pipeline.cpp native_ports.cpp local_events.cpp)
target_compile_features(neptune_business_owner PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(neptune_business_owner PRIVATE /W4 /WX /fp:strict)
else()
  target_compile_options(neptune_business_owner PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
endif()
# Deliberately separate from the production target. No Assembly service is
# replaced by a stub just to link this narrow owner/reference regression.
add_executable(business_entry_view_probe entry_view_probe.cpp
  ../business_frame/business_frame.cpp ../draw_commands/draw_commands.cpp
  ../startup_business/startup_business.cpp)
target_compile_features(business_entry_view_probe PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(business_entry_view_probe PRIVATE /UNDEBUG)
else()
  target_compile_options(business_entry_view_probe PRIVATE -UNDEBUG)
endif()
if(MINGW)
  target_link_options(business_entry_view_probe PRIVATE -static)
endif()
add_executable(business_projection_binding_probe projection_binding_probe.cpp
  ../business_read_cycle/post_primary.cpp ../business_read_cycle/bone_reads.cpp
  ../business_read_cycle/actor_visitors.cpp
  ../auxiliary_task_advance/auxiliary_task_advance.cpp ../auxiliary_tasks/auxiliary_tasks.cpp
  ../identity_task_stages/identity_task_stages.cpp ../business_frame/business_frame.cpp
  ../draw_commands/draw_commands.cpp ../draw_commands/formatted_text.cpp
  ../text_format/text_format.cpp ../memory_batch/memory_batch.cpp
  ../startup_environment/startup_environment.cpp ../object_catalog/object_catalog.cpp)
target_compile_features(business_projection_binding_probe PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(business_projection_binding_probe PRIVATE /W4 /WX /fp:strict)
else()
  target_compile_options(business_projection_binding_probe PRIVATE -Wall -Wextra -Wpedantic -Werror
    -msse4.1 -ffp-contract=off -frounding-math)
endif()
if(MINGW)
  target_link_options(business_projection_binding_probe PRIVATE -static)
endif()
