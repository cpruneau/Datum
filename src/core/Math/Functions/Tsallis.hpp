/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Tsallis.hpp
//! @brief The Tsallis function f(x) = A [1 + x/(n T)]^-n, as a ParameterizedFunction.
#ifndef DATUM_MATH_Tsallis
#define DATUM_MATH_Tsallis
#include <cmath>
#include "ParameterizedFunction.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Tsallis function f(x) = A [1 + x/(n T)]^-n, the q-exponential of Tsallis statistics, with q = 1 + 1/n.
  //!
  //! A is the amplitude (the value at x = 0), T the temperature (the inverse slope at x = 0) and n the power of the
  //! tail: f falls exponentially, as A exp(-x/T), for x << n T, and as a power law x^-n for x >> n T; it tends to
  //! A exp(-x/T) as n -> infinity. Used with x the transverse momentum (or the transverse kinetic energy m_T - m) to
  //! describe the spectra of particles in high energy collisions, from their thermal part to their hard tail.
  //! T and n are bounded below by 0. The function is defined for x > -n T (u = 1 + x/(n T) > 0; NaN below).
  //!
  //! Everything is analytical:
  //!  - f'(x) = -(A/T) u^-(n+1), f''(x) = A (n+1)/(n T^2) u^-(n+2);
  //!  - the antiderivative F(x) = A n T u^(1-n)/(1-n), or A T ln u for n = 1, and the integral over a range (to
  //!    +infinity for n > 1);
  //!  - the expectation values E[x^p], p >= 0, from the binomial expansion of x^p = (n T)^p (u - 1)^p (to +infinity
  //!    for n > p + 1); negative powers use the numerical default.
  //!
  //! @code
  //!   Datum::MATH::Tsallis f(1000.0, 0.15, 7.0);        // A = 1000, T = 0.15 GeV, n = 7
  //!   double y  = f(1.0);                               // value at pT = 1 GeV
  //!   double N  = f.integralInRange(0.0, INFINITY);     // A n T/(n - 1) = 175
  //!   double pT = f.expectationValue(0.0, INFINITY);    // n T/(n - 2) = 0.21
  //! @endcode
  //! Parameters (see ParameterizedFunction::parameters()): 0 amplitude, 1 temperature, 2 n.
  //!
  class Tsallis : public ParameterizedFunction
  {
  public:

  //! @brief Tsallis function A [1 + x/(n T)]^-n. @param amplitude A, the value at x = 0 @param temperature T (> 0)
  //! @param n power of the tail (> 0) @throws MathDomainException if T or n is not positive
  Tsallis(double amplitude=1.0, double temperature=1.0, double n=10.0);
  //! @brief Copy constructor. @param source function to copy
  Tsallis(const Tsallis & source) = default;
  //! @brief Copy of the function (see ParameterizedFunction::clone()). @return new function (the caller owns it)
  Tsallis * clone() const override { return new Tsallis(*this); }
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  Tsallis & operator=(const Tsallis & rhs) = default;
  //! @brief Destructor.
  virtual ~Tsallis() {}

  using ParameterizedFunction::evaluateAt;
  using ParameterizedFunction::integralInRange;

  //! @brief Value at x. @param x variable (> -n T) @return A [1 + x/(n T)]^-n
  double evaluateAt(double x) const override { return amplitude()*std::pow(base(x), -n()); }

  //! @brief Analytical first derivative. @param x variable @return -(A/T) u^-(n+1), u = 1 + x/(n T)
  double derivativeAt(double x) const override;
  //! @brief Analytical second derivative. @param x variable @return A (n+1)/(n T^2) u^-(n+2)
  double secondDerivativeAt(double x) const;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //!
  //! @brief Antiderivative F(x) = A n T u^(1-n)/(1-n), or A T ln u for n = 1 (u = 1 + x/(n T)); F -> 0 at +infinity for
  //! n > 1. @param x variable (> -n T) @return F(x)
  //!
  double antiderivativeAt(double x) const;
  //!
  //! @brief Analytical integral from low to high (negative if low > high); high may be +infinity for n > 1.
  //! @param low lower bound @param high upper bound @return integral
  //! @throws MathException if the integral diverges or a bound is at or below -n T
  //!
  double integralInRange(double low, double high) const override;
  //! @brief Analytical expectation value of x over [low, high]. @param low lower bound @param high upper bound
  //! @return E[x] (n T/(n - 2) over [0, +infinity)) @throws MathException if an integral diverges or that of f is zero
  double expectationValue(double low, double high) const override;
  //!
  //! @brief Expectation value of x^power over [low, high]: analytical for power >= 0, numerical (default) otherwise.
  //! @param low lower bound @param high upper bound @param power power of x @return E[x^power]
  //! @throws MathException if an integral diverges or that of f is zero
  //!
  double expectationValue(double low, double high, int power) const override;

  //! @brief Amplitude, the value at x = 0. @return A
  double amplitude() const { return parameterValue(0); }
  //! @brief Temperature. @return T
  double temperature() const { return parameterValue(1); }
  //! @brief Power of the tail. @return n
  double n() const { return parameterValue(2); }
  //! @brief Entropic index of Tsallis statistics. @return q = 1 + 1/n
  double q() const { return 1.0 + 1.0/n(); }
  //! @brief Set the amplitude. @param a A
  void setAmplitude(double a) { setParameterValue(0, a); }
  //! @brief Set the temperature. @param t T (> 0)
  void setTemperature(double t) { setParameterValue(1, t); }
  //! @brief Set the power of the tail. @param n n (> 0)
  void setN(double n) { setParameterValue(2, n); }
  //! @brief Set the three parameters. @param a amplitude @param t temperature @param n power of the tail
  void setParameters(double a, double t, double n) { setParameterValue(0, a); setParameterValue(1, t); setParameterValue(2, n); }

  protected:

  //! @brief u = 1 + x/(n T). @param x variable @return u
  double base(double x) const { return 1.0 + x/(n()*temperature()); }
  //! @brief Integral of u^c du from ua to ub, ua <= ub (ln(ub/ua) for c = -1). @param c power @param ua lower bound
  //! @param ub upper bound @return integral @throws MathException if it diverges
  static double uIntegral(double c, double ua, double ub);
  };

  } // namespace MATH
} // namespace Datum

#endif
