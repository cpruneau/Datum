/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file GaussianKernel.hpp
//! @brief The Gaussian kernel k(x, x') = exp(-|x - x'|^2/(2 sigma^2)), as a Function of the two points.
#ifndef DATUM_MATH_GaussianKernel
#define DATUM_MATH_GaussianKernel
#include <vector>
#include "Function.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Gaussian kernel k(x, x') = exp(-|x - x'|^2/(2 sigma^2)) of two points x and x' of dimension d: a function of
  //! rank 2d, whose arguments are the d coordinates of x followed by the d coordinates of x'. It is the kernel of the
  //! kernel methods (support vector machines, Gaussian processes, kernel ridge regression), also called the squared
  //! exponential kernel, or the RBF kernel with gamma = 1/(2 sigma^2).
  //!
  //! Normalized (normalized = true), it is divided by (2 pi sigma^2)^(d/2): the kernel of a kernel density estimate,
  //! whose integral over x' is 1 for every x. The width sigma and the normalization are set at construction (or with the
  //! setters): they are not fit parameters.
  //!
  //! Analytical: the gradient (-(x - x')/sigma^2 k with respect to x, the opposite with respect to x'), and the integral
  //! over a box, a product over the dimensions of the double integral of exp(-(x - y)^2/(2 sigma^2)), in error functions.
  //! value(x, y) evaluates the kernel of two points directly.
  //!
  //! @code
  //!   Datum::MATH::GaussianKernel k(2, 0.5);                       // two points of the plane, sigma = 0.5
  //!   double v = k.value({0.0, 0.0}, {0.5, 0.0});                 // exp(-1/2)
  //!   double w = k.evaluateAt(std::vector<double>{0.0, 0.0, 0.5, 0.0});   // the same, as a function of rank 4
  //! @endcode
  //!
  class GaussianKernel : public Function
  {
  public:

  //! @brief Gaussian kernel of points of dimension d. @param dimension d (>= 1) @param width sigma (> 0)
  //! @param normalized divided by (2 pi sigma^2)^(d/2) @throws MathException if d is 0 or sigma is not positive
  GaussianKernel(unsigned int dimension=1, double width=1.0, bool normalized=false);
  //! @brief Copy constructor. @param source function to copy
  GaussianKernel(const GaussianKernel & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  GaussianKernel & operator=(const GaussianKernel & rhs) = default;
  //! @brief Destructor.
  virtual ~GaussianKernel() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new GaussianKernel(*this); }

  //! @brief Kernel of two points of dimension 1 (rank 2). @param x x @param y x' @return k(x, x')
  //! @throws MathException if the dimension is not 1
  double evaluateAt(double x, double y) const override;
  //! @brief Kernel at (x, x'). @param z the d coordinates of x, then the d coordinates of x' @return k(x, x')
  //! @throws MathException if the size differs from the rank 2d
  double evaluateAt(const std::vector<double> & z) const override;
  using Function::evaluateAt;
  //! @brief Kernel of two points. @param x first point @param y second point (d coordinates each) @return k(x, y)
  //! @throws MathException if a size differs from the dimension
  double value(const std::vector<double> & x, const std::vector<double> & y) const;

  //! @brief Analytical gradient: -(x - x')/sigma^2 k for the coordinates of x, (x - x')/sigma^2 k for those of x'.
  //! @param z the 2d coordinates @return gradient
  VectorND gradientAt(const std::vector<double> & z) const override;
  using Function::gradientAt;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //!
  //! @brief Analytical integral over a box: the product over the dimensions of the integral of exp(-(x - y)^2/(2 sigma^2))
  //! over [low_i, high_i] for x and [low_{d+i}, high_{d+i}] for y. @param low lower bounds @param high upper bounds
  //! @return integral @throws MathException if the sizes differ from the rank or a bound is not finite
  //!
  double integralInRange(const std::vector<double> & low, const std::vector<double> & high) const override;
  using Function::integralInRange;

  //! @brief Dimension of the points. @return d
  unsigned int dimension() const { return rank()/2; }
  //! @brief Width. @return sigma
  double width() const { return _width; }
  //! @brief The parameter gamma = 1/(2 sigma^2) of the RBF kernel exp(-gamma |x - x'|^2). @return gamma
  double gamma() const { return 0.5/(_width*_width); }
  //! @brief Whether the kernel is normalized. @return true if divided by (2 pi sigma^2)^(d/2)
  bool isNormalized() const { return _normalized; }
  //! @brief Set the width. @param width sigma (> 0) @throws MathException if it is not positive
  void setWidth(double width);
  //! @brief Set the normalization. @param normalized divided by (2 pi sigma^2)^(d/2)
  void setNormalized(bool normalized) { _normalized = normalized; }
  //! @brief Set the dimension of the points (the rank becomes 2d). @param dimension d (>= 1)
  void setDimension(unsigned int dimension);
  //! @brief Set the rank. @param rank 2d (even, >= 2) @throws MathException if the rank is odd or 0
  void setRank(unsigned int rank) override;

  protected:

  //! @brief Factor of the exponential: 1, or (2 pi sigma^2)^(-d/2). @return factor
  double normalization() const;

  double _width;       //!< sigma
  bool _normalized;    //!< divided by (2 pi sigma^2)^(d/2)
  };

  } // namespace MATH
} // namespace Datum

#endif
