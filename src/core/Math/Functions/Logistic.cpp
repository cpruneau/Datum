/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Logistic.cpp
//! @brief Implementation of Logistic (Sigmoid).
#include <algorithm>
#include <cmath>
#include "Logistic.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  Logistic::Logistic(double maximum, double steepness, double midpoint)
  :
  Function(String("Logistic"), String("Logistic function"), String("Logistic"), 1),
  _maximum(maximum),
  _steepness(steepness),
  _midpoint(midpoint)
  { }

  double Logistic::sigmoid(double t)
  {
  if (t >= 0.0) return 1.0/(1.0 + std::exp(-t));
  double e = std::exp(t);
  return e/(1.0 + e);
  }

  double Logistic::softplus(double t)
  {
  if (std::isinf(t)) return t > 0.0 ? t : 0.0;
  return std::max(t, 0.0) + std::log1p(std::exp(-std::fabs(t)));
  }

  double Logistic::evaluateAt(double x) const
  {
  return _maximum*sigmoid(_steepness*(x - _midpoint));
  }

  double Logistic::evaluateAt(const std::vector<double> & x) const
  {
  checkRank(x.size(), __FUNCTION__);
  return evaluateAt(x[0]);
  }

  double Logistic::derivativeAt(double x) const
  {
  double t = _steepness*(x - _midpoint);
  double s = sigmoid(t);
  return _maximum*_steepness*s*sigmoid(-t);     // 1 - s computed as sigma(-t): no cancellation
  }

  double Logistic::secondDerivativeAt(double x) const
  {
  double t = _steepness*(x - _midpoint);
  double s = sigmoid(t), c = sigmoid(-t);
  return _maximum*_steepness*_steepness*s*c*(c - s);
  }

  double Logistic::antiderivativeAt(double x) const
  {
  if (_steepness == 0.0) return 0.5*_maximum*x;
  return _maximum/_steepness*softplus(_steepness*(x - _midpoint));
  }

  double Logistic::integralInRange(double low, double high) const
  {
  if (low == high || _maximum == 0.0) return 0.0;
  if (low > high) return -integralInRange(high, low);
  double result;
  if (_steepness == 0.0)
    result = 0.5*_maximum*(high - low);
  else
    {
    // softplus(tb) - softplus(ta) = [max(tb,0) - max(ta,0)] + [ln(1 + e^-|tb|) - ln(1 + e^-|ta|)]: the large terms
    // are subtracted exactly, the small ones are bounded by ln 2
    double ta = _steepness*(low - _midpoint), tb = _steepness*(high - _midpoint);
    auto positive = [](double t) { return std::max(t, 0.0); };
    auto rest = [](double t) { return std::isinf(t) ? 0.0 : std::log1p(std::exp(-std::fabs(t))); };
    double linear = (std::isinf(ta) && std::isinf(tb) && ta*tb > 0.0) ? 0.0 : positive(tb) - positive(ta);
    result = _maximum/_steepness*(linear + rest(tb) - rest(ta));
    }
  if (!std::isfinite(result)) throw MathException("Integral of the logistic function diverges over the range", __FUNCTION__);
  return result;
  }

  double Logistic::inverseAt(double y) const
  {
  if (_steepness == 0.0 || _maximum == 0.0)
    throw MathException("A logistic function of steepness 0 or maximum 0 has no inverse", __FUNCTION__);
  double r = y/_maximum;
  if (!(r > 0.0 && r < 1.0))
    throw MathDomainException(std::min(0.0, _maximum), std::max(0.0, _maximum), y,
                              "The value must be strictly between 0 and the maximum", __FUNCTION__);
  return _midpoint + std::log(r/(1.0 - r))/_steepness;
  }

  } // namespace MATH
} // namespace Datum
