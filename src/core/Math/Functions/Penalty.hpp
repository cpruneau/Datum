/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Penalty.hpp
//! @brief The L1 (lasso) and L2 (ridge) penalties lambda sum |beta_j| and lambda sum beta_j^2, as Functions of the
//! coefficients beta.
#ifndef DATUM_MATH_Penalty
#define DATUM_MATH_Penalty
#include <vector>
#include "Function.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief L1 penalty (lasso) P(beta) = lambda sum_j |beta_j|: a function of the n coefficients beta_1 ... beta_n (rank n),
  //! added to the loss of a regression to drive coefficients to exactly 0.
  //!
  //! Analytical: the (sub)gradient lambda sign(beta_j) (0 where beta_j = 0), for rank 1 the derivatives and the
  //! antiderivative lambda x|x|/2, and the integral over a box. proximal() gives the proximal operator, the soft
  //! thresholding sign(b) max(|b| - t lambda, 0), the step of proximal gradient methods (ISTA).
  //! lambda is set at construction (or with setLambda()): it is not a fit parameter.
  //!
  //! @code
  //!   Datum::MATH::L1Penalty p(3, 0.5);                                   // 0.5 (|b1| + |b2| + |b3|)
  //!   double v = p.evaluateAt(1.0, -2.0, 0.0);                           // 1.5
  //!   std::vector<double> s = p.proximal({1.0, -0.2, 0.0}, 1.0);         // {0.5, 0, 0}
  //! @endcode
  //!
  class L1Penalty : public Function
  {
  public:

  //! @brief L1 penalty of n coefficients. @param n number of coefficients (the rank, >= 1) @param lambda strength (>= 0)
  //! @throws MathException if n is 0 or lambda is negative
  L1Penalty(unsigned int n=1, double lambda=1.0);
  //! @brief Copy constructor. @param source function to copy
  L1Penalty(const L1Penalty & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  L1Penalty & operator=(const L1Penalty & rhs) = default;
  //! @brief Destructor.
  virtual ~L1Penalty() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new L1Penalty(*this); }

  //! @brief Penalty of one coefficient (rank 1). @param beta coefficient @return lambda |beta|
  double evaluateAt(double beta) const override;
  //! @brief Penalty of the coefficients. @param beta rank() coefficients @return lambda sum |beta_j|
  double evaluateAt(const std::vector<double> & beta) const override;
  using Function::evaluateAt;

  //! @brief Derivative (rank 1): lambda sign(beta), 0 at beta = 0 (a subgradient). @param beta coefficient @return derivative
  double derivativeAt(double beta) const override;
  //! @brief Second derivative (rank 1): 0 (except at 0, where it is not defined). @param beta coefficient @return 0
  double secondDerivativeAt(double beta) const;
  //! @brief Gradient: lambda sign(beta_j), 0 where beta_j = 0 (a subgradient). @param beta coefficients @return gradient
  VectorND gradientAt(const std::vector<double> & beta) const override;
  using Function::gradientAt;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //! @brief Antiderivative (rank 1), lambda beta |beta|/2. @param beta coefficient @return F(beta)
  double antiderivativeAt(double beta) const;
  //! @brief Analytical integral (rank 1). @param low lower bound @param high upper bound @return integral
  //! @throws MathException if a bound is not finite
  double integralInRange(double low, double high) const override;
  //! @brief Analytical integral over a box. @param low lower bounds @param high upper bounds @return integral
  //! @throws MathException if the sizes differ from the rank or a bound is not finite
  double integralInRange(const std::vector<double> & low, const std::vector<double> & high) const override;
  using Function::integralInRange;

  //! @brief Proximal operator of t P: the soft thresholding of each coefficient. @param beta coefficients (rank())
  //! @param step t (>= 0) @return sign(beta_j) max(|beta_j| - t lambda, 0)
  std::vector<double> proximal(const std::vector<double> & beta, double step) const;

  //! @brief Strength. @return lambda
  double lambda() const { return _lambda; }
  //! @brief Set the strength. @param lambda lambda (>= 0) @throws MathException if it is negative
  void setLambda(double lambda);

  protected:

  double _lambda;   //!< strength
  };

  //!
  //! @brief L2 penalty (ridge, Tikhonov) P(beta) = lambda sum_j beta_j^2: a function of the n coefficients beta_1 ...
  //! beta_n (rank n), added to the loss of a regression to shrink the coefficients.
  //!
  //! Analytical: the gradient 2 lambda beta, for rank 1 the derivatives and the antiderivative lambda x^3/3, the integral
  //! over a box, and (rank 1, a polynomial of degree 2) the Fourier transform on a domain. proximal() gives the proximal
  //! operator, the shrinkage b/(1 + 2 t lambda). lambda is set at construction (or with setLambda()): it is not a fit
  //! parameter.
  //!
  //! @code
  //!   Datum::MATH::L2Penalty p(2, 0.1);                                   // 0.1 (b1^2 + b2^2)
  //!   double v = p.evaluateAt(1.0, -2.0);                                // 0.5
  //!   Datum::VectorND g = p.gradientAt(1.0, -2.0);                       // (0.2, -0.4)
  //! @endcode
  //!
  class L2Penalty : public Function
  {
  public:

  //! @brief L2 penalty of n coefficients. @param n number of coefficients (the rank, >= 1) @param lambda strength (>= 0)
  //! @throws MathException if n is 0 or lambda is negative
  L2Penalty(unsigned int n=1, double lambda=1.0);
  //! @brief Copy constructor. @param source function to copy
  L2Penalty(const L2Penalty & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  L2Penalty & operator=(const L2Penalty & rhs) = default;
  //! @brief Destructor.
  virtual ~L2Penalty() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new L2Penalty(*this); }

  //! @brief Penalty of one coefficient (rank 1). @param beta coefficient @return lambda beta^2
  double evaluateAt(double beta) const override;
  //! @brief Penalty of the coefficients. @param beta rank() coefficients @return lambda sum beta_j^2
  double evaluateAt(const std::vector<double> & beta) const override;
  using Function::evaluateAt;

  //! @brief Derivative (rank 1). @param beta coefficient @return 2 lambda beta
  double derivativeAt(double beta) const override;
  //! @brief Second derivative (rank 1). @param beta coefficient @return 2 lambda
  double secondDerivativeAt(double beta) const;
  //! @brief Gradient. @param beta coefficients @return 2 lambda beta
  VectorND gradientAt(const std::vector<double> & beta) const override;
  using Function::gradientAt;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //! @brief Antiderivative (rank 1), lambda beta^3/3. @param beta coefficient @return F(beta)
  double antiderivativeAt(double beta) const;
  //! @brief Analytical integral (rank 1). @param low lower bound @param high upper bound @return integral
  //! @throws MathException if a bound is not finite
  double integralInRange(double low, double high) const override;
  //! @brief Analytical integral over a box. @param low lower bounds @param high upper bounds @return integral
  //! @throws MathException if the sizes differ from the rank or a bound is not finite
  double integralInRange(const std::vector<double> & low, const std::vector<double> & high) const override;
  using Function::integralInRange;
  //! @brief Degree as a polynomial: 2 for rank 1 (exact Fourier transforms on a domain), -1 otherwise. @return degree
  int polynomialDegree() const override { return rank() == 1 ? 2 : -1; }

  //! @brief Proximal operator of t P: the shrinkage of each coefficient. @param beta coefficients (rank())
  //! @param step t (>= 0) @return beta_j/(1 + 2 t lambda)
  std::vector<double> proximal(const std::vector<double> & beta, double step) const;

  //! @brief Strength. @return lambda
  double lambda() const { return _lambda; }
  //! @brief Set the strength. @param lambda lambda (>= 0) @throws MathException if it is negative
  void setLambda(double lambda);

  protected:

  double _lambda;   //!< strength
  };

  } // namespace MATH
} // namespace Datum

#endif
