cmake_minimum_required(VERSION 3.20)
project(NeptuneLandingChartProbe LANGUAGES CXX)
add_library(landing_chart_probe SHARED ../landing_chart_probe.cpp ../landing_chart.cpp ../landing_candidates.cpp
 ../../graphics_math/trig.cpp ../../draw_commands/draw_commands.cpp)
target_compile_features(landing_chart_probe PRIVATE cxx_std_20)
target_compile_options(landing_chart_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
if(MINGW)
 target_link_options(landing_chart_probe PRIVATE -static)
endif()
