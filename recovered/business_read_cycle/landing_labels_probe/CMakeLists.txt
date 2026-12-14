cmake_minimum_required(VERSION 3.20)
project(NeptuneLandingLabelsProbe LANGUAGES CXX)
add_library(landing_labels_probe SHARED ../landing_labels_probe.cpp ../landing_labels.cpp ../landing_chart.cpp ../landing_candidates.cpp
 ../../graphics_math/trig.cpp ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp ../../text_format/text_format.cpp
 ../../font_cache/font_cache.cpp ../../font_raster/font_raster.cpp ../../font_metrics/font_metrics.cpp ../../font_tables/font_tables.cpp ../../resource_core/atlas_cpu.cpp)
target_compile_features(landing_labels_probe PRIVATE cxx_std_20)
target_compile_options(landing_labels_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
if(MINGW)
 target_link_options(landing_labels_probe PRIVATE -static)
endif()
