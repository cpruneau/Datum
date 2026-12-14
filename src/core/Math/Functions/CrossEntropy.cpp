/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file CrossEntropy.cpp
//! @brief Implementation of CrossEntropy (LogLoss).
#include <algorithm>
#include <cmath>
#include "CrossEntropy.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  CrossEntropy::CrossEntropy(double epsilon)
  :
  Function(String("CrossEntropy"), String("Binary cross-entropy"), String("CrossEntropy"), 2),
  _epsilon(1.0E-15)
  {
  setEpsilon(epsilon);
  }

  void CrossEntropy::setEpsilon(double epsilon)
  {
  if (!(epsilon >= 0.0 && epsilon < 0.5)) throw MathException("The clipping of the cross-entropy must be in [0, 1/2)", __FUNCTION__);
  _epsilon = epsilon;
  }

  double CrossEntropy::loss(double y, double p, double epsilon)
  {
  p = std::min(std::max(p, epsilon), 1.0 - epsilon);
  // y ln p and (1 - y) ln(1 - p) are 0 when their factor is 0, even where the logarithm is infinite
  double a = (y == 0.0) ? 0.0 : y*std::log(p);
  double b = (y == 1.0) ? 0.0 : (1.0 - y)*std::log1p(-p);
  return -(a + b);
  }

  double CrossEntropy::meanLoss(const std::vector<double> & y, const std::vector<double> & p, double epsilon)
  {
  if (y.empty() || y.size() != p.size()) throw MathException("The labels and the predictions must be as many, and not none", __FUNCTION__);
  double sum = 0.0;
  for (std::size_t i=0; i<y.size(); i++) sum += loss(y[i], p[i], epsilon);
  return sum/double(y.size());
  }

  double CrossEntropy::evaluateAt(double y, double p) const
  {
  checkRank(2, __FUNCTION__);
  return loss(y, p, _epsilon);
  }

  double CrossEntropy::evaluateAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  return loss(x[0], x[1], _epsilon);
  }

  VectorND CrossEntropy::gradientAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  double y = x[0], p = std::min(std::max(x[1], _epsilon), 1.0 - _epsilon);
  VectorND gradient(2, 0.0);
  gradient[0] = std::log1p(-p) - std::log(p);
  bool clipped = x[1] < _epsilon || x[1] > 1.0 - _epsilon;
  gradient[1] = clipped ? 0.0 : (p - y)/(p*(1.0 - p));
  return gradient;
  }

  double CrossEntropy::integralInRange(double yLow, double yHigh, double pLow, double pHigh) const
  {
  checkRank(2, __FUNCTION__);
  if (yLow == yHigh || pLow == pHigh) return 0.0;
  if (pLow > pHigh) return -integralInRange(yLow, yHigh, pHigh, pLow);
  if (yLow > yHigh) return -integralInRange(yHigh, yLow, pLow, pHigh);
  if (pLow < _epsilon || pHigh > 1.0 - _epsilon) return Function::integralInRange(yLow, yHigh, pLow, pHigh);
  // integral over y of -[y ln p + (1 - y) ln(1 - p)] = -[Y1 ln p + (dy - Y1) ln(1 - p)], Y1 = (yHigh^2 - yLow^2)/2;
  // then the integrals over p of ln p (p ln p - p) and of ln(1 - p) (-(1 - p) ln(1 - p) - p)
  double dy = yHigh - yLow, y1 = 0.5*(yHigh*yHigh - yLow*yLow);
  auto lnP  = [](double p) { return p == 0.0 ? 0.0 : p*std::log(p) - p; };
  auto lnQ  = [](double p) { double q = 1.0 - p; return (q == 0.0 ? 0.0 : -q*std::log(q)) - p; };
  return -(y1*(lnP(pHigh) - lnP(pLow)) + (dy - y1)*(lnQ(pHigh) - lnQ(pLow)));
  }

  double CrossEntropy::integralInRange(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  return integralInRange(low[0], high[0], low[1], high[1]);
  }

  } // namespace MATH
} // namespace Datum
