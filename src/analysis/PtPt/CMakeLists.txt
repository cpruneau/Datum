################################################################################################
# Project Datum/PtPt
################################################################################################

################################################################################################
# Create a shared library with geneated dictionary
################################################################################################
add_compile_options(-Wall -Wextra -pedantic)
add_library(PtPt SHARED
PtPtTasks.cpp
PtPtAnalyzer.cpp
PtPtHistos.cpp)

target_link_libraries(PtPt Base  Particles  ${EXTRA_LIBS} )
target_include_directories(PtPt  PUBLIC Base  Particles  PtPt ${EXTRA_INCLUDES} ) 

datum_install(PtPt LIBRARY "$ENV{DATUM_LIB_PATH}")


################################################################################################
# Tests (run with ctest in the build directory; not installed)
################################################################################################
add_executable(TestPtPt tests/TestPtPt.cpp)
target_link_libraries(TestPtPt PtPt Particles Base Math)
add_test(NAME PtPt COMMAND TestPtPt)
