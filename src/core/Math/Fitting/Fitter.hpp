/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Fitter.hpp
//! @brief Fitter: fit of a ParameterizedFunction to data by least squares or maximum likelihood, and FitResult.
//!
//! @image html FittingClasses.png "Classes of the folder Fitting" width=100%
//! @image latex FittingClasses.pdf "Classes of the folder Fitting" width=\textwidth
#ifndef DATUM__MATH__Fitter
#define DATUM__MATH__Fitter
#include <memory>
#include <vector>
#include "String.hpp"
#include "ChiSquare.hpp"
#include "Likelihood.hpp"
#include "ExtremumSearch.hpp"
#include "DataPointsVector.hpp"
#include "FitRecord.hpp"
#include "FitResult.hpp"
#include "Matrix.hpp"

namespace Datum
{
  namespace MATH
  {

  class ParameterizedFunction;
  class DataPoints;

  //!
  //! @brief Fit of a ParameterizedFunction to data: the parameters that minimize a statistic, -2 ln L (see Likelihood):
  //!  - the chi square of DataPoints of the same rank (the default; see ChiSquare: statistical or total
  //!    uncertainties, optional uncertainties on the coordinates): least squares;
  //!  - the Poisson likelihood of counts (kPoisson; see PoissonLikelihood): binned maximum likelihood, for histograms
  //!    with few entries per bin;
  //!  - any Likelihood, e.g. an UnbinnedLikelihood of individual events: unbinned maximum likelihood.
  //!
  //! Methods:
  //!  - kLevenbergMarquardt (the default): Gauss-Newton steps with an adaptive damping, the standard for least
  //!    squares; fast and precise from reasonable starting values (the current values of the parameters).
  //!  - kSearch: any engine of ExtremumSearch on the chi square as a function of the free parameters (search() sets
  //!    the method, its precision and budget): e.g. differential evolution or simulated annealing when the starting
  //!    values are poor or the chi square has several minima. Global engines need bounds on the free parameters (see
  //!    ParameterizedFunction::setParameterLimits()). The result is then refined by Levenberg-Marquardt (setPolish()).
  //!
  //! Levenberg-Marquardt works on the residuals of a statistic made of residuals (chi square, Poisson likelihood); for
  //! the others (unbinned likelihood) it becomes a damped Newton method on the numerical gradient and curvature of the
  //! statistic. The search engines work on the free parameters scaled by their typical sizes (their ranges, or their
  //! starting values).
  //!
  //! Fixed parameters keep their values; bounded parameters (Low, High, LowHigh) stay within their bounds. Points
  //! with a zero uncertainty (e.g. the empty bins of a histogram) are left out. The uncertainties of the parameters
  //! come from the covariance C = (J^T J)^-1, J being the derivatives of the residuals with respect to the free
  //! parameters at the minimum; without residuals, from C = 2 H^-1, H being the curvature (second derivatives) of
  //! -2 ln L. They can be scaled by chi square / degrees of freedom (setScaleErrors()) when the uncertainties of the
  //! data are not known absolutely.
  //!
  //! The fit leaves the function at the best parameters. record() makes a FitRecord of the last fit (a copy of the
  //! function, the result, the range), to attach to the data (DataPoints::addFit()) or to the function that was
  //! fitted (Function::addFit(); a function is fitted through samples of it, see samples()).
  //!
  //! @code
  //!   Datum::MATH::Normal model(100.0, 0.0, 1.0);          // starting values
  //!   Datum::MATH::Fitter fitter(model, histogram);
  //!   Datum::MATH::FitResult r = fitter.fit();
  //!   if (r.converged) std::cout << r.values[1] << " +- " << r.errors[1] << "  chi2/ndf " << r.chiSquarePerDegreeOfFreedom;
  //! @endcode
  //!
  class Fitter
  {
  public:

  //! @brief Methods of fit.
  enum Method { kLevenbergMarquardt, kSearch };
  //! @brief Statistics of DataPoints.
  enum Statistic { kChiSquare, kPoisson };

  //! @brief Fitter. @param function function fitted (not owned; its parameters are changed by the fit)
  //! @param data data points (not owned) @param statistic chi square or Poisson likelihood
  //! @throws MathException if the ranks differ
  Fitter(ParameterizedFunction & function, const DataPoints & data, Statistic statistic=kChiSquare);
  //! @brief Fitter of any likelihood (e.g. an UnbinnedLikelihood). @param likelihood likelihood (not owned; its
  //! function's parameters are changed by the fit)
  explicit Fitter(Likelihood & likelihood);

  //! @brief The statistic minimized. @return likelihood
  Likelihood & likelihood() { return *_likelihood; }
  //! @brief The chi square (to set its error mode and the use of coordinate uncertainties), for a chi square fit.
  //! @return chi square @throws MathException if the statistic is not the chi square
  ChiSquare & chiSquare();
  //! @brief Method. @return method
  Method method() const { return _method; }
  //! @brief Set the method. @param method method
  void setMethod(Method method) { _method = method; }
  //! @brief The search engine of kSearch (method, options). @return engine
  ExtremumSearch & search() { return _search; }
  //! @brief Whether the result of kSearch is refined by Levenberg-Marquardt. @return true if so
  bool polish() const { return _polish; }
  //! @brief Refine the result of kSearch by Levenberg-Marquardt, or not. @param v refine
  void setPolish(bool v) { _polish = v; }
  //! @brief Set the maximum number of Levenberg-Marquardt iterations. @param n number
  void setMaxIterations(int n) { _maxIterations = n < 1 ? 1 : n; }
  //! @brief Set the tolerances: relative change of the chi square, and relative change of the parameters, below
  //! which the fit has converged. @param chiSquare tolerance on the chi square @param parameters tolerance on the parameters
  void setTolerances(double chiSquare, double parameters) { _chiSquareTolerance = chiSquare; _parameterTolerance = parameters; }
  //! @brief Whether the errors are scaled by sqrt(chi square / degrees of freedom). @return true if so
  bool scaleErrors() const { return _scaleErrors; }
  //! @brief Scale the errors by sqrt(chi square / degrees of freedom), or not. @param v scale
  void setScaleErrors(bool v) { _scaleErrors = v; }

  //! @brief Fit only the points (bins, events) with low <= x <= high (see Likelihood::setRange()), for a function of
  //! rank 1. @param low lower end @param high upper end @throws MathException if low > high or the rank is not 1
  void setRange(double low, double high) { _likelihood->setRange({ low }, { high }); }
  //! @brief Fit only the points inside a box: low[k] <= x[k] <= high[k] for each variable (any rank).
  //! @param low lower ends @param high upper ends @throws MathException if the sizes differ from the rank
  void setRange(const std::vector<double> & low, const std::vector<double> & high) { _likelihood->setRange(low, high); }
  //! @brief Fit all the points (no range; an unbinned likelihood keeps its own range). Regions are kept.
  void clearRange() { _likelihood->setRange({}, {}); }
  //!
  //! @brief Fit only the points of a selection: a box, regions included and regions excluded (see FitSelection).
  //! A point (the center of a bin, an event) is used if it is in the box, in an included region (if any), and in no
  //! excluded region. @param selection selection @throws MathException if it does not fit the rank of the function
  //!
  void setSelection(const FitSelection & selection) { _likelihood->setSelection(selection); }
  //! @brief The points fitted: box and regions. @return selection
  const FitSelection & selection() const { return _likelihood->selection(); }
  //! @brief Add a region to fit (the points used are in at least one included region). @param region region
  //! @throws MathException if it does not fit the rank of the function
  void include(const Region & region) { FitSelection s = selection(); s.include(region); setSelection(s); }
  //! @brief Fit only the points with low <= x[k] <= high, among others included. @param k variable @param low lower end
  //! @param high upper end
  void include(unsigned int k, double low, double high) { include(Region::interval(k, low, high)); }
  //! @brief Leave a region out of the fit. @param region region @throws MathException if it does not fit the rank
  void exclude(const Region & region) { FitSelection s = selection(); s.exclude(region); setSelection(s); }
  //! @brief Leave the points with low <= x[k] <= high out of the fit. @param k variable @param low lower end
  //! @param high upper end
  void exclude(unsigned int k, double low, double high) { exclude(Region::interval(k, low, high)); }
  //! @brief Remove the regions (the range is kept).
  void clearRegions() { FitSelection s = selection(); s.clearRegions(); setSelection(s); }
  //!
  //! @brief Compare the data of a histogram to the average of the function over each bin (3-point Gauss-Legendre
  //! rule along each axis) rather than to its value at the center of the bin: this removes the bias of fits of narrow
  //! peaks or steep slopes in wide bins, for 3^rank evaluations per bin. Off by default. @param v average
  //!
  void setBinAveraging(bool v) { _likelihood->setBinAveraging(v); }
  //!
  //! @brief Starting values of the parameters of a function of Datum from data of rank 1 (the points with
  //! low <= x <= high): for Normal, the largest value, and the mean and standard deviation of x weighted by the
  //! values; for LogNormal, the same in ln x (and the area); for Exponential, a straight line fitted to ln y; for PowerLaw,
  //! a straight line fitted to ln y against ln x; for Tsallis, the best (T, n) of a grid fitted to ln y; for the
  //! polynomials (Constant to Quartic, Polynomial), a least-squares polynomial; for a series of orthogonal polynomials
  //! (OrthogonalSeries), its mapping set for the range (adaptToRange()) and its least-squares coefficients. Fixed
  //! parameters keep their values.
  //! @param function function @param data data @param low lower end @param high upper end
  //! @return false if the class is not known or the data do not allow it (the function is then unchanged)
  //!
  static bool estimate(ParameterizedFunction & function, const DataPoints & data, double low, double high);
  //!
  //! @brief Starting values from data of any rank (the points inside the box [low, high]): for rank 1, as
  //! estimate(function, data, low[0], high[0]); for a Normal2D, the largest value, and the means, standard deviations
  //! and correlation of x and y weighted by the values; for a Polynomial2D, its mapping set for the box and its
  //! least-squares coefficients. Fixed parameters keep their values. @param function function @param data data
  //! @param low lower ends @param high upper ends @return false if the class is not known or the data do not allow it
  //!
  static bool estimate(ParameterizedFunction & function, const DataPoints & data, const std::vector<double> & low, const std::vector<double> & high);
  //!
  //! @brief Starting values from the points of a selection (its box, or the extent of the data if it has none, sets
  //! the mapping of a series or a Polynomial2D; only the points in the selection are used), as the other estimate().
  //! @param function function @param data data @param selection points used @return false if not possible
  //!
  static bool estimate(ParameterizedFunction & function, const DataPoints & data, const FitSelection & selection);

  //! @brief Options of fitAndAttach() (as chosen in the Fit window of DatumGui).
  struct FitOptions
  {
    Statistic statistic = kChiSquare;   //!< chi square, or Poisson likelihood (counts)
    bool   search = false;   //!< a global search (differential evolution) first, refined by Levenberg-Marquardt
    bool   hasRange = false;   //!< fit only the points in [low, high]
    double low = 0;   //!< lower end of the range (hasRange)
    double high = 0;   //!< upper end of the range (hasRange)
    unsigned int samples = 100;   //!< samples of a function fitted (see samples()), along each axis
    String label;   //!< label of the fit (empty: the class of the function and "fit")
    std::vector<double> rangeLow;   //!< lower ends of a range of any rank (used instead of low and high if not empty)
    std::vector<double> rangeHigh;   //!< upper ends of a range of any rank
    bool binAveraging = false;   //!< average the function over the bins of a histogram (see setBinAveraging())
    std::vector<Region> included;   //!< regions fitted (none: the whole range; see FitSelection)
    std::vector<Region> excluded;   //!< regions left out of the fit
  };
  //!
  //! @brief Fit a function to data points and attach the fit to them (DataPoints::addFit()), in one call; the range
  //! and the regions included and excluded choose the points fitted.
  //! @param function function, with its starting values, fixed parameters and bounds (left at the best parameters)
  //! @param data data points @param options statistic, range, method, label @return the record attached
  //! @throws MathException if the fit cannot be made (nothing is attached then)
  //!
  static FitRecord fitAndAttach(ParameterizedFunction & function, DataPoints & data, const FitOptions & options);
  //! @brief fitAndAttach() with the default options. @param function function @param data data @return record
  static FitRecord fitAndAttach(ParameterizedFunction & function, DataPoints & data);
  //!
  //! @brief Fit a function to another one over [low, high], through options.samples samples of it, and attach the
  //! fit to it (Function::addFit()). @param function function fitted @param target function of rank 1 fitted to
  //! @param low lower end @param high upper end @param options method, number of samples, label (the statistic is
  //! the chi square; the range is [low, high]) @return the record attached @throws MathException if the fit fails
  //!
  static FitRecord fitAndAttach(ParameterizedFunction & function, Function & target, double low, double high, const FitOptions & options);
  //! @brief fitAndAttach() of a function with the default options. @return record
  static FitRecord fitAndAttach(ParameterizedFunction & function, Function & target, double low, double high);
  //!
  //! @brief Fit a function to another one of any rank (1 or 2) over a box, through options.samples samples along each
  //! axis (see samples()), and attach the fit to it. @param function function fitted @param target function fitted to
  //! @param low lower ends @param high upper ends @param options method, samples, label @return record attached
  //! @throws MathException if the ranks differ, are above 2, or the fit fails
  //!
  static FitRecord fitAndAttach(ParameterizedFunction & function, Function & target, const std::vector<double> & low,
                                const std::vector<double> & high, const FitOptions & options);

  //! @brief Fit: the function is left at the best parameters. @return result
  //! @throws MathException if there is no free parameter or no point can be used
  FitResult fit();
  //!
  //! @brief Covariance of the free parameters at their current values: (J^T J)^-1 for a statistic made of residuals,
  //! otherwise 2 H^-1. @param covariance set to the covariance @return false if it cannot be computed (singular)
  //!
  bool covarianceAt(Matrix & covariance);
  //! @brief Result of the last fit. @return result
  const FitResult & result() const { return _result; }
  //!
  //! @brief Record of the last fit, to attach to the data or the function fitted: a copy of the function (at the best
  //! parameters), the result, the range covered by the points used, and a label.
  //! @param label label (empty: the class of the function and "fit", e.g. "Normal fit")
  //! @return record
  //! @throws MathException if no fit was made, or the function cannot be copied (see ParameterizedFunction::clone())
  //!
  FitRecord record(const String & label="") const;
  //!
  //! @brief Samples of a function of rank 1, to fit another function to it: n points equally spaced over [low, high]
  //! (ends included), each with the same uncertainty (the chi square is then the sum of the squared differences
  //! divided by error^2). @param function function sampled @param low lower end @param high upper end @param n number
  //! of points (at least 2) @param error uncertainty given to each point @return points
  //! @throws MathException if the function is not of rank 1, n < 2 or error <= 0
  //!
  static DataPointsVector samples(const Function & function, double low, double high, unsigned int n, double error=1.0);
  //!
  //! @brief Samples of a function of rank 2 on a grid of nx x ny points over [xLow, xHigh] x [yLow, yHigh] (ends
  //! included), each with the same uncertainty. @param function function sampled @param xLow left @param xHigh right
  //! @param nx points along x (at least 2) @param yLow bottom @param yHigh top @param ny points along y (at least 2)
  //! @param error uncertainty of each point @return points (x, y, f(x,y))
  //! @throws MathException if the function is not of rank 2, nx or ny < 2, or error <= 0
  //!
  static DataPointsVector samples(const Function & function, double xLow, double xHigh, unsigned int nx,
                                  double yLow, double yHigh, unsigned int ny, double error=1.0);

  protected:

  //! @brief Set the free parameters (clamped to their bounds). @param p values of the free parameters
  void setFree(const std::vector<double> & p);
  //! @brief Residuals of the points used. @param r residuals @return false if they cannot be computed
  bool residuals(std::vector<double> & r);
  //! @brief Statistic at free parameters p (the parameters are left at p). @param p values @return statistic, or
  //! +infinity if it cannot be computed
  double chiSquareAt(const std::vector<double> & p);
  //! @brief Second derivatives of the statistic with respect to the free parameters. @param p values
  //! @param hessian m x m matrix @return false if they cannot be computed
  bool hessian(const std::vector<double> & p, Matrix & hessian);
  //! @brief Prepare a fit: free parameters, points used, scales. @throws MathException as fit()
  void prepare();
  //! @brief Derivatives of the residuals with respect to the free parameters (central differences, one-sided at a
  //! bound). @param p values of the free parameters @param jacobian n x m matrix @return false if they cannot be computed
  bool jacobian(const std::vector<double> & p, Matrix & jacobian);
  //! @brief Levenberg-Marquardt from the current values. @param result result (updated) @return true if converged
  bool levenbergMarquardt(FitResult & result);
  //! @brief Damped Newton method (Levenberg-Marquardt on the gradient and curvature of the statistic), for a statistic
  //! without residuals. @param result result (updated) @return true if converged
  bool newton(FitResult & result);
  //! @brief Numerical gradient of the statistic. @param p values of the free parameters @param gradient gradient
  //! @return false if it cannot be computed
  bool gradient(const std::vector<double> & p, std::vector<double> & gradient);
  //! @brief Fill the covariance, errors and quality of the result at the current values. @param result result
  void finish(FitResult & result);
  //! @brief Starting values from data of rank 1 in [low, high] and in the regions. @return false if not possible
  static bool estimateRank1(ParameterizedFunction & function, const DataPoints & data, double low, double high, const FitSelection & regions);
  //! @brief Starting values from data of rank 1 or 2 in the box and in the regions. @return false if not possible
  static bool estimateRank2(ParameterizedFunction & function, const DataPoints & data, const std::vector<double> & low,
                            const std::vector<double> & high, const FitSelection & regions);

  ParameterizedFunction & _function;   //!< function fitted
  std::unique_ptr<Likelihood> _owned;   //!< statistic made by the fitter (DataPoints constructor)
  Likelihood * _likelihood;   //!< statistic minimized
  Method _method;   //!< method
  ExtremumSearch _search;   //!< engine of kSearch
  bool   _polish;   //!< kSearch refined by Levenberg-Marquardt
  int    _maxIterations;   //!< Levenberg-Marquardt iterations allowed
  double _chiSquareTolerance;   //!< relative change of the chi square at convergence
  double _parameterTolerance;   //!< relative change of the parameters at convergence
  bool   _scaleErrors;   //!< errors scaled by sqrt(chi2/ndf)
  std::vector<unsigned int> _free;   //!< indices of the free parameters
  std::vector<double> _scale;   //!< typical size of each free parameter (for the derivatives)
  long   _nEvaluations;   //!< evaluations of all the residuals
  bool   _fitted = false;   //!< a fit was made
  FitResult _result;   //!< result of the last fit
  };

  } // namespace MATH
} // namespace Datum

#endif // !DATUM__MATH__Fitter
