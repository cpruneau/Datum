/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Penalty.cpp
//! @brief Implementation of L1Penalty and L2Penalty.
#include <algorithm>
#include <cmath>
#include "Penalty.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  namespace
  {
  void requireNonNegative(double lambda, const char * where)
  {
  if (!(lambda >= 0.0)) throw MathException("The strength lambda of a penalty must be >= 0", where);
  }

  void requireFinite(double low, double high, const char * where)
  {
  if (!std::isfinite(low) || !std::isfinite(high)) throw MathException("The integral of a penalty diverges over an infinite range", where);
  }

  double sign(double x) { return x > 0.0 ? 1.0 : (x < 0.0 ? -1.0 : 0.0); }

  //! Integral of a box of rank n of sum_j g(beta_j): sum_j [G(high_j) - G(low_j)] times the widths of the other axes.
  template <typename Antiderivative>
  double separableSum(const std::vector<double> & low, const std::vector<double> & high, Antiderivative G, const char * where)
  {
  for (std::size_t i=0; i<low.size(); i++) requireFinite(low[i], high[i], where);
  double sum = 0.0;
  for (std::size_t j=0; j<low.size(); j++)
    {
    double term = G(high[j]) - G(low[j]);
    for (std::size_t i=0; i<low.size(); i++) if (i != j) term *= high[i] - low[i];
    sum += term;
    }
  return sum;
  }
  }

  // ---------------------------------------------------------------- L1Penalty

  L1Penalty::L1Penalty(unsigned int n, double lambda)
  :
  Function(String("L1Penalty"), String("L1 penalty"), String("L1Penalty"), std::max(n, 1u)),
  _lambda(1.0)
  {
  if (n == 0) throw MathException("A penalty needs at least one coefficient", __FUNCTION__);
  setLambda(lambda);
  }

  void L1Penalty::setLambda(double lambda) { requireNonNegative(lambda, __FUNCTION__); _lambda = lambda; }

  double L1Penalty::evaluateAt(double beta) const { checkRank(1, __FUNCTION__); return _lambda*std::fabs(beta); }

  double L1Penalty::evaluateAt(const std::vector<double> & beta) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  double sum = 0.0;
  for (double b : beta) sum += std::fabs(b);
  return _lambda*sum;
  }

  double L1Penalty::derivativeAt(double beta) const { checkRank(1, __FUNCTION__); return _lambda*sign(beta); }

  double L1Penalty::secondDerivativeAt(double beta) const { checkRank(1, __FUNCTION__); (void) beta; return 0.0; }

  VectorND L1Penalty::gradientAt(const std::vector<double> & beta) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  VectorND gradient((unsigned int) beta.size(), 0.0);
  for (unsigned int j=0; j<beta.size(); j++) gradient[j] = _lambda*sign(beta[j]);
  return gradient;
  }

  double L1Penalty::antiderivativeAt(double beta) const { checkRank(1, __FUNCTION__); return 0.5*_lambda*beta*std::fabs(beta); }

  double L1Penalty::integralInRange(double low, double high) const
  {
  checkRank(1, __FUNCTION__);
  requireFinite(low, high, __FUNCTION__);
  return antiderivativeAt(high) - antiderivativeAt(low);
  }

  double L1Penalty::integralInRange(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  return _lambda*separableSum(low, high, [](double b) { return 0.5*b*std::fabs(b); }, __FUNCTION__);
  }

  std::vector<double> L1Penalty::proximal(const std::vector<double> & beta, double step) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  if (!(step >= 0.0)) throw MathException("The step of a proximal operator must be >= 0", __FUNCTION__);
  std::vector<double> result(beta.size());
  double threshold = step*_lambda;
  for (std::size_t j=0; j<beta.size(); j++) result[j] = sign(beta[j])*std::max(std::fabs(beta[j]) - threshold, 0.0);
  return result;
  }

  // ---------------------------------------------------------------- L2Penalty

  L2Penalty::L2Penalty(unsigned int n, double lambda)
  :
  Function(String("L2Penalty"), String("L2 penalty"), String("L2Penalty"), std::max(n, 1u)),
  _lambda(1.0)
  {
  if (n == 0) throw MathException("A penalty needs at least one coefficient", __FUNCTION__);
  setLambda(lambda);
  }

  void L2Penalty::setLambda(double lambda) { requireNonNegative(lambda, __FUNCTION__); _lambda = lambda; }

  double L2Penalty::evaluateAt(double beta) const { checkRank(1, __FUNCTION__); return _lambda*beta*beta; }

  double L2Penalty::evaluateAt(const std::vector<double> & beta) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  double sum = 0.0;
  for (double b : beta) sum += b*b;
  return _lambda*sum;
  }

  double L2Penalty::derivativeAt(double beta) const { checkRank(1, __FUNCTION__); return 2.0*_lambda*beta; }

  double L2Penalty::secondDerivativeAt(double beta) const { checkRank(1, __FUNCTION__); (void) beta; return 2.0*_lambda; }

  VectorND L2Penalty::gradientAt(const std::vector<double> & beta) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  VectorND gradient((unsigned int) beta.size(), 0.0);
  for (unsigned int j=0; j<beta.size(); j++) gradient[j] = 2.0*_lambda*beta[j];
  return gradient;
  }

  double L2Penalty::antiderivativeAt(double beta) const { checkRank(1, __FUNCTION__); return _lambda*beta*beta*beta/3.0; }

  double L2Penalty::integralInRange(double low, double high) const
  {
  checkRank(1, __FUNCTION__);
  requireFinite(low, high, __FUNCTION__);
  return antiderivativeAt(high) - antiderivativeAt(low);
  }

  double L2Penalty::integralInRange(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  return _lambda*separableSum(low, high, [](double b) { return b*b*b/3.0; }, __FUNCTION__);
  }

  std::vector<double> L2Penalty::proximal(const std::vector<double> & beta, double step) const
  {
  checkRank((unsigned int) beta.size(), __FUNCTION__);
  if (!(step >= 0.0)) throw MathException("The step of a proximal operator must be >= 0", __FUNCTION__);
  std::vector<double> result(beta.size());
  for (std::size_t j=0; j<beta.size(); j++) result[j] = beta[j]/(1.0 + 2.0*step*_lambda);
  return result;
  }

  } // namespace MATH
} // namespace Datum
