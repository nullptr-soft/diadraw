target_sources(diadraw PRIVATE
  src/syntax.cpp
  src/highlight.cpp
  src/lower.cpp
  src/lower_syntax.cpp
  src/lower_names.cpp
  src/lower_styles.cpp
  src/lower_kinds.cpp
  src/lower_model.cpp
  src/lower_facts.cpp
  src/lower_views.cpp
  src/lower_sequence.cpp
  src/lower_imports.cpp
  src/print.cpp
  src/format.cpp
  src/names.cpp
  src/patch.cpp
  src/patch_clauses.cpp
  src/patch_elements.cpp
  src/patch_styles.cpp
  src/patch_relationships.cpp
  src/patch_views.cpp
  src/patch_move.cpp
  src/json.cpp
  src/notation_check.cpp
  src/diagnostics.cpp
)
target_include_directories(diadraw PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
