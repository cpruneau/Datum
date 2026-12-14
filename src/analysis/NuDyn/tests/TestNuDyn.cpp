/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestNuDyn.cpp
//! @brief Tests of NuDynHistos: cumulants of orders 1 to 4 of independent Poisson multiplicities n1, n2 and of the
//! net multiplicity n1 - n2 (a Skellam distribution), nu_dyn, and the round trip of the moments through a folder.
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include "Configuration.hpp"
#include "Folder.hpp"
#include "NuDynHistos.hpp"

using namespace Datum;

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
#define CHECK(condition, what) check((condition), (what), __LINE__)

//! Access to the histograms of the folder for the test.
class TestHistos : public NuDynHistos
{
public:
  Histogram * cumulant(int q, int c) const { return h_cumulants[q][c]; }
  Histogram * nudyn() const { return h_nudyn_evt; }
  MomentsProfile * moments(int q) const { return h_moments[q]; }
};

//! |value - expected| within n standard deviations, the deviation estimated from the expected cumulants.
bool within(double value, double expected, double sigma, const char * what)
{
  bool ok = std::fabs(value-expected) < sigma;
  if (!ok) std::printf("  %s: %g, expected %g +- %g\n", what, value, expected, sigma);
  return ok;
}
}

int main()
{
  Configuration configuration;
  NuDynHistos::addDefaultConfiguration(configuration,"NuDyn");
  configuration.addProperty(createKey("NuDyn","HISTOGRAM","evt_nbins"),2);
  configuration.addProperty(createKey("NuDyn","HISTOGRAM","evt_min"),0.0);
  configuration.addProperty(createKey("NuDyn","HISTOGRAM","evt_max"),2.0);
  TestHistos histos;
  histos.configure("NuDyn","HISTOGRAM",configuration,0);
  histos.setHistogramBaseName("All_P_M");
  histos.setName("All_P_M");
  histos.create();
  CHECK(histos.hasMoments(), "profiles of moments created");

  // bin 0: lambda1 = 20, lambda2 = 12; bin 1: lambda1 = 40, lambda2 = 40
  const double lambda1[2] = { 20.0, 40.0 }, lambda2[2] = { 12.0, 40.0 };
  const int nEvents = 400000;
  std::mt19937_64 engine(99);
  for (int bin=0; bin<2; bin++)
    {
    std::poisson_distribution<int> p1(lambda1[bin]), p2(lambda2[bin]);
    for (int i=0; i<nEvents; i++)
      {
      double n1 = p1(engine), n2 = p2(engine);
      histos.fill(0.5+bin, n1, n2, n1*(n1-1), n1*n2, n2*(n2-1));
      }
    }
  histos.createDerived();
  histos.calculateDerived();

  // Poisson: every cumulant is lambda; Skellam (n1 - n2): odd cumulants lambda1 - lambda2, even lambda1 + lambda2.
  // Approximate standard deviations of the k-statistics for a Poisson of mean l and N events:
  // var(k2) ~ (2 l^2 + l)/N, var(k3) ~ (6 l^3 + 18 l^2 + l)/N, var(k4) ~ (24 l^4 + 216 l^3 + 98 l^2 + l)/N.
  for (int bin=0; bin<2; bin++)
    {
    const double l[3]    = { lambda1[bin], lambda2[bin], lambda1[bin]+lambda2[bin] };
    const double odd[3]  = { lambda1[bin], lambda2[bin], lambda1[bin]-lambda2[bin] };
    for (int q=0; q<3; q++)
      {
      const double L = l[q], N = nEvents;
      const double expected[4] = { odd[q], L, odd[q], L };
      const double sigma[4] = { 5*std::sqrt(L/N), 5*std::sqrt((2*L*L+L)/N), 5*std::sqrt((6*L*L*L+18*L*L+L)/N),
                                5*std::sqrt((24*L*L*L*L+216*L*L*L+98*L*L+L)/N) };
      for (int order=1; order<=4; order++)
        {
        std::string what = "K" + std::to_string(order) + " of " + NuDynHistos::momentNames()[q] + ", bin " + std::to_string(bin);
        CHECK(within(histos.cumulant(q,order-1)->binValueAtGlobal(bin),expected[order-1],sigma[order-1],what.c_str()), what);
        }
      const double k2 = histos.cumulant(q,1)->binValueAtGlobal(bin);
      CHECK(std::fabs(histos.cumulant(q,6)->binValueAtGlobal(bin) - histos.cumulant(q,3)->binValueAtGlobal(bin)/k2) < 1e-12*(1.0+std::fabs(histos.cumulant(q,3)->binValueAtGlobal(bin)/k2)),
            std::string("K4/K2 of ") + NuDynHistos::momentNames()[q]);
      }
    CHECK(std::fabs(histos.nudyn()->binValueAtGlobal(bin)) < 0.002, "nu_dyn of independent Poisson multiplicities is 0");
    }
  // K2/K1 of the net multiplicity is undefined where lambda1 = lambda2 (bin 1): the bin is left empty only if K1 is 0
  CHECK(std::isfinite(histos.cumulant(2,4)->binValueAtGlobal(0)), "K2/K1 of the net multiplicity in bin 0");

  // the moments are saved and read back with the folder, and the cumulants recomputed from them are the same
  Folder file("file");
  histos.saveTo(file);
  TestHistos back;
  back.configure("NuDyn","HISTOGRAM",configuration,0);
  back.setHistogramBaseName("All_P_M");
  back.loadFrom(file);
  CHECK(back.hasMoments(), "moments read back");
  CHECK(back.hasDerived() && back.cumulant(2,3)!=nullptr, "derived histograms, cumulants included, read back");
  back.calculateDerived();   // recomputed from the moments read back
  bool same = true;
  for (int q=0; q<3; q++)
    for (int c=0; c<NuDynHistos::nCumulantHistograms; c++)
      for (int bin=0; bin<2; bin++)
        {
        double a = histos.cumulant(q,c)->binValueAtGlobal(bin), b = back.cumulant(q,c)->binValueAtGlobal(bin);
        same = same && (a==b || (std::isnan(a) && std::isnan(b)));
        }
  CHECK(same, "cumulants recomputed after reading the moments back are identical");

  std::printf("TestNuDyn: %d checks, %d failures\n", nChecks, nFailures);
  return nFailures==0 ? 0 : 1;
}
