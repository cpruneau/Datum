/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestRunningMoments.cpp
//! @brief Tests of RunningMoments: against two-pass sums, precision with a large mean, weights, merging, k-statistics,
//! skewness and kurtosis of known distributions, and the edge cases.
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include "RunningMoments.hpp"

using namespace Datum::MATH;

namespace
{
int failures = 0;
int checks = 0;

void expect(bool condition, const std::string & what)
{
  checks++;
  if (!condition) { failures++; std::cout << "FAILED: " << what << std::endl; }
}

bool near(double a, double b, double tolerance=1e-9)
{
  if (std::isnan(a) && std::isnan(b)) return true;
  return std::fabs(a-b) <= tolerance*(1.0+std::fabs(b));
}

//! Two-pass reference: weighted mean and central sums M2, M3, M4, in long double.
struct Reference
{
  long double w=0, mean=0, m2=0, m3=0, m4=0, w2=0;
  Reference(const std::vector<double> & x, const std::vector<double> & weights)
  {
  for (size_t i=0; i<x.size(); i++) { w += weights[i]; w2 += weights[i]*weights[i]; mean += weights[i]*x[i]; }
  mean /= w;
  for (size_t i=0; i<x.size(); i++)
    {
    long double d = x[i] - mean;
    m2 += weights[i]*d*d; m3 += weights[i]*d*d*d; m4 += weights[i]*d*d*d*d;
    }
  }
};

void testAgainstTwoPass()
{
  std::mt19937_64 engine(12345);
  std::gamma_distribution<double> gamma(2.0,1.5);   // skewed, so that m3 and m4 are not trivial
  std::uniform_real_distribution<double> uniform(0.2,3.0);
  std::vector<double> x, ones, w;
  for (int i=0; i<10000; i++) { x.push_back(gamma(engine)); ones.push_back(1.0); w.push_back(uniform(engine)); }

  RunningMoments<> unit;
  unit.fill(x.begin(),x.end());
  Reference r(x,ones);
  expect(unit.entries()==10000 && near(unit.sumOfWeights(),10000.0), "unit: entries and sum of weights");
  expect(near(unit.mean(),double(r.mean),1e-12), "unit: mean");
  expect(near(unit.centralMoment(2),double(r.m2/r.w),1e-11), "unit: m2");
  expect(near(unit.centralMoment(3),double(r.m3/r.w),1e-10), "unit: m3");
  expect(near(unit.centralMoment(4),double(r.m4/r.w),1e-10), "unit: m4");
  expect(near(unit.variance(),double(r.m2/(r.w-1)),1e-11), "unit: unbiased variance");
  expect(near(unit.meanUncertainty(),std::sqrt(double(r.m2/(r.w-1)/r.w)),1e-11), "unit: uncertainty of the mean");

  RunningMoments<> weighted;
  weighted.fill(x.begin(),x.end(),w.begin());
  Reference rw(x,w);
  expect(near(weighted.mean(),double(rw.mean),1e-12), "weighted: mean");
  expect(near(weighted.centralMoment(2),double(rw.m2/rw.w),1e-11), "weighted: m2");
  expect(near(weighted.centralMoment(3),double(rw.m3/rw.w),1e-10), "weighted: m3");
  expect(near(weighted.centralMoment(4),double(rw.m4/rw.w),1e-10), "weighted: m4");
  expect(near(weighted.variance(),double(rw.m2/(rw.w - rw.w2/rw.w)),1e-11), "weighted: unbiased variance");
  expect(near(weighted.effectiveEntries(),double(rw.w*rw.w/rw.w2),1e-12), "weighted: effective entries");
}

void testLargeOffset()
{
  // values 1e9 + {4, 7, 13, 16}: variance 30, which the one-pass sum of squares loses entirely in double
  RunningMoments<> m;
  for (double d : {4.0, 7.0, 13.0, 16.0}) m.fill(1.0e9 + d);
  expect(near(m.mean(),1.0e9+10.0,1e-15), "large offset: mean");
  expect(near(m.variance(),30.0,1e-9), "large offset: variance");
  expect(near(m.centralMoment(3),0.0,1e-6), "large offset: m3 of a symmetric sample");
  expect(near(m.centralMoment(4),688.5,1e-9), "large offset: m4");   // (1296+81+81+1296)/4
}

void testIntegerWeights()
{
  // a weight k is the same as k fills, for the moments (not for the number of entries)
  RunningMoments<> repeated, weighted;
  std::vector<double> x = {1.5, -2.0, 3.25, 0.5, 7.0};
  std::vector<int>    k = {3, 1, 4, 2, 5};
  for (size_t i=0; i<x.size(); i++) { for (int j=0; j<k[i]; j++) repeated.fill(x[i]); weighted.fill(x[i],double(k[i])); }
  expect(near(weighted.mean(),repeated.mean()), "integer weights: mean");
  for (int order=2; order<=4; order++)
    expect(near(weighted.centralMoment(order),repeated.centralMoment(order),1e-12), "integer weights: central moment "+std::to_string(order));
  expect(weighted.entries()==5 && repeated.entries()==15, "integer weights: entries");
}

void testMerge()
{
  std::mt19937_64 engine(777);
  std::normal_distribution<double> a(5.0,2.0), b(-3.0,0.5);
  std::uniform_real_distribution<double> uniform(0.5,2.0);
  RunningMoments<> all, partA, partB, partC;
  for (int i=0; i<3000; i++) { double v=a(engine), w=uniform(engine); all.fill(v,w); partA.fill(v,w); }
  for (int i=0; i<500;  i++) { double v=b(engine); all.fill(v); partB.fill(v); }
  for (int i=0; i<7;    i++) { double v=a(engine)*b(engine); all.fill(v); partC.fill(v); }
  RunningMoments<> merged = partA + partB;
  merged += partC;
  expect(merged.entries()==all.entries(), "merge: entries");
  expect(near(merged.mean(),all.mean(),1e-12), "merge: mean");
  for (int order=2; order<=4; order++)
    expect(near(merged.centralMoment(order),all.centralMoment(order),1e-10), "merge: central moment "+std::to_string(order));
  expect(near(merged.effectiveEntries(),all.effectiveEntries(),1e-12), "merge: effective entries");
  expect(merged.minimum()==all.minimum() && merged.maximum()==all.maximum(), "merge: minimum and maximum");
  RunningMoments<> empty, copy = partB;
  copy += empty;
  expect(near(copy.mean(),partB.mean()) && copy.entries()==partB.entries(), "merge: with an empty accumulator");
  empty += partB;
  expect(near(empty.variance(),partB.variance()), "merge: into an empty accumulator");
}

void testKStatistics()
{
  // sample 1..6: k2 = 3.5, k3 = 0, k4 = -14.7 (k-statistics, by direct calculation)
  RunningMoments<> m;
  for (int i=1; i<=6; i++) m.fill(double(i));
  expect(near(m.cumulant(1),3.5), "k1");
  expect(near(m.cumulant(2),3.5), "k2");
  expect(near(m.cumulant(3),0.0,1e-12), "k3");
  expect(near(m.cumulant(4),-14.7,1e-12), "k4");
  expect(near(m.cumulant(4,false),m.centralMoment(4)-3*std::pow(m.centralMoment(2),2)), "biased cumulant of order 4");
}

void testShapes()
{
  std::mt19937_64 engine(2026);
  std::exponential_distribution<double> exponential(1.0);
  std::normal_distribution<double> gauss(0.0,1.0);
  RunningMoments<> e, g;
  for (int i=0; i<2000000; i++) { e.fill(exponential(engine)); g.fill(gauss(engine)); }
  expect(std::fabs(e.skewness()-2.0)<0.03 && std::fabs(e.kurtosis()-6.0)<0.3, "exponential: skewness 2 and excess kurtosis 6");
  expect(std::fabs(g.skewness())<0.01 && std::fabs(g.kurtosis())<0.02, "gaussian: skewness and excess kurtosis 0");
  expect(std::fabs(e.cumulant(3)-2.0)<0.05 && std::fabs(e.cumulant(4)-6.0)<0.4, "exponential: cumulants 2 and 6");
}

void testEdgeCases()
{
  RunningMoments<> m;
  expect(m.entries()==0 && std::isnan(m.mean()) && std::isnan(m.variance()) && std::isnan(m.skewness()), "empty");
  m.fill(4.0);
  expect(near(m.mean(),4.0) && std::isnan(m.variance()) && near(m.variance(false),0.0) && std::isnan(m.skewness()), "one entry");
  m.fill(9.0,0.0);
  expect(m.entries()==1, "zero weight ignored");
  bool thrown = false;
  try { m.fill(1.0,-1.0); } catch (...) { thrown = true; }
  expect(thrown, "negative weight throws");
  thrown = false;
  try { m.centralMoment(5); } catch (...) { thrown = true; }
  expect(thrown, "order 5 throws");
  m.reset();
  expect(m.entries()==0 && std::isnan(m.mean()), "reset");
  RunningMoments<float> f;
  for (int i=0; i<1000; i++) f.fill(1000.0f + float(i%10));
  expect(std::fabs(f.variance()-8.258258f)<1e-3f, "float accumulator");
}
}

int main()
{
  testAgainstTwoPass();
  testLargeOffset();
  testIntegerWeights();
  testMerge();
  testKStatistics();
  testShapes();
  testEdgeCases();
  std::cout << "TestRunningMoments: " << checks-failures << "/" << checks << " checks passed" << std::endl;
  return failures==0 ? 0 : 1;
}
