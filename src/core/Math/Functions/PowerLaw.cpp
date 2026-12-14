/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file PowerLaw.cpp
//! @brief Implementation of PowerLaw.
#include <algorithm>
#include <cmath>
#include "PowerLaw.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  PowerLaw::PowerLaw(double amplitude, double exponent)
  :
  ParameterizedFunction({Parameter("amplitude", amplitude), Parameter("exponent", exponent)})
  { }

  double PowerLaw::derivativeAt(double x) const
  {
  if (exponent() == 0.0) return 0.0;
  return amplitude()*exponent()*std::pow(x, exponent() - 1.0);
  }

  double PowerLaw::secondDerivativeAt(double x) const
  {
  double b = exponent();
  if (b == 0.0 || b == 1.0) return 0.0;
  return amplitude()*b*(b - 1.0)*std::pow(x, b - 2.0);
  }

  double PowerLaw::antiderivativeAt(double x) const
  {
  double c = exponent() + 1.0;
  if (c == 0.0)
    {
    if (!(x > 0.0)) throw MathDomainException(0.0, INFINITY, x, "The antiderivative A ln x needs x > 0", __FUNCTION__);
    return amplitude()*std::log(x);
    }
  return amplitude()*std::pow(x, c)/c;
  }

  double PowerLaw::powerIntegral(double c, double low, double high)
  {
  if (low == high) return 0.0;
  double result;
  if (c == -1.0)
    {
    if (!(low*high > 0.0) || std::isinf(low) || std::isinf(high))
      throw MathException("Integral of 1/x diverges over the range", __FUNCTION__);
    result = std::log(high/low);
    }
  else
    {
    bool integer = c == std::floor(c);
    if (!integer && low < 0.0) throw MathException("x^c is not defined for x < 0 (c not an integer)", __FUNCTION__);
    if (c < 0.0 && low < 0.0 && high > 0.0) throw MathException("Integral diverges: x^c is infinite at 0", __FUNCTION__);
    result = (std::pow(high, c + 1.0) - std::pow(low, c + 1.0))/(c + 1.0);
    }
  if (!std::isfinite(result)) throw MathException("Integral of a power of x diverges over the range", __FUNCTION__);
  return result;
  }

  double PowerLaw::integralInRange(double low, double high) const
  {
  if (low == high || amplitude() == 0.0) return 0.0;
  if (low > high) return -integralInRange(high, low);
  return amplitude()*powerIntegral(exponent(), low, high);
  }

  double PowerLaw::expectationValue(double low, double high) const
  {
  return expectationValue(low, high, 1);
  }

  double PowerLaw::expectationValue(double low, double high, int power) const
  {
  if (low > high) std::swap(low, high);
  if (low == high) return std::pow(low, power);
  if (power == 0) return 1.0;
  checkPowerRange(low, high, power, __FUNCTION__);
  double norm = powerIntegral(exponent(), low, high);
  if (norm == 0.0 || amplitude() == 0.0)
    throw MathException("Integral of the function over the range is zero", __FUNCTION__);
  return powerIntegral(exponent() + power, low, high)/norm;
  }

  } // namespace MATH
} // namespace Datum
