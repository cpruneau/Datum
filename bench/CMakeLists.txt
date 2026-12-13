# Benchmarks of Datum (bench/README.md): built when DATUM_WITH_BENCHMARKS is ON (src/CMakeLists.txt), not installed.
# The ROOT and PYTHIA programs of reference are built outside CMake by bench/RunBenchmarks.py.
add_executable(DatumBench DatumBench.cpp)
target_include_directories(DatumBench PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(DatumBench Math Base)
