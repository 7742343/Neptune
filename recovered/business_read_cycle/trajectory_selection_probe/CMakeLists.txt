cmake_minimum_required(VERSION 3.20)
project(NeptuneTrajectorySelectionProbe LANGUAGES CXX)
add_library(trajectory_selection_probe SHARED ../trajectory_selection_probe.cpp
  ../trajectory_selection.cpp ../geometry_occlusion.cpp ../geometry_ray.cpp)
target_compile_features(trajectory_selection_probe PUBLIC cxx_std_20)
target_compile_options(trajectory_selection_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
if(MINGW)
  target_link_options(trajectory_selection_probe PRIVATE -static)
endif()
