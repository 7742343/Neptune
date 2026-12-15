# These checks use local data and do not start the application.
set(modules "${CMAKE_CURRENT_SOURCE_DIR}/../${NEPTUNE_SOURCE_ROOT}")
add_subdirectory("${modules}/config_defaults" config EXCLUDE_FROM_ALL)
add_subdirectory("${modules}/resource_core" resources EXCLUDE_FROM_ALL)
add_custom_target(resource_checks ALL DEPENDS neptune_resource_probe)

add_executable(config_persistence_tests config_persistence.cpp)
target_link_libraries(config_persistence_tests PRIVATE neptune_config_storage)
if(MSVC)
  foreach(target neptune_config_defaults neptune_config_storage config_persistence_tests)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8)
  endforeach()
else()
  target_compile_options(config_persistence_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
foreach(scenario roundtrip live_export labels_and_indices initial_load
                 failures invalid retry rollback snapshot concurrent_writes
                 versions backup_failures recovery recovery_refusals)
  add_test(NAME config_${scenario} COMMAND config_persistence_tests ${scenario})
endforeach()
if(WIN32)
  add_test(NAME config_windows_file COMMAND config_persistence_tests windows)
  add_executable(config_file_tool ../scripts/config_file_tool.cpp)
  target_link_libraries(config_file_tool PRIVATE neptune_config_storage)
  if(MSVC)
    target_compile_options(config_file_tool PRIVATE /W4 /WX /permissive- /utf-8)
  elseif(MINGW)
    target_link_options(config_file_tool PRIVATE -municode)
  endif()
endif()

# Keep the C++ checks usable on machines without a Python installation.
find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  if(WIN32)
    add_test(NAME config_tool COMMAND "${Python3_EXECUTABLE}" -I -B
             "${CMAKE_CURRENT_SOURCE_DIR}/test_config_tool.py" "$<TARGET_FILE:config_file_tool>")
  endif()
  add_test(NAME asset_integrity COMMAND "${Python3_EXECUTABLE}" -I -B
           "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/pack_local_png_resources.py" --check)
  add_test(NAME asset_failure_cases COMMAND "${Python3_EXECUTABLE}" -I -B -O
           "${CMAKE_CURRENT_SOURCE_DIR}/test_asset_integrity.py" -v)
else()
  message(WARNING "Python 3.8+ not found. Skipping Python-based checks.")
endif()
