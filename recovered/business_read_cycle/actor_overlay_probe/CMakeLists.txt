cmake_minimum_required(VERSION 3.20)
project(NeptuneActorOverlayProbe LANGUAGES CXX)
add_library(actor_overlay_probe SHARED ../actor_overlay_probe.cpp ../actor_draw.cpp ../actor_overlay.cpp ../actor_skeleton.cpp ../actor_body_occlusion.cpp ../actor_body_samples.cpp ../actor_body_primitives.cpp ../post_primary.cpp ../actor_annotations.cpp ../actor_visibility.cpp ../actor_projection.cpp ../actor_visitors.cpp ../bone_reads.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp
 ../../graphics_math/trig.cpp ../../graphics_math/tangent.cpp ../../remaining_task_stages/rotation_math.cpp
 ../../object_catalog/object_catalog.cpp ../../business_frame/business_frame.cpp ../../memory_batch/memory_batch.cpp
 ../../identity_task_advance/identity_task_advance.cpp ../../identity_task_stages/identity_task_stages.cpp ../../auxiliary_task_advance/auxiliary_task_advance.cpp ../../auxiliary_tasks/auxiliary_tasks.cpp ../../startup_environment/startup_environment.cpp
 ../../web_radar_producer/web_radar_producer.cpp ../../web_radar/web_radar.cpp ../../local_validation/local_validation.cpp ../../object_task_reset/object_task_reset.cpp ../../text_format_ansi/text_format_ansi.cpp
 ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp ../../text_format/text_format.cpp ../../text_geometry/text_geometry.cpp
 ../../font_cache/font_cache.cpp ../../font_raster/font_raster.cpp ../../font_metrics/font_metrics.cpp ../../font_tables/font_tables.cpp ../../resource_core/atlas_cpu.cpp)
target_compile_features(actor_overlay_probe PUBLIC cxx_std_20)
if(MSVC)
 target_compile_options(actor_overlay_probe PRIVATE /W4 /WX /fp:strict)
else()
 target_compile_options(actor_overlay_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
 set_source_files_properties(../../text_format_ansi/text_format_ansi.cpp PROPERTIES COMPILE_OPTIONS "-fno-tree-vectorize")
endif()
if(MINGW)
 target_link_options(actor_overlay_probe PRIVATE -static)
endif()

