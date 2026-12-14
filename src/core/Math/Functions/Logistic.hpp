/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Logistic.hpp
//! @brief The logistic function (Sigmoid), f(x) = L/(1 + exp(-k (x - x0))), as a Function.
#ifndef DATUM_MATH_Logistic
#define DATUM_MATH_Logistic
#include <vector>
#include "Function.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief The logistic function f(x) = L/(1 + exp(-k (x - x0))), also called the sigmoid (alias Sigmoid). Rank 1.
  //!
  //! L is the maximum (the limit at +infinity for k > 0), k the steepness and x0 the midpoint, where f = L/2. With the
  //! defaults L = 1, k = 1, x0 = 0 it is the standard logistic function sigma(x) = 1/(1 + e^-x). Its constants are
  //! set at construction (or with the setters): they are not fit parameters.
  //!
  //! Everything is analytical and evaluated without overflow for any x:
  //!  - f'(x) = k f (1 - f/L) and f''(x) = k^2 f (1 - f/L)(1 - 2f/L);
  //!  - the antiderivative F(x) = (L/k) ln(1 + exp(k (x - x0))) (the softplus function), with F -> 0 at the end where f
  //!    vanishes, and the integral over a range from the difference of F, without cancellation (L/2 (high - low) if k = 0);
  //!  - the inverse (the logit), x = x0 + ln(y/(L - y))/k for y between 0 and L.
  //! The expectation values use the numerical defaults of Function.
  //!
  //! @code
  //!   Datum::MATH::Sigmoid s;                          // standard logistic function
  //!   double y = s(0.0);                               // 0.5
  //!   Datum::MATH::Logistic f(100.0, 2.0, 5.0);        // 100/(1 + exp(-2 (x - 5)))
  //!   double d = f.derivativeAt(5.0);                  // L k/4 = 50
  //!   double a = f.integralInRange(0.0, 10.0);         // 500 (symmetric about the midpoint)
  //!   double x = f.inverseAt(75.0);                    // 5 + ln(3)/2
  //! @endcode
  //!
  class Logistic : public Function
  {
  public:

  //! @brief Logistic function L/(1 + exp(-k (x - x0))). @param maximum L @param steepness k @param midpoint x0
  Logistic(double maximum=1.0, double steepness=1.0, double midpoint=0.0);
  //! @brief Copy constructor. @param source function to copy
  Logistic(const Logistic & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  Logistic & operator=(const Logistic & rhs) = default;
  //! @brief Destructor.
  virtual ~Logistic() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new Logistic(*this); }

  //! @brief Value at x. @param x variable @return L/(1 + exp(-k (x - x0)))
  double evaluateAt(double x) const override;
  //! @brief Value at x[0]. @param x one value @return f(x[0]) @throws MathException if x is not of size 1
  double evaluateAt(const std::vector<double> & x) const override;
  using Function::evaluateAt;

  //! @brief Analytical first derivative. @param x variable @return k f (1 - f/L)
  double derivativeAt(double x) const override;
  //! @brief Analytical second derivative. @param x variable @return k^2 f (1 - f/L)(1 - 2f/L)
  double secondDerivativeAt(double x) const;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //!
  //! @brief Antiderivative F(x) = (L/k) ln(1 + exp(k (x - x0))), which vanishes where f does (x -> -infinity for
  //! k > 0); L x/2 if k = 0. @param x variable @return F(x)
  //!
  double antiderivativeAt(double x) const;
  //!
  //! @brief Analytical integral from low to high (negative if low > high). An infinite bound is allowed at the end
  //! where f vanishes. @param low lower bound @param high upper bound @return integral
  //! @throws MathException if the integral diverges (an infinite bound where f does not vanish)
  //!
  double integralInRange(double low, double high) const override;
  using Function::integralInRange;

  //!
  //! @brief Inverse function (the logit): x such that f(x) = y. @param y value, strictly between 0 and L
  //! @return x0 + ln(y/(L - y))/k
  //! @throws MathDomainException if y is not strictly between 0 and L; MathException if k or L is 0
  //!
  double inverseAt(double y) const;

  //! @brief The standard logistic function 1/(1 + e^-t), without overflow. @param t argument @return sigma(t)
  static double sigmoid(double t);
  //! @brief The softplus function ln(1 + e^t), without overflow. @param t argument @return softplus(t)
  static double softplus(double t);

  //! @brief Maximum L. @return L
  double maximum() const { return _maximum; }
  //! @brief Steepness k. @return k
  double steepness() const { return _steepness; }
  //! @brief Midpoint x0, where f = L/2. @return x0
  double midpoint() const { return _midpoint; }
  //! @brief Set the maximum. @param maximum L
  void setMaximum(double maximum) { _maximum = maximum; }
  //! @brief Set the steepness. @param steepness k
  void setSteepness(double steepness) { _steepness = steepness; }
  //! @brief Set the midpoint. @param midpoint x0
  void setMidpoint(double midpoint) { _midpoint = midpoint; }

  protected:

  double _maximum;    //!< L
  double _steepness;  //!< k
  double _midpoint;   //!< x0
  };

  //! @brief The sigmoid is the logistic function.
  using Sigmoid = Logistic;

  } // namespace MATH
} // namespace Datum

#endif
