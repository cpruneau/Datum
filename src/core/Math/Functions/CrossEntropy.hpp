/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file CrossEntropy.hpp
//! @brief The binary cross-entropy (log-loss) -[y ln p + (1 - y) ln(1 - p)], as a Function of (y, p).
#ifndef DATUM_MATH_CrossEntropy
#define DATUM_MATH_CrossEntropy
#include <vector>
#include "Function.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Binary cross-entropy, or log-loss, L(y, p) = -[y ln p + (1 - y) ln(1 - p)] (alias LogLoss): the loss of a
  //! predicted probability p for a label y (0 or 1, or a probability between 0 and 1). A function of rank 2, of the
  //! variables (y, p) in that order.
  //!
  //! p is clipped to [eps, 1 - eps] (eps = 1e-15 by default), so that the loss stays finite (at most -ln eps, about
  //! 34.5) when a prediction is certain and wrong; eps = 0 gives the exact, unbounded loss.
  //!
  //! Analytical:
  //!  - the gradient: dL/dy = ln((1 - p)/p), dL/dp = (p - y)/(p (1 - p)) (0 where p is clipped);
  //!  - the integral over a box of (y, p) with p within [eps, 1 - eps] (L is linear in y; ln p and ln(1 - p) have
  //!    elementary antiderivatives), numerical otherwise.
  //! meanLoss() gives the average loss of a set of predictions, the usual objective of a logistic regression or a
  //! binary classifier (with Logistic as the link function: the derivative of the loss with respect to the argument t
  //! of p = sigma(t) is p - y).
  //!
  //! @code
  //!   Datum::MATH::LogLoss loss;
  //!   double l = loss.evaluateAt(1.0, 0.9);                         // -ln 0.9 = 0.105
  //!   double m = Datum::MATH::CrossEntropy::meanLoss({1, 0, 1}, {0.9, 0.2, 0.6});
  //! @endcode
  //!
  class CrossEntropy : public Function
  {
  public:

  //! @brief Cross-entropy. @param epsilon p clipped to [eps, 1 - eps] (0 <= eps < 1/2) @throws MathException if eps is
  //! outside [0, 1/2)
  explicit CrossEntropy(double epsilon=1.0E-15);
  //! @brief Copy constructor. @param source function to copy
  CrossEntropy(const CrossEntropy & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  CrossEntropy & operator=(const CrossEntropy & rhs) = default;
  //! @brief Destructor.
  virtual ~CrossEntropy() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new CrossEntropy(*this); }

  //! @brief Loss of a prediction. @param y label (0 or 1, or a probability) @param p predicted probability @return L(y, p)
  double evaluateAt(double y, double p) const override;
  //! @brief Loss at (y, p). @param x y and p @return L(y, p) @throws MathException if the size is not 2
  double evaluateAt(const std::vector<double> & x) const override;
  using Function::evaluateAt;

  //! @brief Analytical gradient. @param x y and p @return (ln((1 - p)/p), (p - y)/(p (1 - p)))
  VectorND gradientAt(const std::vector<double> & x) const override;
  using Function::gradientAt;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //!
  //! @brief Integral over [yLow, yHigh] x [pLow, pHigh]: analytical if the range of p is within [eps, 1 - eps], numerical
  //! otherwise. @param yLow lower bound of y @param yHigh upper bound of y @param pLow lower bound of p @param pHigh upper
  //! bound of p @return integral
  //!
  double integralInRange(double yLow, double yHigh, double pLow, double pHigh) const override;
  //! @brief Integral over a box (the version with four bounds). @param low lower bounds @param high upper bounds
  //! @return integral @throws MathException if the sizes are not 2
  double integralInRange(const std::vector<double> & low, const std::vector<double> & high) const override;
  using Function::integralInRange;

  //! @brief Loss of one prediction, p clipped to [epsilon, 1 - epsilon]. @param y label @param p probability
  //! @param epsilon clipping @return L(y, p)
  static double loss(double y, double p, double epsilon=1.0E-15);
  //! @brief Average loss of predictions. @param y labels @param p predicted probabilities (as many) @param epsilon clipping
  //! @return mean of L(y_i, p_i) @throws MathException if the sizes differ or are 0
  static double meanLoss(const std::vector<double> & y, const std::vector<double> & p, double epsilon=1.0E-15);

  //! @brief Clipping. @return eps
  double epsilon() const { return _epsilon; }
  //! @brief Set the clipping. @param epsilon eps (0 <= eps < 1/2) @throws MathException if it is outside [0, 1/2)
  void setEpsilon(double epsilon);

  protected:

  double _epsilon;   //!< p clipped to [eps, 1 - eps]
  };

  //! @brief The log-loss is the binary cross-entropy.
  using LogLoss = CrossEntropy;

  } // namespace MATH
} // namespace Datum

#endif
