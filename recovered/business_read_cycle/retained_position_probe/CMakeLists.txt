cmake_minimum_required(VERSION 3.20)
project(NeptuneRetainedPositionProbe LANGUAGES CXX)
add_library(retained_position_probe SHARED ../retained_position_probe.cpp ../retained_target.cpp ../../ui_interaction/keys.cpp)
target_compile_features(retained_position_probe PUBLIC cxx_std_20)
target_compile_options(retained_position_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
if(MINGW)
  target_link_options(retained_position_probe PRIVATE -static)
endif()

