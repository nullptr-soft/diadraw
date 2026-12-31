# Third-party code, pinned. Everything comes through FetchContent so a fresh clone needs no
# system packages, and the same versions build natively and under Emscripten.
include(FetchContent)

# miniz (MIT): its inflate and deflate code, for compressed draw.io pages, PNG text chunks,
# gzip and packed libraries (.ddlib).
# Its CMake build generates an export header, so we compile the sources ourselves with a stub.
FetchContent_Declare(miniz
  URL https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.tar.gz
  URL_HASH SHA256=c4b4c25a4eb81883448ff8924e6dba95c800094a198dc9ce66a292ac2ef8e018
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR do-not-add)
FetchContent_MakeAvailable(miniz)
file(WRITE ${CMAKE_BINARY_DIR}/miniz-export/miniz_export.h "#pragma once\n#define MINIZ_EXPORT\n")
add_library(miniz_inflate STATIC ${miniz_SOURCE_DIR}/miniz.c ${miniz_SOURCE_DIR}/miniz_tinfl.c
            ${miniz_SOURCE_DIR}/miniz_tdef.c)
target_include_directories(miniz_inflate SYSTEM PUBLIC ${miniz_SOURCE_DIR} ${CMAKE_BINARY_DIR}/miniz-export)
target_compile_definitions(miniz_inflate PUBLIC MINIZ_NO_STDIO MINIZ_NO_TIME MINIZ_NO_ARCHIVE_APIS MINIZ_NO_ZLIB_APIS)
# Third-party sources build one file at a time, as their authors build them: the presets' unity
# builds (CMAKE_UNITY_BUILD) are for DiaDraw's own targets.
set_target_properties(miniz_inflate PROPERTIES UNITY_BUILD OFF)

# lunasvg (MIT, with its bundled plutovg): the PNG backend of native builds. The backend is a
# build option, so another rasteriser can replace it (see include/diadraw/export/export.hpp).
if(DIADRAW_PNG_BACKEND STREQUAL "lunasvg" AND NOT EMSCRIPTEN)
  FetchContent_Declare(lunasvg
    URL https://github.com/sammycage/lunasvg/archive/refs/tags/v3.5.0.tar.gz
    URL_HASH SHA256=1abf1472ee6c4d19797916e8cc3c2e4b628e0d81178ffac60bdb0d457e32c690
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    EXCLUDE_FROM_ALL)  # linked statically; its install rules stay out of DiaDraw's packages
  set(BUILD_SHARED_LIBS OFF)
  set(LUNASVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(lunasvg)
  # Third-party sources compile without warnings of their own: they are not ours to fix, and they
  # would hide ours (plutovg's bundled stb_image_write calls sprintf, which macOS deprecates).
  foreach(target lunasvg plutovg)  # no plutovg target with lunasvg's USE_SYSTEM_PLUTOVG
    if(TARGET ${target})
      target_compile_options(${target} PRIVATE $<IF:$<BOOL:${MSVC}>,/w,-w>)
      set_target_properties(${target} PROPERTIES UNITY_BUILD OFF)
    endif()
  endforeach()
endif()

if(NOT DIADRAW_BUILD_TESTS)
  return()
endif()

FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  EXCLUDE_FROM_ALL)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
# As lunasvg above: googletest's printers convert char8_t, which newer clang warns about.
foreach(target gtest gtest_main)
  if(MSVC)
    # googletest sets -W4 -WX itself, and cl warns when /w overrides them (D9025).
    get_target_property(gtest_flags ${target} COMPILE_FLAGS)
    if(gtest_flags)
      string(REGEX REPLACE "[-/]W[4X]" "" gtest_flags "${gtest_flags}")
      set_target_properties(${target} PROPERTIES COMPILE_FLAGS "${gtest_flags}")
    endif()
  endif()
  target_compile_options(${target} PRIVATE $<IF:$<BOOL:${MSVC}>,/w,-w>)
  set_target_properties(${target} PROPERTIES UNITY_BUILD OFF)
endforeach()
