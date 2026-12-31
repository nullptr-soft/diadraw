cmake_minimum_required(VERSION 3.25)
# Link each static library once where the linker allows it: Apple's ld warns about every repeat
# ("ignoring duplicate libraries") that CMake otherwise writes for static dependency chains.
if(POLICY CMP0156)
  cmake_policy(SET CMP0156 NEW)
endif()

# The version lives in VERSION, the one source for the core, the apps, the npm packages and the site
# (tools/check-version.mjs keeps the rest in step).
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION" DIADRAW_VERSION LIMIT_COUNT 1)
if(NOT DIADRAW_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
  message(FATAL_ERROR "VERSION must hold MAJOR.MINOR.PATCH, not '${DIADRAW_VERSION}'")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/VERSION")

# On Windows, outside a Visual Studio developer prompt, load MSVC's environment so the Ninja presets
# find it from a plain shell.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/MSVCEnvironment.cmake")
project(diadraw VERSION ${DIADRAW_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(DIADRAW_BUILD_TESTS "Build unit tests" ON)
option(DIADRAW_BUILD_CLI "Build the diadraw command-line tool" ON)
option(DIADRAW_BUILD_BENCH "Build the layout benchmark, diadraw-bench (docs/benchmarks.md)" ${DIADRAW_BUILD_TESTS})
# The C++ documentation (cmake/Doxygen.cmake); the `docs` preset turns it on.
option(DIADRAW_BUILD_DOCS "Add the diadraw_docs target; needs Doxygen" OFF)
option(DIADRAW_SANITIZE "Build with address and undefined-behaviour sanitizers" OFF)
# The Python extension module (bindings/python); built by scikit-build-core from pyproject.toml.
option(DIADRAW_BUILD_PYTHON "Build the Python extension module; needs nanobind" OFF)
# The Node.js addon (bindings/node); configured by cmake-js: `npm run build -w @diadraw/node`.
option(DIADRAW_BUILD_NODE "Build the Node.js addon; needs cmake-js" OFF)
if(DIADRAW_BUILD_PYTHON OR DIADRAW_BUILD_NODE)
  # The static libraries end up inside a shared extension module or addon.
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
# PNG and PDF export backends (the WebAssembly module takes PDF only). Each is one source file behind the interfaces in
# src/export/include/diadraw/export/export.hpp, so it can be swapped for another implementation.
set(DIADRAW_PNG_BACKEND "lunasvg" CACHE STRING "PNG rasteriser: lunasvg or none")
set_property(CACHE DIADRAW_PNG_BACKEND PROPERTY STRINGS lunasvg none)
set(DIADRAW_PDF_BACKEND "builtin" CACHE STRING "PDF writer: builtin or none")
set_property(CACHE DIADRAW_PDF_BACKEND PROPERTY STRINGS builtin none)

if(EMSCRIPTEN)
  set(DIADRAW_BUILD_TESTS OFF)
  set(DIADRAW_BUILD_CLI OFF)
  set(DIADRAW_BUILD_BENCH OFF)
  # A browser draws the PNG itself; a build folder may have the native default cached.
  set(DIADRAW_PNG_BACKEND none)
  # Native WebAssembly exceptions: the core reports malformed input (e.g. a regular expression
  # built from a PlantUML macro) by throwing, and the bindings catch it.
  add_compile_options(-fwasm-exceptions)
  add_link_options(-fwasm-exceptions)
endif()

add_library(diadraw_warnings INTERFACE)
if(MSVC)
  # Sources are UTF-8; the generated tables make large objects.
  add_compile_options(/utf-8 /bigobj /Zc:__cplusplus)
  target_compile_options(diadraw_warnings INTERFACE /W4 /permissive-)
  # No warnings that the standard getenv and sscanf should be the _s versions only MSVC has.
  target_compile_definitions(diadraw_warnings INTERFACE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(diadraw_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
                                                    -Wno-sign-conversion)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
    # GCC 13 does not follow the check before a std::optional or std::variant is read and, in release
    # builds without LTO, warns about code that is right: message_route (drawio.cpp),
    # relationship_from_json (json.cpp), init_library (libraries.cpp) and decoration_svg (svg.cpp).
    # Off for every build type; clang-tidy still looks for reads of uninitialised memory.
    target_compile_options(diadraw_warnings INTERFACE -Wno-maybe-uninitialized)
  endif()
endif()

if(DIADRAW_SANITIZE AND NOT MSVC)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/Dependencies.cmake")

# ── Core library ────────────────────────────────────────────────────────────────────────────────
add_library(diadraw STATIC)
add_library(diadraw::diadraw ALIAS diadraw)
target_include_directories(diadraw PUBLIC $<INSTALL_INTERFACE:include>)
target_compile_definitions(diadraw PRIVATE DIADRAW_VERSION="${PROJECT_VERSION}")
target_link_libraries(diadraw PRIVATE diadraw_warnings miniz_inflate)

# ── PNG and PDF export ──────────────────────────────────────────────────────────────────────────
add_library(diadraw_export STATIC src/export/src/export.cpp
                                  src/export/src/png_${DIADRAW_PNG_BACKEND}.cpp
                                  src/export/src/pdf_${DIADRAW_PDF_BACKEND}.cpp)
target_link_libraries(diadraw_export PUBLIC diadraw PRIVATE diadraw_warnings miniz_inflate)
if(DIADRAW_PDF_BACKEND STREQUAL "builtin")
  target_sources(diadraw_export PRIVATE src/export/src/truetype.cpp)
endif()
if(DIADRAW_PNG_BACKEND STREQUAL "lunasvg")
  target_link_libraries(diadraw_export PRIVATE lunasvg::lunasvg)
endif()

# ── WASM module ─────────────────────────────────────────────────────────────────────────────────
if(EMSCRIPTEN)
  add_executable(diadraw_wasm src/wasm/src/bindings.cpp src/wasm/src/session_bindings.cpp src/wasm/src/script.cpp)
  set_target_properties(diadraw_wasm PROPERTIES OUTPUT_NAME diadraw SUFFIX ".mjs")
  target_link_libraries(diadraw_wasm PRIVATE diadraw diadraw_export diadraw_warnings)
  target_link_options(diadraw_wasm PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createDiaDraw
    -sENVIRONMENT=web,worker,node
    -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=8MB
    -sFILESYSTEM=0
    # Embind otherwise builds its call wrappers with `new Function`, which the web app's Content
    # Security Policy (script-src 'self' 'wasm-unsafe-eval', src/apps/web/src/csp.ts) refuses.
    -sDYNAMIC_EXECUTION=0
    --emit-tsd=diadraw.d.ts)
endif()


# ── CLI ─────────────────────────────────────────────────────────────────────────────────────────
if(DIADRAW_BUILD_CLI)
  add_executable(diadraw_cli src/apps/cli/src/main.cpp src/apps/cli/src/lsp.cpp src/apps/cli/src/mcp.cpp)
  set_target_properties(diadraw_cli PROPERTIES OUTPUT_NAME diadraw)
  if(WIN32)
    # Arguments and paths arrive as UTF-8, as on every other platform (host/files.hpp).
    target_sources(diadraw_cli PRIVATE src/apps/cli/cli.manifest)
  endif()
  target_link_libraries(diadraw_cli PRIVATE diadraw diadraw_host diadraw_export diadraw_warnings)
  # `cmake --install` puts the CLI in bin under the prefix, or at its root on Windows.
  if(WIN32)
    install(TARGETS diadraw_cli RUNTIME DESTINATION . COMPONENT cli)
  else()
    install(TARGETS diadraw_cli RUNTIME DESTINATION bin COMPONENT cli)
  endif()
endif()

# ── Tests ───────────────────────────────────────────────────────────────────────────────────────
if(DIADRAW_BUILD_TESTS)
  enable_testing()
  # Every src/<module>/tests/*_test.cpp but the host's (diadraw_host_tests, src/host): a new test
  # file needs no line here, so pull requests that each add one do not conflict. A module with a
  # test executable of its own must be left out here too.
  file(GLOB diadraw_test_sources RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
       "${CMAKE_CURRENT_SOURCE_DIR}/src/*/tests/*_test.cpp")
  list(FILTER diadraw_test_sources EXCLUDE REGEX "^src/host/tests/")
  add_executable(diadraw_tests ${diadraw_test_sources})
  target_link_libraries(diadraw_tests PRIVATE diadraw diadraw_capi diadraw_export GTest::gtest_main diadraw_warnings
                        miniz_inflate)
  target_compile_definitions(diadraw_tests PRIVATE DIADRAW_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/corpus")
  target_include_directories(diadraw_tests PRIVATE src/tests)
  include(GoogleTest)
  # The tests that time themselves run alone: with ctest -j the other tests load the machine
  # unevenly, which skews a Cost test's comparison of two inputs and pushes a time limit over.
  set(timed_tests "Cost.*:Drawio.FindsTheSvgContentAttributeInLinearTime:Drawio.ImportsALabelWithALargeEmbeddedImage:\
Drawio.ImportsLargeEntityRelationPagesInTime:DrawioC4.*InTime:DrawioEr.ReadsALongChainOfPartsWithoutRecursion:\
Labels.*InLinearTime:Render.WrappingALongParagraphTakesTimeInItsLength:SvgSanitize.StaysLinearOnHostileInput:Xml.*InLinearTime")
  gtest_discover_tests(diadraw_tests TEST_FILTER "-${timed_tests}")
  gtest_discover_tests(diadraw_tests TEST_FILTER "${timed_tests}" TEST_LIST diadraw_timed_tests
                       PROPERTIES RUN_SERIAL TRUE)
endif()

add_subdirectory(src)

# ── Language bindings (bindings/) ───────────────────────────────────────────────────────────────
# The Rust crates in bindings/rust build the C ABI with Cargo and have no CMake targets here.
if(DIADRAW_BUILD_NODE AND NOT EMSCRIPTEN)
  add_subdirectory(bindings/node "${CMAKE_BINARY_DIR}/node")
endif()

if(DIADRAW_BUILD_PYTHON AND NOT EMSCRIPTEN)
  add_subdirectory(bindings/python "${CMAKE_BINARY_DIR}/python")
endif()

# ── C++ documentation ───────────────────────────────────────────────────────────────────────────
if(DIADRAW_BUILD_DOCS)
  include("${CMAKE_CURRENT_LIST_DIR}/cmake/Doxygen.cmake")
endif()
