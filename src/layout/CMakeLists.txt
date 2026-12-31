target_sources(diadraw PRIVATE
  src/layout.cpp
  src/turned.cpp
  src/node_index.cpp
  src/graph.cpp
  src/sets.cpp
  src/hints.cpp
  src/route.cpp
  src/fixed.cpp
  src/outlines.cpp
  src/ports.cpp
  src/rows.cpp
  src/decorations.cpp
  src/line_routes.cpp
  src/sequence.cpp
  src/constraints.cpp
  src/layered.cpp
  src/separate.cpp
  src/placement.cpp
  src/json.cpp
)
target_include_directories(diadraw PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

if(DIADRAW_BUILD_BENCH AND NOT EMSCRIPTEN)
  add_subdirectory(bench "${CMAKE_BINARY_DIR}/bench")
endif()
