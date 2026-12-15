cmake_minimum_required(VERSION 3.20)
project(Neptune1111DRecovered LANGUAGES C CXX)

option(NEPTUNE_BUILD_CORE "Build the recovered native integration core" ON)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/recovered/integration_core/CMakeLists.txt")
  set(NEPTUNE_SOURCE_ROOT recovered)
else()
  set(NEPTUNE_SOURCE_ROOT .)
endif()
if(NEPTUNE_BUILD_CORE)
  add_subdirectory("${NEPTUNE_SOURCE_ROOT}/integration_core")
endif()

option(BUILD_TESTING "Build standalone configuration, resource, path and graphics checks" OFF)
if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(tests)
endif()
