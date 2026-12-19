# The layout benchmark, diadraw-bench (docs/benchmarks.md), built with DIADRAW_BUILD_BENCH (on with
# the tests). Native builds only: it reads the corpus from disk and imports through the host library.
add_library(diadraw_bench STATIC bench.cpp engines.cpp)
target_include_directories(diadraw_bench PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(diadraw_bench PUBLIC diadraw diadraw_host PRIVATE diadraw_warnings)

add_executable(diadraw-bench main.cpp)
target_link_libraries(diadraw-bench PRIVATE diadraw_bench diadraw_warnings)
target_compile_definitions(diadraw-bench PRIVATE DIADRAW_CORPUS_DIR="${PROJECT_SOURCE_DIR}/corpus")

if(DIADRAW_BUILD_TESTS)
  add_executable(diadraw_bench_tests tests/bench_test.cpp)
  target_link_libraries(diadraw_bench_tests PRIVATE diadraw_bench GTest::gtest_main diadraw_warnings)
  target_include_directories(diadraw_bench_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/tests)
  gtest_discover_tests(diadraw_bench_tests)
  # Every case of the hand-written corpus and the synthetic flows lays out (no timing runs).
  add_test(NAME bench.small COMMAND diadraw-bench --runs 0 --summary)
  # The same with every line routed by the orthogonal router, so that engine keeps working.
  add_test(NAME bench.ortho COMMAND diadraw-bench --engine layered-ortho --runs 0 --summary)
endif()
