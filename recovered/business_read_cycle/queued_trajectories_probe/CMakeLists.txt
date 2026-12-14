cmake_minimum_required(VERSION 3.20)
project(NeptuneQueuedTrajectoriesProbe LANGUAGES CXX)
add_library(queued_trajectories_probe SHARED ../queued_trajectories_probe.cpp ../queued_trajectories.cpp ../direct_launch_display.cpp ../recoil_compensation.cpp ../launch_search.cpp ../actor_draw.cpp ../actor_annotations.cpp ../actor_visibility.cpp ../../identity_task_advance/identity_task_advance.cpp ../../web_radar_producer/web_radar_producer.cpp ../../web_radar/web_radar.cpp ../../local_validation/local_validation.cpp ../../object_task_reset/object_task_reset.cpp ../../text_format_ansi/text_format_ansi.cpp ../launch_preparation.cpp ../launch_preview.cpp ../launch_display.cpp ../trajectory_draw.cpp ../actor_projection.cpp ../trajectory_simulation.cpp ../trajectory_selection.cpp ../trajectory_slots.cpp ../projectile_geometry.cpp ../direct_launch.cpp ../aim_activation.cpp ../aim_controller.cpp ../aim_ballistics.cpp ../aim_support.cpp ../aim_math.cpp ../transform_math.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp ../projection_update.cpp ../bone_reads.cpp ../post_primary.cpp ../actor_visitors.cpp
 ../../auxiliary_task_advance/auxiliary_task_advance.cpp ../../auxiliary_tasks/auxiliary_tasks.cpp ../../identity_task_stages/identity_task_stages.cpp ../../business_frame/business_frame.cpp ../../startup_environment/startup_environment.cpp
 ../../remaining_task_stages/rotation_math.cpp ../../graphics_math/trig.cpp ../../graphics_math/tangent.cpp ../../device_movement/device_movement.cpp ../../ui_interaction/keys.cpp ../../object_catalog/object_catalog.cpp ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp ../../text_format/text_format.cpp ../../memory_batch/memory_batch.cpp ../../text_geometry/text_geometry.cpp ../../font_cache/font_cache.cpp ../../font_raster/font_raster.cpp ../../font_metrics/font_metrics.cpp ../../font_tables/font_tables.cpp ../../resource_core/atlas_cpu.cpp)
target_compile_features(queued_trajectories_probe PRIVATE cxx_std_20)
target_compile_options(queued_trajectories_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
target_compile_definitions(queued_trajectories_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(queued_trajectories_probe PRIVATE ws2_32)
if(MINGW)
 target_link_options(queued_trajectories_probe PRIVATE -static)
endif()

set_source_files_properties(../../text_format_ansi/text_format_ansi.cpp PROPERTIES COMPILE_OPTIONS "-fno-tree-vectorize")
