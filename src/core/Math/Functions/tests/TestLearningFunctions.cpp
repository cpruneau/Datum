/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestLearningFunctions.cpp
//! @brief Test program of RadialBasisFunction, GaussianKernel, CrossEntropy (LogLoss), L1Penalty and L2Penalty (run by
//! ctest).
//
// Each analytical result (values, derivatives, gradients, antiderivatives, integrals, Fourier transforms) is compared
// with closed forms or with the numerical defaults of Function (finite differences, adaptive Simpson integration).
// Prints each failed check and exits with the number of failures (0: all passed).
//
#include <cmath>
#include <complex>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "CrossEntropy.hpp"
#include "GaussianKernel.hpp"
#include "Logistic.hpp"
#include "MathExceptions.hpp"
#include "Penalty.hpp"
#include "RadialBasisFunction.hpp"

using namespace Datum;
using namespace Datum::MATH;

namespace
{
int nChecks = 0, nFailures = 0;

void check(bool ok, const std::string & what, int line)
{
  nChecks++;
  if (ok) return;
  nFailures++;
  std::printf("FAILED (line %d): %s\n", line, what.c_str());
}

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance*std::max(1.0, std::fabs(b)); }

template <typename F> double slope(F f, double x, double h=1E-5) { return (f(x + h) - f(x - h))/(2.0*h); }

template <typename F> bool throwsMath(F f) { try { f(); } catch (const MathException &) { return true; } return false; }

//! Analytical gradient against central differences, at x.
bool gradientMatches(const Function & f, const std::vector<double> & x, double tolerance)
{
  VectorND g = f.gradientAt(x);
  for (unsigned int i=0; i<x.size(); i++)
    {
    std::vector<double> a = x, b = x;
    a[i] += 1E-6; b[i] -= 1E-6;
    if (!near(g[i], (f.evaluateAt(a) - f.evaluateAt(b))/2E-6, tolerance)) return false;
    }
  return true;
}

//! Integral of f(x) e^{-ikx} from a to b by Simpson's rule.
std::complex<double> numericalTransform(const Function & f, double k, double a, double b, int n=4000)
{
  std::complex<double> sum = 0;
  double h = (b - a)/n;
  for (int i=0; i<=n; i++)
    {
    double x = a + i*h, w = (i == 0 || i == n) ? 1 : (i%2 ? 4 : 2);
    sum += w*f.evaluateAt(x)*std::exp(std::complex<double>(0, -k*x));
    }
  return sum*h/3.0;
}

bool near(std::complex<double> a, std::complex<double> b, double tolerance) { return std::abs(a - b) <= tolerance*std::max(1.0, std::abs(b)); }
} // namespace

#define CHECK(condition) check((condition), #condition, __LINE__)

int main()
{
  const double pi = std::acos(-1.0);

  // ---- RadialBasisFunction
  {
    using RBF = RadialBasisFunction;
    RBF g;                                                                         // exp(-x^2)
    CHECK(g.rank() == 1 && g.kind() == RBF::kGaussian && near(g(1.0), std::exp(-1.0), 1E-15));
    CHECK(near(g.integralInRange(-INFINITY, INFINITY), std::sqrt(pi), 1E-15));
    for (RBF::Kind kind : { RBF::kGaussian, RBF::kMultiquadric, RBF::kInverseMultiquadric, RBF::kInverseQuadratic, RBF::kThinPlateSpline })
      {
      RBF f(kind, 0.7, 1.5);
      for (double x : { -2.0, 0.9, 1.5 + 1E-3, 3.2 })
        {
        CHECK(near(f.derivativeAt(x), slope([&](double t) { return f(t); }, x, 1E-6), 1E-6));
        CHECK(near(slope([&](double t) { return f.antiderivativeAt(t); }, x, 1E-6), f(x), 1E-6));
        if (kind != RBF::kThinPlateSpline || std::fabs(x - 1.5) > 0.1)
          CHECK(near(f.secondDerivativeAt(x), slope([&](double t) { return f.derivativeAt(t); }, x, 1E-5), 1E-5));
        }
      CHECK(near(f.integralInRange(-1.0, 4.0), f.Function::integralInRange(-1.0, 4.0), 1E-9));
      CHECK(near(f.antiderivativeAt(1.5), 0.0, 1E-15));                          // F(c) = 0
      }
    CHECK(near(RBF(RBF::kMultiquadric, 0.5, 0.0)(2.0), std::sqrt(2.0), 1E-15));
    CHECK(near(RBF(RBF::kInverseQuadratic, 2.0, 0.0).integralInRange(-INFINITY, INFINITY), pi/2.0, 1E-15));
    CHECK(throwsMath([] { RBF(RBF::kMultiquadric).integralInRange(0.0, INFINITY); }));
    CHECK(throwsMath([] { RBF(RBF::kGaussian, 0.0); }));

    RBF m(RBF::kMultiquadric, 0.5, {1.0, 2.0});                                   // rank 2
    CHECK(m.rank() == 2 && near(m.evaluateAt(4.0, 6.0), std::sqrt(1.0 + 0.25*25.0), 1E-15));
    CHECK(throwsMath([&] { m.evaluateAt(1.0); }));
    for (RBF::Kind kind : { RBF::kGaussian, RBF::kMultiquadric, RBF::kInverseMultiquadric, RBF::kInverseQuadratic, RBF::kThinPlateSpline })
      CHECK(gradientMatches(RBF(kind, 0.8, {0.5, -1.0, 2.0}), {1.3, 0.2, 1.1}, 1E-6));
    RBF g3(RBF::kGaussian, 1.3, {0.5, -1.0, 2.0});
    CHECK(near(g3.integralInRange({-INFINITY, -INFINITY, -INFINITY}, {INFINITY, INFINITY, INFINITY}), std::pow(std::sqrt(pi)/1.3, 3), 1E-14));
    RBF g2(RBF::kGaussian, 1.3, {0.5, -1.0});
    CHECK(near(g2.integralInRange({0.0, -2.0}, {1.0, 0.5}), g2.Function::integralInRange({0.0, -2.0}, {1.0, 0.5}), 1E-7));

    // Fourier transforms of the Gaussian: sqrt(pi)/eps exp(-k^2/(4 eps^2)) exp(-ikc) on the line, exact on a domain
    RBF gc(RBF::kGaussian, 1.3, 0.4);
    double k = 2.1;
    CHECK(gc.hasAnalyticalFourierTransform() && near(gc.fourierTransformAt(k),
          std::sqrt(pi)/1.3*std::exp(-k*k/(4*1.3*1.3))*std::exp(std::complex<double>(0, -k*0.4)), 1E-12));
    CHECK(near(gc.fourierTransformAt(k, -1.0, 2.0), numericalTransform(gc, k, -1.0, 2.0), 1E-10));
    CHECK(near(g2.fourierTransformAt(std::vector<double>{1.0, -0.5}), RBF(RBF::kGaussian, 1.3, 0.5).fourierTransformAt(1.0)*RBF(RBF::kGaussian, 1.3, -1.0).fourierTransformAt(-0.5), 1E-12));
    RBF iq(RBF::kInverseQuadratic, 1.0, 0.0);
    CHECK(!iq.hasAnalyticalFourierTransform() && throwsMath([&] { iq.fourierTransformAt(1.0); }));
    CHECK(near(iq.fourierTransformAt(1.0, -3.0, 3.0), numericalTransform(iq, 1.0, -3.0, 3.0), 1E-8));   // approximation
    std::unique_ptr<Function> copy(m.copyFunction());
    CHECK(copy && copy->rank() == 2 && near(copy->evaluateAt(4.0, 6.0), m.evaluateAt(4.0, 6.0), 1E-15));
  }

  // ---- GaussianKernel
  {
    GaussianKernel k(2, 0.5);
    CHECK(k.rank() == 4 && k.dimension() == 2 && near(k.gamma(), 2.0, 1E-15));
    CHECK(near(k.value({0.0, 0.0}, {0.5, 0.0}), std::exp(-0.5), 1E-15));
    CHECK(near(k.evaluateAt(std::vector<double>{0.0, 0.0, 0.5, 0.0}), std::exp(-0.5), 1E-15));
    CHECK(near(k.value({1.0, 2.0}, {1.0, 2.0}), 1.0, 1E-15));
    CHECK(gradientMatches(k, {0.3, -0.2, 0.1, 0.4}, 1E-6));
    CHECK(throwsMath([&] { k.value({1.0}, {1.0, 2.0}); }) && throwsMath([&] { k.setRank(3); }));
    GaussianKernel one(1, 0.8);
    CHECK(near(one.evaluateAt(1.0, 0.2), std::exp(-0.5), 1E-15));
    CHECK(near(one.integralInRange({0.0, -1.0}, {2.0, 1.5}), one.Function::integralInRange({0.0, -1.0}, {2.0, 1.5}), 1E-7));
    CHECK(near(k.integralInRange({0.0, 0.0, -0.5, 0.2}, {1.0, 0.5, 0.5, 0.9}), k.Function::integralInRange({0.0, 0.0, -0.5, 0.2}, {1.0, 0.5, 0.5, 0.9}), 1E-6));
    GaussianKernel density(1, 0.3, true);                                         // integral over x' = 1 for every x
    CHECK(near(density.integralInRange({0.0, -20.0}, {1.0, 20.0}), 1.0, 1E-12));
    CHECK(throwsMath([&] { density.integralInRange({0.0, -INFINITY}, {1.0, INFINITY}); }));
  }

  // ---- CrossEntropy (LogLoss)
  {
    LogLoss loss;
    CHECK(loss.rank() == 2 && near(loss.evaluateAt(1.0, 0.9), -std::log(0.9), 1E-15) && near(loss.evaluateAt(0.0, 0.9), -std::log(0.1), 1E-14));
    CHECK(near(loss.evaluateAt(1.0, 1.0), 0.0, 1E-14) && near(loss.evaluateAt(0.0, 0.0), 0.0, 1E-14));   // 1e-15: p is clipped
    CHECK(near(loss.evaluateAt(1.0, 0.0), -std::log(1E-15), 1E-12));             // certain and wrong: clipped
    CHECK(std::isinf(CrossEntropy(0.0).evaluateAt(1.0, 0.0)));
    CHECK(near(loss.evaluateAt(0.3, 0.6), -(0.3*std::log(0.6) + 0.7*std::log(0.4)), 1E-15));
    CHECK(gradientMatches(loss, {0.3, 0.6}, 1E-6) && gradientMatches(loss, {1.0, 0.05}, 1E-5));
    CHECK(near(CrossEntropy::meanLoss({1, 0, 1}, {0.9, 0.2, 0.6}), -(std::log(0.9) + std::log(0.8) + std::log(0.6))/3.0, 1E-15));
    CHECK(throwsMath([] { CrossEntropy::meanLoss({1, 0}, {0.5}); }) && throwsMath([] { CrossEntropy(0.5); }));
    CHECK(near(loss.integralInRange(0.0, 1.0, 0.1, 0.8), loss.Function::integralInRange(0.0, 1.0, 0.1, 0.8), 1E-7));
    CHECK(near(loss.integralInRange({0.0, 0.1}, {1.0, 0.8}), loss.integralInRange(0.0, 1.0, 0.1, 0.8), 1E-15));
    // with the logistic link p = sigma(t), dL/dt = p - y
    Sigmoid sigma;
    for (double t : { -2.0, 0.3, 1.7 })
      {
      double y = 1.0;
      double dLdt = slope([&](double u) { return loss.evaluateAt(y, sigma(u)); }, t, 1E-6);
      CHECK(near(dLdt, sigma(t) - y, 1E-7));
      }
  }

  // ---- L1Penalty and L2Penalty
  {
    L1Penalty l1(3, 0.5);
    CHECK(l1.rank() == 3 && near(l1.evaluateAt(1.0, -2.0, 0.0), 1.5, 1E-15));
    VectorND g1 = l1.gradientAt(1.0, -2.0, 0.0);
    CHECK(g1[0] == 0.5 && g1[1] == -0.5 && g1[2] == 0.0);
    std::vector<double> s = l1.proximal({1.0, -0.2, 0.0}, 1.0);
    CHECK(near(s[0], 0.5, 1E-15) && s[1] == 0.0 && s[2] == 0.0);
    CHECK(near(l1.integralInRange({-1.0, 0.0, -2.0}, {2.0, 1.0, 1.0}), l1.Function::integralInRange({-1.0, 0.0, -2.0}, {2.0, 1.0, 1.0}), 1E-6));
    L1Penalty a(1, 2.0);
    CHECK(near(a.integralInRange(-1.0, 2.0), 2.0*(0.5 + 2.0), 1E-15) && near(a.derivativeAt(-3.0), -2.0, 1E-15));
    CHECK(near(slope([&](double t) { return a.antiderivativeAt(t); }, -0.7), a(-0.7), 1E-8));
    CHECK(throwsMath([&] { a.integralInRange(0.0, INFINITY); }) && throwsMath([] { L1Penalty(2, -1.0); }));

    L2Penalty l2(2, 0.1);
    CHECK(near(l2.evaluateAt(1.0, -2.0), 0.5, 1E-15));
    VectorND g2 = l2.gradientAt(1.0, -2.0);
    CHECK(near(g2[0], 0.2, 1E-15) && near(g2[1], -0.4, 1E-15) && gradientMatches(l2, {0.3, -1.4}, 1E-7));
    std::vector<double> r = l2.proximal({1.0, -2.0}, 5.0);
    CHECK(near(r[0], 0.5, 1E-15) && near(r[1], -1.0, 1E-15));
    CHECK(near(l2.integralInRange({-1.0, 0.0}, {2.0, 1.5}), l2.Function::integralInRange({-1.0, 0.0}, {2.0, 1.5}), 1E-8));
    L2Penalty b(1, 3.0);
    CHECK(near(b.integralInRange(-1.0, 2.0), 3.0*3.0, 1E-15) && near(b.secondDerivativeAt(0.4), 6.0, 1E-15) && b.polynomialDegree() == 2);
    CHECK(near(b.fourierTransformAt(1.3, -1.0, 2.0), numericalTransform(b, 1.3, -1.0, 2.0), 1E-10));
    CHECK(l2.polynomialDegree() == -1);
  }

  std::printf("TestLearningFunctions: %d checks, %d failed\n", nChecks, nFailures);
  return nFailures;
}
