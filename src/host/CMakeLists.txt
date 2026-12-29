# What the CLI, the language server, the MCP server and the bindings share beyond the core: files,
# libraries on disk, exporting a diagram and the corpus examples.
add_library(diadraw_host STATIC)
target_sources(diadraw_host PRIVATE
  src/libraries.cpp
  src/examples.cpp
  src/diagram.cpp
  src/files.cpp
  src/mcp.cpp
)

target_include_directories(diadraw_host PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# File › Examples: corpus/*.draw, compiled in (host/examples.hpp).
include(cmake/examples.cmake)
diadraw_write_examples("${PROJECT_SOURCE_DIR}/corpus" "${CMAKE_CURRENT_BINARY_DIR}/generated/examples.inc")
target_include_directories(diadraw_host PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(diadraw_host PUBLIC diadraw diadraw_export PRIVATE diadraw_warnings)

if(DIADRAW_BUILD_TESTS)
  # Every tests/*_test.cpp.
  file(GLOB host_test_sources RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
       "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp")
  add_executable(diadraw_host_tests ${host_test_sources})
  target_link_libraries(diadraw_host_tests PRIVATE diadraw_host GTest::gtest_main diadraw_warnings)
  target_include_directories(diadraw_host_tests PRIVATE "${PROJECT_SOURCE_DIR}/src/tests")
  target_compile_definitions(diadraw_host_tests PRIVATE DIADRAW_CORPUS_DIR="${PROJECT_SOURCE_DIR}/corpus")
  gtest_discover_tests(diadraw_host_tests)
endif()
