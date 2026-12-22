target_sources(diadraw PRIVATE
  src/svg.cpp
  src/theme.cpp
  src/corner_icon.cpp
  src/display_list.cpp
  src/legend.cpp
  src/notation_view.cpp
  src/c4.cpp
  src/kind_label.cpp
)
target_include_directories(diadraw PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
