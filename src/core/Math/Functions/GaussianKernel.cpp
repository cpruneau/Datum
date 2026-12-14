/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file GaussianKernel.cpp
//! @brief Implementation of GaussianKernel.
#include <cmath>
#include "GaussianKernel.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  GaussianKernel::GaussianKernel(unsigned int dimension, double width, bool normalized)
  :
  Function(String("GaussianKernel"), String("Gaussian kernel"), String("GaussianKernel"), 2*std::max(dimension, 1u)),
  _width(1.0),
  _normalized(normalized)
  {
  if (dimension == 0) throw MathException("A Gaussian kernel needs points of dimension >= 1", __FUNCTION__);
  setWidth(width);
  }

  void GaussianKernel::setWidth(double width)
  {
  if (!(width > 0.0)) throw MathException("The width of a Gaussian kernel must be > 0", __FUNCTION__);
  _width = width;
  }

  void GaussianKernel::setDimension(unsigned int dimension)
  {
  if (dimension == 0) throw MathException("A Gaussian kernel needs points of dimension >= 1", __FUNCTION__);
  Function::setRank(2*dimension);
  }

  void GaussianKernel::setRank(unsigned int rank)
  {
  if (rank == 0 || rank%2) throw MathException("The rank of a Gaussian kernel is twice the dimension of its points", __FUNCTION__);
  Function::setRank(rank);
  }

  double GaussianKernel::normalization() const
  {
  if (!_normalized) return 1.0;
  return std::pow(2.0*std::acos(-1.0)*_width*_width, -0.5*dimension());
  }

  double GaussianKernel::evaluateAt(double x, double y) const
  {
  checkRank(2, __FUNCTION__);
  double d = x - y;
  return normalization()*std::exp(-0.5*d*d/(_width*_width));
  }

  double GaussianKernel::evaluateAt(const std::vector<double> & z) const
  {
  checkRank((unsigned int) z.size(), __FUNCTION__);
  unsigned int n = dimension();
  double r2 = 0.0;
  for (unsigned int i=0; i<n; i++) { double d = z[i] - z[n + i]; r2 += d*d; }
  return normalization()*std::exp(-0.5*r2/(_width*_width));
  }

  double GaussianKernel::value(const std::vector<double> & x, const std::vector<double> & y) const
  {
  if (x.size() != dimension() || y.size() != dimension())
    throw MathException("The points of a Gaussian kernel must have the dimension of the kernel", __FUNCTION__);
  std::vector<double> z(x);
  z.insert(z.end(), y.begin(), y.end());
  return evaluateAt(z);
  }

  VectorND GaussianKernel::gradientAt(const std::vector<double> & z) const
  {
  double k = evaluateAt(z);        // checks the rank
  unsigned int n = dimension();
  VectorND gradient(2*n, 0.0);
  for (unsigned int i=0; i<n; i++)
    {
    double g = -(z[i] - z[n + i])/(_width*_width)*k;
    gradient[i] = g;
    gradient[n + i] = -g;
    }
  return gradient;
  }

  double GaussianKernel::integralInRange(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  for (unsigned int i=0; i<low.size(); i++)
    if (!std::isfinite(low[i]) || !std::isfinite(high[i]))
      throw MathException("The integral of a Gaussian kernel needs finite bounds (it diverges along x = x')", __FUNCTION__);
  // with g(z) = exp(-z^2/(2 s^2)), G2(z) = s sqrt(pi/2) z erf(z/(s sqrt 2)) + s^2 g(z) is a second antiderivative, and the
  // integral over x in [a, b] and y in [c, d] of g(x - y) is G2(b - c) - G2(a - c) - G2(b - d) + G2(a - d)
  double s = _width, root = s*std::sqrt(0.5*std::acos(-1.0));
  auto G2 = [&](double z) { return root*z*std::erf(z/(s*std::sqrt(2.0))) + s*s*std::exp(-0.5*z*z/(s*s)); };
  unsigned int n = dimension();
  double product = normalization();
  for (unsigned int i=0; i<n; i++)
    {
    double a = low[i], b = high[i], c = low[n + i], d = high[n + i];
    product *= G2(b - c) - G2(a - c) - G2(b - d) + G2(a - d);
    }
  return product;
  }

  } // namespace MATH
} // namespace Datum
