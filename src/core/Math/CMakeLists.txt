################################################################################################
# Project Datum/Math
#
# One library (libMath) and one ROOT dictionary, the sources in sub-folders by subject:
#   Basic          basic numerical functions, constants, exceptions, complex numbers
#   LinearAlgebra  matrices and vectors (2D, 3D, n-D, Lorentz)
#   Functions      Function, ParameterizedFunction and the functions of Datum, special functions, fields
#   Interpolation  interpolation of tables and grids, piecewise polynomials, cubic splines, Interpolation
#   Integral       integrators (trapezoid, Simpson, Romberg, Gauss-Legendre, Monte Carlo), Integration, sampled rules
#   Derivative     finite differences, Differentiation, Derivative
#   Data           data points, histograms, profiles, tables
#   Search         extremum searches (SearchEngine and its engines, ExtremumSearch)
#   Fitting        fits (Fitter, likelihoods, chi square, Bayesian fits, fit records)
#   StatisticalTests  statistical tests (binomial, Poisson, z, t, chi square, histograms, Kolmogorov-Smirnov)
#   Statistics     descriptive statistics of data: summaries, covariances, correlations (Pearson, Spearman, Kendall)
#   Fourier        Fourier transforms: of the functions (analytical, on a domain, series), FourierTransform, FourierTools
################################################################################################

################################################################################################
# Create a shared library with geneated dictionary
################################################################################################
add_compile_options(-Wall -Wextra -pedantic)
add_library(Math SHARED
FolderTypes.cpp
MathReflection.cpp
# Basic
Basic/Complex.cpp
Basic/MathBasicFunctions.cpp
Basic/MathBasicGeometry.cpp
Basic/MathBasicSearch.cpp
Basic/MathBasicSortingFunctions.cpp
Basic/MathBasicStatistics.cpp
Basic/MathConstants.cpp
Basic/MathExceptions.cpp
# Interpolation
Interpolation/CubicSpline.cpp
Interpolation/Interpolation.cpp
Interpolation/InterpolationTools.cpp
Interpolation/MathBasicInterpolation.cpp
Interpolation/PiecewisePolynomial.cpp
# Integral
Integral/GaussLegendreIntegrator.cpp
Integral/Integration.cpp
Integral/Integrator.cpp
Integral/MathBasicIntegration.cpp
Integral/MonteCarloIntegrator.cpp
Integral/RombergIntegrator.cpp
Integral/SimpsonIntegrator.cpp
Integral/TrapezoidIntegrator.cpp
# Derivative
Derivative/Derivative.cpp
Derivative/Differentiation.cpp
Derivative/FiniteDifference.cpp
# LinearAlgebra
LinearAlgebra/Matrix.cpp
LinearAlgebra/Vector2D.cpp
LinearAlgebra/Vector3D.cpp
LinearAlgebra/VectorLorentz.cpp
LinearAlgebra/VectorND.cpp
# Functions
Functions/Bessel.cpp
Functions/BezierCurve.cpp
Functions/BesselFunction.cpp
Functions/BesselFunctions.cpp
Functions/CompositeFunction.cpp
Functions/CrossEntropy.cpp
Functions/Constant.cpp
Functions/ContinuousDistributions.cpp
Functions/Cubic.cpp
Functions/DiscreteDistributions.cpp
Functions/Exponential.cpp
Functions/FourierDecomposition.cpp
Functions/Function.cpp
Functions/FunctionRegistry.cpp
Functions/FunctionVector.cpp
Functions/GaussianKernel.cpp
Functions/Laguerre.cpp
Functions/Legendre.cpp
Functions/Linear.cpp
Functions/Logistic.cpp
Functions/MultivariateDistributions.cpp
Functions/LogNormal.cpp
Functions/Normal.cpp
Functions/Normal2D.cpp
Functions/OrthogonalSeries.cpp
Functions/ParameterizedComposite.cpp
Functions/Parabolic.cpp
Functions/Parameter.cpp
Functions/ParameterizedFunction.cpp
Functions/Penalty.cpp
Functions/Polynomial.cpp
Functions/Polynomial2D.cpp
Functions/PowerLaw.cpp
Functions/Quartic.cpp
Functions/RadialBasisFunction.cpp
Functions/RegularMesh.cpp
Functions/ScalarField.cpp
Functions/SignalFunctions.cpp
Functions/SpecialFunctions.cpp
Functions/SphericalHarmonics.cpp
Functions/Tsallis.cpp
Functions/VectorField.cpp
Functions/VectorFunction.cpp
Functions/XmlScalarField.cpp
Functions/XmlVectorField.cpp
# Data
Data/DataPoint.cpp
Data/DataPoint2D.cpp
Data/DataPoint3D.cpp
Data/DataPointColumns.cpp
Data/DataPointND.cpp
Data/DataPoints.cpp
Data/DataPointsVector.cpp
Data/Histogram.cpp
Data/Partition.cpp
Data/Profile.cpp
Data/MomentsProfile.cpp
Data/HistogramSyst.cpp
Data/Table2D.cpp
Data/TableConversion.cpp
# Search
Search/AnnealingSearch.cpp
Search/DivideAndConquerSearch.cpp
Search/EvolutionarySearch.cpp
Search/ExploreExploitSearch.cpp
Search/ExtremumSearch.cpp
Search/GradientSearch.cpp
Search/GreedySearch.cpp
Search/HillClimbingSearch.cpp
Search/ScanSearch.cpp
Search/Region.cpp
Search/SearchDomain.cpp
Search/SearchEngine.cpp
Search/SearchProblem.cpp
# Fitting
Fitting/BayesianFitter.cpp
Fitting/CalculateFourierDecomposition.cpp
Fitting/ChiSquare.cpp
Fitting/FitRecord.cpp
Fitting/FitSelection.cpp
Fitting/FitViews.cpp
Fitting/Fitter.cpp
Fitting/Likelihood.cpp
Fitting/MetropolisHastings.cpp
Fitting/ModelValues.cpp
Fitting/Prior.cpp
# Statistics
Statistics/TableStatistics.cpp
# Fourier
Fourier/FourierTools.cpp
Fourier/FourierTransform.cpp
Fourier/FunctionFourier.cpp
Fourier/FunctionTransforms.cpp
# StatisticalTests
StatisticalTests/Distributions.cpp
StatisticalTests/StatisticalTests.cpp
Random/MersenneTwister.cpp
Random/RandomDistribution.cpp
Random/RandomGenerator.cpp
Random/SelectionGenerator.cpp)

target_link_libraries(Math Base ${EXTRA_LIBS} )
target_include_directories(Math  PUBLIC Base ${EXTRA_INCLUDES} )
# the headers are included by their names (e.g. #include "Histogram.hpp"): each sub-folder is on the include path,
# here for the library and its dictionary, and in src/CMakeLists.txt for the other modules

# Tests (run with ctest in the build directory; not installed)
add_executable(TestMathReflection tests/TestMathReflection.cpp)
target_link_libraries(TestMathReflection Math Base)
add_test(NAME MathReflection COMMAND TestMathReflection)
add_executable(TestRandom Random/tests/TestRandom.cpp)
target_link_libraries(TestRandom Math Base)
add_test(NAME Random COMMAND TestRandom)
add_executable(TestExtremumSearch Search/tests/TestExtremumSearch.cpp)
target_link_libraries(TestExtremumSearch Math Base)
add_test(NAME ExtremumSearch COMMAND TestExtremumSearch)
add_executable(TestFitter Fitting/tests/TestFitter.cpp)
target_link_libraries(TestFitter Math Base)
add_test(NAME Fitter COMMAND TestFitter)
add_executable(TestLikelihood Fitting/tests/TestLikelihood.cpp)
target_link_libraries(TestLikelihood Math Base)
add_test(NAME Likelihood COMMAND TestLikelihood)
add_executable(TestBayesian Fitting/tests/TestBayesian.cpp)
target_link_libraries(TestBayesian Math Base)
add_test(NAME Bayesian COMMAND TestBayesian)
add_executable(TestFits Fitting/tests/TestFits.cpp)
target_link_libraries(TestFits Math Base)
add_test(NAME Fits COMMAND TestFits)
add_executable(TestFitStorage Fitting/tests/TestFitStorage.cpp)
target_link_libraries(TestFitStorage Math Base)
add_test(NAME FitStorage COMMAND TestFitStorage)
add_executable(TestFitFunctions Functions/tests/TestFitFunctions.cpp)
target_link_libraries(TestFitFunctions Math Base)
add_test(NAME FitFunctions COMMAND TestFitFunctions)
add_executable(TestStatisticalTests StatisticalTests/tests/TestStatisticalTests.cpp)
target_link_libraries(TestStatisticalTests Math Base)
add_test(NAME StatisticalTests COMMAND TestStatisticalTests)
add_executable(TestTableStatistics Statistics/tests/TestTableStatistics.cpp)
target_link_libraries(TestTableStatistics Math Base)
add_test(NAME TableStatistics COMMAND TestTableStatistics)
add_executable(TestFourierTransforms Fourier/tests/TestFourierTransforms.cpp)
target_link_libraries(TestFourierTransforms Math Base)
add_test(NAME FourierTransforms COMMAND TestFourierTransforms)
add_executable(TestFits2D Fitting/tests/TestFits2D.cpp)
target_link_libraries(TestFits2D Math Base)
add_test(NAME Fits2D COMMAND TestFits2D)
add_executable(TestFitRegions Fitting/tests/TestFitRegions.cpp)
target_link_libraries(TestFitRegions Math Base)
add_test(NAME FitRegions COMMAND TestFitRegions)
add_executable(TestBezierCurve Functions/tests/TestBezierCurve.cpp)
target_link_libraries(TestBezierCurve Math Base)
add_test(NAME BezierCurve COMMAND TestBezierCurve)
add_executable(TestFourierDecomposition Functions/tests/TestFourierDecomposition.cpp)
target_link_libraries(TestFourierDecomposition Math Base)
add_test(NAME FourierDecomposition COMMAND TestFourierDecomposition)
add_executable(TestDistributionFunctions Functions/tests/TestDistributionFunctions.cpp)
target_link_libraries(TestDistributionFunctions Math Base)
add_test(NAME DistributionFunctions COMMAND TestDistributionFunctions)
add_executable(TestElementaryFunctions Functions/tests/TestElementaryFunctions.cpp)
target_link_libraries(TestElementaryFunctions Math Base)
add_test(NAME ElementaryFunctions COMMAND TestElementaryFunctions)
add_executable(TestLearningFunctions Functions/tests/TestLearningFunctions.cpp)
target_link_libraries(TestLearningFunctions Math Base)
add_test(NAME LearningFunctions COMMAND TestLearningFunctions)
add_executable(TestVectorField Functions/tests/TestVectorField.cpp)
target_link_libraries(TestVectorField Math Base)
add_test(NAME VectorField COMMAND TestVectorField)
add_executable(TestCalculateFourierDecomposition Fitting/tests/TestCalculateFourierDecomposition.cpp)
target_link_libraries(TestCalculateFourierDecomposition Math Base)
add_test(NAME CalculateFourierDecomposition COMMAND TestCalculateFourierDecomposition)
add_executable(TestFunctionStorage Functions/tests/TestFunctionStorage.cpp)
target_link_libraries(TestFunctionStorage Math Base)
add_test(NAME FunctionStorage COMMAND TestFunctionStorage)

add_executable(TestHistogramStorage Data/tests/TestHistogramStorage.cpp)
target_link_libraries(TestHistogramStorage Math Base)
add_test(NAME HistogramStorage COMMAND TestHistogramStorage WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
add_executable(TestTableConversion Data/tests/TestTableConversion.cpp)
target_link_libraries(TestTableConversion Math Base)
add_test(NAME TableConversion COMMAND TestTableConversion)
add_executable(TestMomentsProfile Data/tests/TestMomentsProfile.cpp)
target_link_libraries(TestMomentsProfile Math Base)
add_test(NAME MomentsProfile COMMAND TestMomentsProfile WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
add_executable(TestRebin Data/tests/TestRebin.cpp)
target_link_libraries(TestRebin Math Base)
add_test(NAME Rebin COMMAND TestRebin)
add_executable(TestDataPointSyst Data/tests/TestDataPointSyst.cpp)
target_link_libraries(TestDataPointSyst Math Base)
add_test(NAME DataPointSyst COMMAND TestDataPointSyst)
add_executable(TestVariableBins Data/tests/TestVariableBins.cpp)
target_link_libraries(TestVariableBins Math Base)
add_test(NAME VariableBins COMMAND TestVariableBins)
add_executable(TestHistogramSyst Data/tests/TestHistogramSyst.cpp)
target_link_libraries(TestHistogramSyst Math Base)
add_test(NAME HistogramSyst COMMAND TestHistogramSyst)
add_executable(TestInterpolation Interpolation/tests/TestInterpolation.cpp)
target_link_libraries(TestInterpolation Math Base)
add_test(NAME Interpolation COMMAND TestInterpolation)
add_executable(TestRunningMoments Basic/tests/TestRunningMoments.cpp)
target_link_libraries(TestRunningMoments Math Base)
add_test(NAME RunningMoments COMMAND TestRunningMoments)
add_executable(TestIntegral Integral/tests/TestIntegral.cpp)
target_link_libraries(TestIntegral Math Base)
add_test(NAME Integral COMMAND TestIntegral)
add_executable(TestDerivative Derivative/tests/TestDerivative.cpp)
target_link_libraries(TestDerivative Math Base)
add_test(NAME Derivative COMMAND TestDerivative)

datum_install(Math LIBRARY "$ENV{DATUM_LIB_PATH}")

