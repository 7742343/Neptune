cmake_minimum_required(VERSION 3.20)
project(NeptuneLandingFlowProbe LANGUAGES CXX)
add_library(landing_flow_probe SHARED ../landing_flow_probe.cpp ../landing_flow.cpp ../landing_chart.cpp ../landing_labels.cpp ../landing_simple.cpp ../landing_help.cpp ../landing_stage.cpp ../landing_evaluation.cpp ../landing_candidates.cpp ../projectile_geometry.cpp ../aim_support.cpp ../aim_math.cpp ../transform_math.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp ../bone_reads.cpp ../post_primary.cpp ../actor_visitors.cpp
 ../../auxiliary_task_advance/auxiliary_task_advance.cpp ../../auxiliary_tasks/auxiliary_tasks.cpp ../../identity_task_stages/identity_task_stages.cpp ../../business_frame/business_frame.cpp ../../startup_environment/startup_environment.cpp
 ../../remaining_task_stages/rotation_math.cpp ../../graphics_math/trig.cpp ../../object_catalog/object_catalog.cpp ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp ../../text_format/text_format.cpp ../../memory_batch/memory_batch.cpp ../../text_geometry/text_geometry.cpp ../../font_cache/font_cache.cpp ../../font_raster/font_raster.cpp ../../font_metrics/font_metrics.cpp ../../font_tables/font_tables.cpp ../../resource_core/atlas_cpu.cpp)
target_compile_features(landing_flow_probe PRIVATE cxx_std_20)
target_compile_options(landing_flow_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
target_compile_definitions(landing_flow_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MINGW)
 target_link_options(landing_flow_probe PRIVATE -static)
endif()
