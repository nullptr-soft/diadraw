# The C++ API reference: `diadraw_docs` writes it to <build>/cpp-api from the comments in the public
# headers (src/<module>/include). Made on request, with the `docs` preset; no other build needs
# Doxygen. Graphviz is optional: with it the reference has include and inheritance graphs.
find_package(Doxygen 1.9.8 OPTIONAL_COMPONENTS dot)
if(NOT DOXYGEN_FOUND)
  message(FATAL_ERROR "DIADRAW_BUILD_DOCS needs Doxygen 1.9.8 or later: brew install doxygen, "
                      "winget install DimitriVanHeesch.Doxygen, or apt install doxygen (Ubuntu 24.04 or "
                      "Debian 13; older ones package an older Doxygen, see https://www.doxygen.nl/download.html)")
endif()

set(DOXYGEN_PROJECT_NAME "DiaDraw C++ API")
set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
set(DOXYGEN_HTML_OUTPUT cpp-api)
set(DOXYGEN_USE_MDFILE_AS_MAINPAGE "${PROJECT_SOURCE_DIR}/src/api.md")
set(DOXYGEN_FILE_PATTERNS *.hpp *.h)
# The comments are plain `///` with Markdown and no \brief: the first sentence is the summary.
set(DOXYGEN_JAVADOC_AUTOBRIEF YES)
# Most small structs explain themselves; list them all the same, and do not warn about them.
set(DOXYGEN_EXTRACT_ALL YES)
set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
set(DOXYGEN_BUILTIN_STL_SUPPORT YES)
set(DOXYGEN_SORT_MEMBER_DOCS NO)
set(DOXYGEN_DOT_IMAGE_FORMAT svg)
set(DOXYGEN_GENERATE_TREEVIEW YES)
set(DOXYGEN_QUIET YES)
file(GLOB diadraw_doc_includes CONFIGURE_DEPENDS LIST_DIRECTORIES true "${PROJECT_SOURCE_DIR}/src/*/include")
# Files are listed by module, and #include lines are as code writes them: "diadraw/model/model.hpp".
set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}/src")
set(DOXYGEN_STRIP_FROM_INC_PATH ${diadraw_doc_includes})

doxygen_add_docs(diadraw_docs ${diadraw_doc_includes} "${PROJECT_SOURCE_DIR}/src/api.md"
                 COMMENT "Writing the C++ API reference to ${PROJECT_BINARY_DIR}/cpp-api/index.html")
