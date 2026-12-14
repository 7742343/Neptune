cmake_minimum_required(VERSION 3.20)
project(NeptuneOutputControlsProbe LANGUAGES CXX)
add_library(output_controls_probe SHARED ../output_controls_probe.cpp ../output_controls.cpp
 ../aim_math.cpp ../bone_reads.cpp ../../object_catalog/object_catalog.cpp
 ../../draw_commands/draw_commands.cpp ../../draw_commands/formatted_text.cpp
 ../../memory_batch/memory_batch.cpp
 ../../startup_environment/startup_environment.cpp ../../device_movement/device_movement.cpp ../../ui_interaction/keys.cpp ../../graphics_math/trig.cpp ../../text_format/text_format.cpp)
target_compile_features(output_controls_probe PRIVATE cxx_std_20)
target_compile_options(output_controls_probe PRIVATE -Wall -Wextra -Wpedantic -Werror -msse4.1 -ffp-contract=off -frounding-math)
target_compile_definitions(output_controls_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(output_controls_probe PRIVATE ws2_32)
if(MINGW)
 target_link_options(output_controls_probe PRIVATE -static)
endif()
