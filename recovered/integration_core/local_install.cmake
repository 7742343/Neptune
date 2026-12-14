# Standalone WinMain consumes this layout. No probes, captures or simulator
# components are installed; the original native dependencies remain separate.
set(NEPTUNE_ORIGINAL_RUNTIME_DIR "" CACHE PATH "Directory containing the designated original runtime dependencies")
set(neptune_runtime_names
  leechcore.dll vmm.dll embree4.dll FTD3XX.dll FTD3XXWU.dll
  leechcore_driver.dll vcruntime140.dll info.db)
if(NEPTUNE_ORIGINAL_RUNTIME_DIR)
 foreach(name IN LISTS neptune_runtime_names)
  if(NOT EXISTS "${NEPTUNE_ORIGINAL_RUNTIME_DIR}/${name}")
   message(FATAL_ERROR "Missing original runtime dependency: ${NEPTUNE_ORIGINAL_RUNTIME_DIR}/${name}")
  endif()
 endforeach()
 foreach(name IN LISTS neptune_runtime_names)
  install(FILES "${NEPTUNE_ORIGINAL_RUNTIME_DIR}/${name}" DESTINATION runtime)
 endforeach()
else()
 # Core-only configuration remains supported. Installing an incomplete app
 # without the required runtime is not a successful standalone delivery.
 install(CODE "message(FATAL_ERROR \"Set NEPTUNE_ORIGINAL_RUNTIME_DIR before installing the application\")")
endif()
install(TARGETS neptune_local_application RUNTIME DESTINATION .)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../assets/Asserts.local.dat" DESTINATION assets)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../assets/fonts/nepfont.decoded.ttf" DESTINATION assets/fonts)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../shaders/ui_vertex.hlsl"
              "${CMAKE_CURRENT_LIST_DIR}/../shaders/ui_pixel.hlsl" DESTINATION shaders)
