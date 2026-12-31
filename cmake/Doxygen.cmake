# The C++ documentation: `diadraw_docs` writes it to <build>/cpp-api from the guide in src/docs and the
# comments in the headers and sources of every module, private ones included. Made on request, with
# the `docs` preset; no other build needs Doxygen. Graphviz is optional: with it the reference has
# include and inheritance graphs.
find_package(Doxygen 1.9.8 OPTIONAL_COMPONENTS dot)
if(NOT DOXYGEN_FOUND)
  message(FATAL_ERROR "DIADRAW_BUILD_DOCS needs Doxygen 1.9.8 or later: brew install doxygen, "
                      "winget install DimitriVanHeesch.Doxygen, or apt install doxygen (Ubuntu 24.04 or "
                      "Debian 13; older ones package an older Doxygen, see https://www.doxygen.nl/download.html)")
endif()

set(DOXYGEN_PROJECT_NAME "DiaDraw C++")
set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
set(DOXYGEN_HTML_OUTPUT cpp-api)
set(DOXYGEN_USE_MDFILE_AS_MAINPAGE "${PROJECT_BINARY_DIR}/guide/api.md")
set(DOXYGEN_FILE_PATTERNS *.hpp *.h *.cpp)
# The comments are plain `///` with Markdown and no \brief: the first sentence is the summary.
set(DOXYGEN_JAVADOC_AUTOBRIEF YES)
# Most small structs explain themselves; list them all the same, and do not warn about them.
set(DOXYGEN_EXTRACT_ALL YES)
set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
# What a source file keeps to itself is documented too: the algorithms live there. They are listed
# under each file, and members of an unnamed namespace under anonymous_namespace{file.cpp}.
set(DOXYGEN_EXTRACT_ANON_NSPACES YES)
set(DOXYGEN_EXTRACT_PRIVATE YES)
set(DOXYGEN_EXTRACT_STATIC YES)
set(DOXYGEN_BUILTIN_STL_SUPPORT YES)
set(DOXYGEN_SORT_MEMBER_DOCS NO)
set(DOXYGEN_DOT_IMAGE_FORMAT svg)
set(DOXYGEN_DOT_GRAPH_MAX_NODES 120)
set(DOXYGEN_GENERATE_TREEVIEW YES)
set(DOXYGEN_QUIET YES)
# Every module with C++ code; markdown is a JavaScript package.
file(GLOB diadraw_doc_modules RELATIVE "${PROJECT_SOURCE_DIR}/src" CONFIGURE_DEPENDS LIST_DIRECTORIES true
     "${PROJECT_SOURCE_DIR}/src/*/src")
list(TRANSFORM diadraw_doc_modules REPLACE "/src$" "")
list(REMOVE_ITEM diadraw_doc_modules markdown)
file(GLOB diadraw_doc_includes CONFIGURE_DEPENDS LIST_DIRECTORIES true "${PROJECT_SOURCE_DIR}/src/*/include")

# The guide: the front page and its pages, in reading order. Their links are relative, as GitHub and
# editors follow them, so Doxygen reads copies: a link to a header or source goes to its page here,
# and one to any other file of the repository to that file on GitHub. A link of api.md,
# which is in src/, may go to docs/ only.
set(diadraw_doc_inputs)
set(diadraw_doc_github "https://github.com/mykulyak/diadraw/blob/main")
foreach(page IN ITEMS api docs/architecture docs/algorithms docs/foundations docs/model docs/text docs/layout
                      docs/layered docs/routing docs/layouts docs/rendering docs/editing docs/formats docs/hosts)
  set(source "${PROJECT_SOURCE_DIR}/src/${page}.md")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
  file(READ "${source}" text)
  string(REGEX REPLACE "\\]\\(\\.\\./([a-z][^)]*\\.(cpp|hpp|h))\\)" "](@ref \\1)" text "${text}")
  string(REPLACE "](../../" "](${diadraw_doc_github}/" text "${text}")
  string(REPLACE "](../" "](${diadraw_doc_github}/src/" text "${text}")
  file(WRITE "${PROJECT_BINARY_DIR}/guide/${page}.md" "${text}")
  list(APPEND diadraw_doc_inputs "${PROJECT_BINARY_DIR}/guide/${page}.md")
endforeach()

foreach(module IN LISTS diadraw_doc_modules)
  foreach(folder IN ITEMS include src)
    if(IS_DIRECTORY "${PROJECT_SOURCE_DIR}/src/${module}/${folder}")
      list(APPEND diadraw_doc_inputs "${PROJECT_SOURCE_DIR}/src/${module}/${folder}")
    endif()
  endforeach()
endforeach()
list(APPEND diadraw_doc_inputs "${PROJECT_SOURCE_DIR}/src/apps/cli/src"
     "${PROJECT_SOURCE_DIR}/bindings/python/src" "${PROJECT_SOURCE_DIR}/bindings/node/src")
set(DOXYGEN_IMAGE_PATH "${PROJECT_SOURCE_DIR}/src/docs")
set(DOXYGEN_INCLUDE_PATH "${PROJECT_BINARY_DIR}/host/generated") # what sources include that a build writes
# Files are listed by module, and #include lines are as code writes them: "diadraw/model/model.hpp".
set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}/guide")
set(DOXYGEN_STRIP_FROM_INC_PATH ${diadraw_doc_includes})

doxygen_add_docs(diadraw_docs ${diadraw_doc_inputs}
                 COMMENT "Writing the C++ documentation to ${PROJECT_BINARY_DIR}/cpp-api/index.html")
