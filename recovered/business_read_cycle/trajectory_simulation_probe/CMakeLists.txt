cmake_minimum_required(VERSION 3.20)
project(NeptuneTrajectorySimulationProbe LANGUAGES CXX)
add_library(trajectory_simulation_probe SHARED ../trajectory_simulation_probe.cpp
  ../trajectory_simulation.cpp ../trajectory_selection.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp
  ../projectile_geometry.cpp ../bone_reads.cpp ../../object_catalog/object_catalog.cpp
  ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp
  ../../text_format/text_format.cpp ../../memory_batch/memory_batch.cpp ../../graphics_math/trig.cpp)
target_compile_features(trajectory_simulation_probe PUBLIC cxx_std_20)
target_compile_options(trajectory_simulation_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
if(MINGW)
  target_link_options(trajectory_simulation_probe PRIVATE -static)
endif()
