target_sources(diadraw PRIVATE
  src/builtin.cpp
  src/library.cpp
  src/semver.cpp
  src/manifest.cpp
  src/bundle.cpp
  src/kind_facts.cpp
  src/line_rows.cpp
  src/references.cpp
  src/sources.cpp
  src/svg_sanitize.cpp
  src/disk.cpp
  src/c4.cpp
)
target_include_directories(diadraw PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
