/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestElementaryFunctions.cpp
//! @brief Test program of Logistic (Sigmoid), PowerLaw and Tsallis (run by ctest).
//
// Each analytical result (derivatives, antiderivatives, integrals, expectation values, inverse) is compared with the
// numerical defaults of Function (finite differences, adaptive Simpson integration) or with closed forms; the
// parameterized functions are also created by name, written to and read from a binary stream, and fitted. Prints each
// failed check and exits with the number of failures (0: all passed).
//
#include <cmath>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include "BinaryIO.hpp"
#include "DataPointsVector.hpp"
#include "Fitter.hpp"
#include "FunctionRegistry.hpp"
#include "Logistic.hpp"
#include "MathExceptions.hpp"
#include "PowerLaw.hpp"
#include "Tsallis.hpp"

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

//! Central difference of a callable at x (step h).
template <typename F> double slope(F f, double x, double h=1E-5) { return (f(x + h) - f(x - h))/(2.0*h); }

//! True if the call throws a MathException.
template <typename F> bool throwsMath(F f) { try { f(); } catch (const MathException &) { return true; } return false; }

//! Points y = f(x) at n points of [low, high], each with an uncertainty relative to y.
DataPointsVector pointsOf(const ParameterizedFunction & f, double low, double high, int n, double relative)
{
  DataPointsVector points;
  for (int k=0; k<n; k++)
    {
    double x = low + (high - low)*k/(n - 1), y = f.evaluateAt(x);
    points.addPoint(DataPoint2D(float(x), float(y), float(relative*y)));
    }
  return points;
}

//! The function written to a binary stream and read back.
std::unique_ptr<ParameterizedFunction> roundTrip(const ParameterizedFunction & f)
{
  std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
  writeBinaryObject(stream, f);
  stream.seekg(0);
  return std::unique_ptr<ParameterizedFunction>(ParameterizedFunction::readBinary(stream));
}
} // namespace

#define CHECK(condition) check((condition), #condition, __LINE__)

int main()
{
  // ---- Logistic (Sigmoid)
  {
    Sigmoid s;
    CHECK(near(s(0.0), 0.5, 1E-15) && near(s(1.0), 1.0/(1.0 + std::exp(-1.0)), 1E-15));
    CHECK(s(800.0) == 1.0 && s(-800.0) == 0.0 && std::isfinite(s.derivativeAt(-800.0)));   // no overflow
    CHECK(near(s(2.0) + s(-2.0), 1.0, 1E-15));                                                // symmetry
    CHECK(s.rank() == 1 && s.hasAnalyticalDerivative());

    Logistic f(100.0, 2.0, 5.0);
    CHECK(near(f(5.0), 50.0, 1E-14) && near(f.derivativeAt(5.0), 50.0, 1E-14));               // L k/4 at the midpoint
    CHECK(near(f.evaluateAt(std::vector<double>{6.0}), f(6.0), 1E-15));
    CHECK(throwsMath([&] { f.evaluateAt(1.0, 2.0); }));
    for (double x : { -3.0, 4.2, 5.0, 6.1, 12.0 })
      {
      CHECK(near(f.derivativeAt(x), slope([&](double t) { return f(t); }, x), 1E-7));
      CHECK(near(f.secondDerivativeAt(x), slope([&](double t) { return f.derivativeAt(t); }, x), 1E-6));
      CHECK(near(slope([&](double t) { return f.antiderivativeAt(t); }, x), f(x), 1E-7));
      }
    CHECK(near(f.secondDerivativeAt(5.0), 0.0, 1E-12));                                        // inflection point
    CHECK(near(f.integralInRange(0.0, 10.0), 500.0, 1E-12));                                   // symmetric about x0
    CHECK(near(f.integralInRange(1.0, 7.5), f.Function::integralInRange(1.0, 7.5), 1E-9));
    CHECK(near(f.integralInRange(7.5, 1.0), -f.integralInRange(1.0, 7.5), 1E-15));
    CHECK(near(f.integralInRange(1000.0, 1001.0), 100.0, 1E-12));                              // no cancellation
    CHECK(near(f.integralInRange(-INFINITY, 5.0), 100.0/2.0*std::log(2.0), 1E-14));            // (L/k) ln 2
    CHECK(throwsMath([&] { f.integralInRange(0.0, INFINITY); }));                               // diverges
    CHECK(near(f.inverseAt(75.0), 5.0 + std::log(3.0)/2.0, 1E-14) && near(f(f.inverseAt(12.5)), 12.5, 1E-12));
    CHECK(throwsMath([&] { f.inverseAt(100.0); }) && throwsMath([&] { f.inverseAt(-1.0); }));
    CHECK(near(f.expectationValue(0.0, 10.0), f.Function::expectationValue(0.0, 10.0), 1E-12));

    Logistic falling(4.0, -1.5, 0.0);                                                         // k < 0: falls
    CHECK(near(falling(-100.0), 4.0, 1E-15) && near(falling.integralInRange(0.0, INFINITY), 4.0/1.5*std::log(2.0), 1E-14));
    CHECK(throwsMath([&] { falling.integralInRange(-INFINITY, 0.0); }));
    Logistic flat(3.0, 0.0, 1.0);                                                             // k = 0: L/2
    CHECK(near(flat(7.0), 1.5, 1E-15) && near(flat.integralInRange(0.0, 2.0), 3.0, 1E-15) && flat.derivativeAt(2.0) == 0.0);
    std::unique_ptr<Function> copy(f.copyFunction());
    CHECK(copy && near(copy->evaluateAt(6.0), f(6.0), 1E-15));
  }

  // ---- PowerLaw
  {
    PowerLaw f(2.0, -3.0);
    CHECK(f.nParameters() == 2 && near(f(2.0), 0.25, 1E-15) && f.parameter(1).name() == String("exponent"));
    for (double x : { 0.5, 1.0, 3.7 })
      {
      CHECK(near(f.derivativeAt(x), slope([&](double t) { return f(t); }, x, 1E-6), 1E-6));
      CHECK(near(f.secondDerivativeAt(x), slope([&](double t) { return f.derivativeAt(t); }, x, 1E-6), 1E-6));
      CHECK(near(slope([&](double t) { return f.antiderivativeAt(t); }, x, 1E-6), f(x), 1E-6));
      }
    std::unique_ptr<Function> d(f.derivativeFunction());
    CHECK(d && near(d->evaluateAt(1.7), f.derivativeAt(1.7), 1E-14));
    CHECK(near(f.integralInRange(1.0, INFINITY), 1.0, 1E-15));
    CHECK(near(f.integralInRange(0.5, 4.0), f.Function::integralInRange(0.5, 4.0), 1E-9));
    CHECK(near(f.expectationValue(1.0, INFINITY), 2.0, 1E-15));
    CHECK(near(f.expectationValue(0.5, 4.0, 2), f.Function::expectationValue(0.5, 4.0, 2), 1E-8));
    CHECK(throwsMath([&] { f.integralInRange(0.0, 1.0); }));                                   // x^-3 at 0
    CHECK(throwsMath([&] { f.expectationValue(1.0, INFINITY, 2); }));                          // integral of x^-1
    PowerLaw inverse(3.0, -1.0);
    CHECK(near(inverse.integralInRange(1.0, std::exp(2.0)), 6.0, 1E-14) && near(inverse.integralInRange(-4.0, -1.0), -3.0*std::log(4.0), 1E-14));
    CHECK(near(inverse.antiderivativeAt(std::exp(1.0)), 3.0, 1E-14) && throwsMath([&] { inverse.antiderivativeAt(-1.0); }));
    PowerLaw root(1.0, 0.5);
    CHECK(near(root.integralInRange(0.0, 4.0), 16.0/3.0, 1E-14) && throwsMath([&] { root.integralInRange(-1.0, 1.0); }));
    PowerLaw cube(1.0, 3.0);                                                                    // integer power: x < 0 too
    CHECK(near(cube.integralInRange(-2.0, 1.0), (1.0 - 16.0)/4.0, 1E-14));
  }

  // ---- Tsallis
  {
    double A = 1000.0, T = 0.15, n = 7.0;
    Tsallis f(A, T, n);
    CHECK(f.nParameters() == 3 && near(f(0.0), A, 1E-15) && near(f.q(), 1.0 + 1.0/7.0, 1E-15));
    CHECK(near(f(1.0), A*std::pow(1.0 + 1.0/(n*T), -n), 1E-14));
    CHECK(near(f.derivativeAt(0.0), -A/T, 1E-14));                                             // inverse slope T at 0
    for (double x : { 0.0, 0.4, 2.5 })
      {
      CHECK(near(f.derivativeAt(x), slope([&](double t) { return f(t); }, x, 1E-6), 1E-6));
      CHECK(near(f.secondDerivativeAt(x), slope([&](double t) { return f.derivativeAt(t); }, x, 1E-6), 1E-6));
      CHECK(near(slope([&](double t) { return f.antiderivativeAt(t); }, x, 1E-6), f(x), 1E-6));
      }
    CHECK(near(f.integralInRange(0.0, INFINITY), A*n*T/(n - 1.0), 1E-14));
    CHECK(near(f.integralInRange(0.2, 3.0), f.Function::integralInRange(0.2, 3.0), 1E-9));
    CHECK(near(f.expectationValue(0.0, INFINITY), n*T/(n - 2.0), 1E-13));
    CHECK(near(f.expectationValue(0.0, INFINITY, 2), 2.0*n*n*T*T/((n - 2.0)*(n - 3.0)), 1E-12));
    CHECK(near(f.expectationValue(0.2, 3.0, 3), f.Function::expectationValue(0.2, 3.0, 3), 1E-8));
    CHECK(throwsMath([&] { f.expectationValue(0.0, INFINITY, 6); }));                          // needs n > 7
    CHECK(throwsMath([&] { f.integralInRange(-2.0, 0.0); }));                                   // below -n T
    Tsallis large(1.0, 0.5, 1.0E6);                                                            // n -> infinity
    CHECK(near(large(2.0), std::exp(-4.0), 1E-5) && near(large.integralInRange(0.0, INFINITY), 0.5, 1E-5));
    Tsallis one(2.0, 1.0, 1.0);                                                                // n = 1: logarithm
    CHECK(near(one.integralInRange(0.0, 3.0), 2.0*std::log(4.0), 1E-14) && throwsMath([&] { one.integralInRange(0.0, INFINITY); }));
    bool bounded = false;
    try { Tsallis bad(1.0, -0.1, 5.0); } catch (const MathException &) { bounded = true; }
    CHECK(bounded);                                                                            // T > 0
  }

  // ---- by name, in files, in fits
  {
    for (const char * name : { "PowerLaw", "Tsallis" })
      {
      std::unique_ptr<ParameterizedFunction> f(FunctionRegistry::create(name));
      CHECK(f && FunctionRegistry::typeName(*f) == String(name));
      }
    Tsallis t(500.0, 0.2, 6.0);
    std::unique_ptr<ParameterizedFunction> read = roundTrip(t);
    CHECK(read && dynamic_cast<Tsallis*>(read.get()) && near(read->evaluateAt(1.3), t(1.3), 1E-15));
    PowerLaw p(4.0, -2.5);
    read = roundTrip(p);
    CHECK(read && dynamic_cast<PowerLaw*>(read.get()) && near(read->evaluateAt(1.3), p(1.3), 1E-15));

    Tsallis model(400.0, 0.25, 8.0);
    FitResult r = Fitter(model, pointsOf(t, 0.0, 4.0, 40, 0.01)).fit();
    CHECK(r.converged && near(r.values[0], 500.0, 1E-3) && near(r.values[1], 0.2, 1E-3) && near(r.values[2], 6.0, 1E-3));
    PowerLaw start(3.0, -2.0);
    r = Fitter(start, pointsOf(p, 1.0, 10.0, 30, 0.01)).fit();
    CHECK(r.converged && near(r.values[0], 4.0, 1E-3) && near(r.values[1], -2.5, 1E-3));
  }

  // ---- starting values from the data (Fitter::estimate(), the Estimate button of the Fit window of DatumGui)
  {
    PowerLaw truth(4.0, -2.5), guess;
    DataPointsVector points = pointsOf(truth, 1.0, 10.0, 30, 0.01);
    CHECK(Fitter::estimate(guess, points, 1.0, 10.0) && near(guess.amplitude(), 4.0, 1E-5) && near(guess.exponent(), -2.5, 1E-5));
    for (double n : { 3.0, 8.0, 50.0 })                    // a power-law tail, a spectrum, nearly an exponential
      {
      Tsallis spectrum(1000.0, 0.15, n), start;
      DataPointsVector data = pointsOf(spectrum, 0.0, 3.0, 50, 0.01);
      CHECK(Fitter::estimate(start, data, 0.0, 3.0) && near(start.temperature(), 0.15, 0.1) && near(start.amplitude(), 1000.0, 0.1));
      FitResult r = Fitter(start, data).fit();
      CHECK(r.converged && near(r.values[0], 1000.0, 1E-3) && near(r.values[1], 0.15, 1E-3) && near(r.values[2], n, 2E-2));
      }
  }

  std::printf("TestElementaryFunctions: %d checks, %d failed\n", nChecks, nFailures);
  return nFailures;
}
