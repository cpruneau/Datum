/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file RadialBasisFunction.cpp
//! @brief Implementation of RadialBasisFunction.
#include <cmath>
#include "RadialBasisFunction.hpp"
#include "FourierTools.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  namespace
  {
  const double kSqrtPi = std::sqrt(std::acos(-1.0));
  }

  RadialBasisFunction::RadialBasisFunction(Kind kind, double shape, double center)
  :
  RadialBasisFunction(kind, shape, std::vector<double>{center})
  { }

  RadialBasisFunction::RadialBasisFunction(Kind kind, double shape, const std::vector<double> & center)
  :
  Function(String("RBF"), String("Radial basis function"), String("RadialBasisFunction"), center.empty() ? 1u : (unsigned int) center.size()),
  _kind(kind),
  _shape(1.0),
  _center(center)
  {
  if (center.empty()) throw MathException("A radial basis function needs a center of at least one coordinate", __FUNCTION__);
  setShape(shape);
  }

  void RadialBasisFunction::setShape(double shape)
  {
  if (!(shape > 0.0)) throw MathException("The shape of a radial basis function must be > 0", __FUNCTION__);
  _shape = shape;
  }

  void RadialBasisFunction::setCenter(const std::vector<double> & center)
  {
  if (center.empty()) throw MathException("A radial basis function needs a center of at least one coordinate", __FUNCTION__);
  Function::setRank((unsigned int) center.size());
  _center = center;
  }

  void RadialBasisFunction::setRank(unsigned int rank)
  {
  Function::setRank(rank);
  _center.resize(rank, 0.0);
  }

  const char * RadialBasisFunction::kindName(Kind kind)
  {
  switch (kind)
    {
    case kGaussian:            return "Gaussian";
    case kMultiquadric:        return "Multiquadric";
    case kInverseMultiquadric: return "InverseMultiquadric";
    case kInverseQuadratic:    return "InverseQuadratic";
    case kThinPlateSpline:     return "ThinPlateSpline";
    }
  return "Gaussian";
  }

  double RadialBasisFunction::profile(Kind kind, double t)
  {
  switch (kind)
    {
    case kGaussian:            return std::exp(-t*t);
    case kMultiquadric:        return std::sqrt(1.0 + t*t);
    case kInverseMultiquadric: return 1.0/std::sqrt(1.0 + t*t);
    case kInverseQuadratic:    return 1.0/(1.0 + t*t);
    case kThinPlateSpline:     return t == 0.0 ? 0.0 : t*t*std::log(std::fabs(t));
    }
  return 0.0;
  }

  double RadialBasisFunction::profileDerivative(Kind kind, double t)
  {
  switch (kind)
    {
    case kGaussian:            return -2.0*t*std::exp(-t*t);
    case kMultiquadric:        return t/std::sqrt(1.0 + t*t);
    case kInverseMultiquadric: return -t/std::pow(1.0 + t*t, 1.5);
    case kInverseQuadratic:    { double d = 1.0 + t*t; return -2.0*t/(d*d); }
    case kThinPlateSpline:     return t == 0.0 ? 0.0 : t*(2.0*std::log(std::fabs(t)) + 1.0);
    }
  return 0.0;
  }

  double RadialBasisFunction::profileSecondDerivative(Kind kind, double t)
  {
  double u = 1.0 + t*t;
  switch (kind)
    {
    case kGaussian:            return (4.0*t*t - 2.0)*std::exp(-t*t);
    case kMultiquadric:        return 1.0/std::pow(u, 1.5);
    case kInverseMultiquadric: return (2.0*t*t - 1.0)/std::pow(u, 2.5);
    case kInverseQuadratic:    return (6.0*t*t - 2.0)/(u*u*u);
    case kThinPlateSpline:     return 2.0*std::log(std::fabs(t)) + 3.0;      // -infinity at t = 0
    }
  return 0.0;
  }

  double RadialBasisFunction::distance(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  double r2 = 0.0;
  for (unsigned int i=0; i<x.size(); i++) { double d = x[i] - _center[i]; r2 += d*d; }
  return std::sqrt(r2);
  }

  double RadialBasisFunction::evaluateAt(double x) const
  {
  checkRank(1, __FUNCTION__);
  return profile(_kind, _shape*std::fabs(x - _center[0]));
  }

  double RadialBasisFunction::evaluateAt(const std::vector<double> & x) const
  {
  return profile(_kind, _shape*distance(x));
  }

  double RadialBasisFunction::derivativeAt(double x) const
  {
  checkRank(1, __FUNCTION__);
  // phi is even in t: f'(x) = eps phi'(eps (x - c)) with phi' odd
  double t = _shape*(x - _center[0]);
  return _shape*(t < 0.0 ? -profileDerivative(_kind, -t) : profileDerivative(_kind, t));
  }

  double RadialBasisFunction::secondDerivativeAt(double x) const
  {
  checkRank(1, __FUNCTION__);
  return _shape*_shape*profileSecondDerivative(_kind, _shape*std::fabs(x - _center[0]));
  }

  VectorND RadialBasisFunction::gradientAt(const std::vector<double> & x) const
  {
  double r = distance(x);
  VectorND gradient((unsigned int) x.size(), 0.0);
  if (r == 0.0) return gradient;              // the center is an extremum (a minimum of the thin-plate spline)
  double factor = _shape*profileDerivative(_kind, _shape*r)/r;
  for (unsigned int i=0; i<x.size(); i++) gradient[i] = factor*(x[i] - _center[i]);
  return gradient;
  }

  double RadialBasisFunction::antiderivativeAt(double x) const
  {
  checkRank(1, __FUNCTION__);
  double t = _shape*(x - _center[0]), F = 0.0;
  switch (_kind)
    {
    case kGaussian:            F = 0.5*kSqrtPi*std::erf(t); break;
    case kMultiquadric:        F = std::isinf(t) ? t : 0.5*(t*std::sqrt(1.0 + t*t) + std::asinh(t)); break;
    case kInverseMultiquadric: F = std::asinh(t); break;
    case kInverseQuadratic:    F = std::atan(t); break;
    case kThinPlateSpline:     F = (t == 0.0) ? 0.0 : t*t*t*(std::log(std::fabs(t))/3.0 - 1.0/9.0); break;
    }
  return F/_shape;
  }

  double RadialBasisFunction::integralInRange(double low, double high) const
  {
  checkRank(1, __FUNCTION__);
  if (low == high) return 0.0;
  if (low > high) return -integralInRange(high, low);
  double result = antiderivativeAt(high) - antiderivativeAt(low);
  if (!std::isfinite(result)) throw MathException("Integral of the radial basis function diverges over the range", __FUNCTION__);
  return result;
  }

  double RadialBasisFunction::integralInRange(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  if (rank() == 1) return integralInRange(low[0], high[0]);
  if (_kind != kGaussian) return Function::integralInRange(low, high);
  // exp(-eps^2 |x - c|^2) = product over the axes of exp(-eps^2 (x_i - c_i)^2)
  double product = 1.0;
  for (unsigned int i=0; i<low.size(); i++)
    product *= 0.5*kSqrtPi/_shape*(std::erf(_shape*(high[i] - _center[i])) - std::erf(_shape*(low[i] - _center[i])));
  return product;
  }

  std::complex<double> RadialBasisFunction::lineTransformND(const std::vector<double> & k) const
  {
  if (_kind != kGaussian)
    throw MathException(String("No Fourier transform in closed form for the ") + kindName(_kind) + " radial basis function: give a domain", __FUNCTION__);
  // exp(-eps^2 (x - c)^2) is a Gaussian of width sigma = 1/(eps sqrt 2), on each axis
  double sigma = 1.0/(_shape*std::sqrt(2.0));
  std::complex<double> result(1.0, 0.0);
  for (unsigned int i=0; i<k.size(); i++) result *= FourierTools::gaussianLine(k[i], _center[i], sigma);
  return result;
  }

  std::complex<double> RadialBasisFunction::domainTransform(double k, double low, double high) const
  {
  if (_kind != kGaussian || rank() != 1) return Function::domainTransform(k, low, high);
  return FourierTools::gaussianDomain(k, _center[0], 1.0/(_shape*std::sqrt(2.0)), low, high);
  }

  } // namespace MATH
} // namespace Datum
