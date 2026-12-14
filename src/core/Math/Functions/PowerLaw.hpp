/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file PowerLaw.hpp
//! @brief The power law f(x) = A x^b, as a ParameterizedFunction.
#ifndef DATUM_MATH_PowerLaw
#define DATUM_MATH_PowerLaw
#include <cmath>
#include "ParameterizedFunction.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Power law f(x) = A x^b.
  //!
  //! A is the amplitude (the value at x = 1) and b the exponent: a falling spectrum A x^-n has b = -n. The function is
  //! defined for x > 0; for x <= 0 it is std::pow(x, b): defined for an integer b (infinite at 0 if b < 0), NaN otherwise.
  //!
  //! Everything is analytical:
  //!  - f'(x) = A b x^(b-1), f''(x) = A b (b-1) x^(b-2); the derivative is a power law (derivativeFunction());
  //!  - the antiderivative F(x) = A x^(b+1)/(b+1), or A ln x for b = -1, and the integral over a range, with infinite
  //!    bounds where it converges (high = +infinity for b < -1, low = 0 for b > -1);
  //!  - the expectation values E[x^p] = integral of x^(b+p) / integral of x^b over the range.
  //!
  //! @code
  //!   Datum::MATH::PowerLaw f(2.0, -3.0);                         // 2 x^-3
  //!   double y = f(2.0);                                          // 0.25
  //!   double a = f.integralInRange(1.0, INFINITY);                // 1
  //!   double m = f.expectationValue(1.0, INFINITY);               // 2
  //! @endcode
  //! Parameters (see ParameterizedFunction::parameters()): 0 amplitude, 1 exponent.
  //!
  class PowerLaw : public ParameterizedFunction
  {
  public:

  //! @brief Power law A x^b. @param amplitude A, the value at x = 1 @param exponent b
  PowerLaw(double amplitude=1.0, double exponent=-1.0);
  //! @brief Copy constructor. @param source function to copy
  PowerLaw(const PowerLaw & source) = default;
  //! @brief Copy of the function (see ParameterizedFunction::clone()). @return new function (the caller owns it)
  PowerLaw * clone() const override { return new PowerLaw(*this); }
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  PowerLaw & operator=(const PowerLaw & rhs) = default;
  //! @brief Destructor.
  virtual ~PowerLaw() {}

  using ParameterizedFunction::evaluateAt;
  using ParameterizedFunction::integralInRange;

  //! @brief Value at x. @param x variable (> 0) @return A x^b
  double evaluateAt(double x) const override { return amplitude()*std::pow(x, exponent()); }

  //! @brief Analytical first derivative. @param x variable @return A b x^(b-1) (0 if b = 0)
  double derivativeAt(double x) const override;
  //! @brief Analytical second derivative. @param x variable @return A b (b-1) x^(b-2)
  double secondDerivativeAt(double x) const;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }
  //! @brief Derivative, the power law A b x^(b-1). @param axis 0 @return new PowerLaw (owned by the caller)
  Function * derivativeFunction(unsigned int axis=0) const override
  { return axis == 0 ? new PowerLaw(amplitude()*exponent(), exponent() - 1.0) : nullptr; }

  //!
  //! @brief Antiderivative F(x) = A x^(b+1)/(b+1), or A ln x for b = -1. @param x variable @return F(x)
  //! @throws MathDomainException if b = -1 and x <= 0
  //!
  double antiderivativeAt(double x) const;
  //!
  //! @brief Analytical integral from low to high (negative if low > high). For b = -1, A ln(high/low) on either side of
  //! 0. Infinite bounds and a bound at 0 are allowed where the integral converges.
  //! @param low lower bound @param high upper bound @return integral
  //! @throws MathException if the integral diverges or the function is not defined on the range
  //!
  double integralInRange(double low, double high) const override;
  //!
  //! @brief Analytical expectation value of x over [low, high] with weight A x^b. @param low lower bound @param high
  //! upper bound @return E[x] @throws MathException if an integral diverges or that of f is zero
  //!
  double expectationValue(double low, double high) const override;
  //!
  //! @brief Analytical expectation value of x^power over [low, high] with weight A x^b: the integral of x^(b+power)
  //! divided by that of x^b. @param low lower bound @param high upper bound @param power power of x @return E[x^power]
  //! @throws MathException if an integral diverges or that of f is zero
  //!
  double expectationValue(double low, double high, int power) const override;

  //! @brief Amplitude, the value at x = 1. @return A
  double amplitude() const { return parameterValue(0); }
  //! @brief Exponent. @return b
  double exponent() const { return parameterValue(1); }
  //! @brief Set the amplitude. @param a A
  void setAmplitude(double a) { setParameterValue(0, a); }
  //! @brief Set the exponent. @param b b
  void setExponent(double b) { setParameterValue(1, b); }
  //! @brief Set both parameters. @param a amplitude @param b exponent
  void setParameters(double a, double b) { setParameterValue(0, a); setParameterValue(1, b); }

  //!
  //! @brief Integral of x^c from low to high, low <= high (ln(high/low) for c = -1). @param c power @param low lower
  //! bound @param high upper bound @return integral @throws MathException if it diverges or is not defined
  //!
  static double powerIntegral(double c, double low, double high);
  };

  } // namespace MATH
} // namespace Datum

#endif
