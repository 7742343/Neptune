cmake_minimum_required(VERSION 3.20)
project(NeptuneLaunchDisplayProbe LANGUAGES CXX)
add_library(launch_display_probe SHARED ../launch_display_probe.cpp ../launch_preparation.cpp ../launch_preview.cpp ../launch_display.cpp ../trajectory_draw.cpp ../actor_projection.cpp ../trajectory_simulation.cpp ../trajectory_selection.cpp ../trajectory_slots.cpp ../projectile_geometry.cpp ../direct_launch.cpp ../aim_activation.cpp ../aim_controller.cpp ../aim_ballistics.cpp ../aim_support.cpp ../aim_math.cpp ../transform_math.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp ../projection_update.cpp ../bone_reads.cpp ../post_primary.cpp ../actor_visitors.cpp
 ../../auxiliary_task_advance/auxiliary_task_advance.cpp ../../auxiliary_tasks/auxiliary_tasks.cpp ../../identity_task_stages/identity_task_stages.cpp ../../business_frame/business_frame.cpp ../../startup_environment/startup_environment.cpp
 ../../remaining_task_stages/rotation_math.cpp ../../graphics_math/trig.cpp ../../graphics_math/tangent.cpp ../../device_movement/device_movement.cpp ../../ui_interaction/keys.cpp ../../object_catalog/object_catalog.cpp ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp ../../text_format/text_format.cpp ../../memory_batch/memory_batch.cpp ../../text_geometry/text_geometry.cpp ../../font_cache/font_cache.cpp ../../font_raster/font_raster.cpp ../../font_metrics/font_metrics.cpp ../../font_tables/font_tables.cpp ../../resource_core/atlas_cpu.cpp)
target_compile_features(launch_display_probe PRIVATE cxx_std_20)
target_compile_options(launch_display_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
target_compile_definitions(launch_display_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(launch_display_probe PRIVATE ws2_32)
if(MINGW)
 target_link_options(launch_display_probe PRIVATE -static)
endif()
