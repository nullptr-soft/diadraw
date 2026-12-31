target_sources(diadraw PRIVATE
  src/model.cpp
  src/kinds.cpp
  src/operations.cpp
  src/history.cpp
  src/views.cpp
  src/views_c4.cpp
  src/views_dynamic.cpp
  src/views_instances.cpp
  src/json.cpp
)
target_include_directories(diadraw PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
