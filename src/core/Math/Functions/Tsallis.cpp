/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Tsallis.cpp
//! @brief Implementation of Tsallis.
#include <algorithm>
#include <cmath>
#include "Tsallis.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  Tsallis::Tsallis(double amplitude, double temperature, double n)
  :
  ParameterizedFunction({Parameter("amplitude", amplitude),
                         Parameter("temperature", temperature, Parameter::Low, 0.0),
                         Parameter("n", n, Parameter::Low, 0.0)})
  { }

  double Tsallis::derivativeAt(double x) const
  {
  return -amplitude()/temperature()*std::pow(base(x), -n() - 1.0);
  }

  double Tsallis::secondDerivativeAt(double x) const
  {
  double t = temperature();
  return amplitude()*(n() + 1.0)/(n()*t*t)*std::pow(base(x), -n() - 2.0);
  }

  double Tsallis::antiderivativeAt(double x) const
  {
  double u = base(x), t = temperature();
  if (!(u > 0.0)) throw MathDomainException(-n()*t, INFINITY, x, "The Tsallis function needs x > -n T", __FUNCTION__);
  if (n() == 1.0) return amplitude()*t*std::log(u);
  return amplitude()*n()*t*std::pow(u, 1.0 - n())/(1.0 - n());
  }

  double Tsallis::uIntegral(double c, double ua, double ub)
  {
  if (ua == ub) return 0.0;
  double result = (c == -1.0) ? std::log(ub/ua) : (std::pow(ub, c + 1.0) - std::pow(ua, c + 1.0))/(c + 1.0);
  if (!std::isfinite(result)) throw MathException("Integral of the Tsallis function diverges over the range", __FUNCTION__);
  return result;
  }

  double Tsallis::integralInRange(double low, double high) const
  {
  if (low == high || amplitude() == 0.0) return 0.0;
  if (low > high) return -integralInRange(high, low);
  double ua = base(low), ub = base(high);
  if (!(ua > 0.0)) throw MathException("The Tsallis function is defined for x > -n T only", __FUNCTION__);
  // dx = n T du
  return amplitude()*n()*temperature()*uIntegral(-n(), ua, ub);
  }

  double Tsallis::expectationValue(double low, double high) const
  {
  return expectationValue(low, high, 1);
  }

  double Tsallis::expectationValue(double low, double high, int power) const
  {
  if (power < 0) return ParameterizedFunction::expectationValue(low, high, power);
  if (low > high) std::swap(low, high);
  if (low == high) return std::pow(low, power);
  if (power == 0) return 1.0;
  double ua = base(low), ub = base(high);
  if (!(ua > 0.0)) throw MathException("The Tsallis function is defined for x > -n T only", __FUNCTION__);
  double norm = uIntegral(-n(), ua, ub);
  if (norm == 0.0 || amplitude() == 0.0) throw MathException("Integral of the function over the range is zero", __FUNCTION__);
  // x^p = (n T)^p (u - 1)^p = (n T)^p sum_j C(p, j) u^j (-1)^(p-j)
  double sum = 0.0, binomial = 1.0;
  for (int j=0; j<=power; j++)
    {
    if (j > 0) binomial *= double(power - j + 1)/j;
    sum += binomial*(((power - j)%2) ? -1.0 : 1.0)*uIntegral(j - n(), ua, ub);
    }
  return std::pow(n()*temperature(), power)*sum/norm;
  }

  } // namespace MATH
} // namespace Datum
