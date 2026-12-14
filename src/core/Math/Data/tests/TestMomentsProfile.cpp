/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestMomentsProfile.cpp
//! @brief Tests of MomentsProfile: filling, bin values, exact merging (add, setAsSumOf, +), weights, rebinning,
//! scaling, and the round trip through a binary file.
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
#include <random>
#include <string>
#include "Folder.hpp"
#include "MomentsProfile.hpp"
#include "RunningMoments.hpp"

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
#define CHECK(condition, what) check((condition), (what), __LINE__)

bool near(double a, double b, double tolerance=1e-10)
{
  if (std::isnan(a) && std::isnan(b)) return true;
  return std::fabs(a-b) <= tolerance*(1.0+std::fabs(b));
}

bool sameMoments(const RunningMoments<double> & a, const RunningMoments<double> & b, double tolerance=1e-10)
{
  if (a.entries()!=b.entries()) return false;
  if (a.entries()==0) return true;
  if (!near(a.sumOfWeights(),b.sumOfWeights(),tolerance) || !near(a.mean(),b.mean(),tolerance)) return false;
  for (int order=2; order<=4; order++) if (!near(a.centralSum(order),b.centralSum(order),tolerance)) return false;
  return true;
}

bool sameProfiles(const MomentsProfile & a, const MomentsProfile & b, double tolerance=1e-10)
{
  if (a.nBinsTotal()!=b.nBinsTotal()) return false;
  for (unsigned int k=0; k<a.nBinsTotal(); k++)
    if (!sameMoments(a.moments(k),b.moments(k),tolerance)) return false;
  return true;
}

//! A profile of Poisson multiplicities whose mean grows with x, and the accumulators of its bins filled directly.
void fillSample(MomentsProfile & p, std::vector<RunningMoments<double>> * reference, unsigned int seed, int n, double weight=1.0)
{
  std::mt19937_64 engine(seed);
  std::uniform_real_distribution<double> uniform(0.0,10.0);
  for (int i=0; i<n; i++)
    {
    double x = uniform(engine);
    std::poisson_distribution<int> poisson(50.0 + 100.0*x);
    double v = double(poisson(engine));
    p.fill(x,v,weight);
    if (reference) (*reference)[p.binIndex(x)].fill(v,weight);
    }
}

void testFill()
{
  MomentsProfile p("p","multiplicity",10,0.0,10.0);
  std::vector<RunningMoments<double>> reference(10);
  fillSample(p,&reference,1,20000);
  bool same = true, values = true;
  for (unsigned int k=0; k<10; k++)
    {
    same = same && sameMoments(p.moments(k),reference[k]);
    values = values && near(p.binValueAtGlobal(k),reference[k].mean())
                    && near(p.binUncertaintyAtGlobal(k),reference[k].meanUncertainty());
    }
  CHECK(same, "each bin holds the moments of its values");
  CHECK(values, "bin values are the means, uncertainties those of the means");
  const RunningMoments<double> & m5 = p.moments(p.binIndex(5.5));
  // Poisson of mean 50+100x, x uniform over the bin: variance = mean + 100^2/12
  CHECK(std::fabs(m5.cumulant(2)/(m5.mean()+1e4/12.0)-1.0) < 0.15, "variance of the values of a bin as expected");
  p.fill(-1.0,3.0);
  p.fill(12.0,3.0);
  CHECK(sameMoments(p.moments(0),reference[0]), "values outside the range are not filled");
}

void testMerge()
{
  MomentsProfile all("all","",10,0.0,10.0), a("a","",10,0.0,10.0), b("b","",10,0.0,10.0);
  fillSample(all,nullptr,2,5000);
  fillSample(all,nullptr,3,700);
  fillSample(a,nullptr,2,5000);
  fillSample(b,nullptr,3,700);
  MomentsProfile sum = a + b;
  CHECK(sameProfiles(sum,all), "operator+ merges the moments exactly");
  MomentsProfile c(a);
  c.add(b);
  CHECK(sameProfiles(c,all), "add() merges the moments exactly");
  MomentsProfile d("d","",10,0.0,10.0);
  d.setAsSumOf(a,b);
  CHECK(sameProfiles(d,all) && d.name()=="d", "setAsSumOf() merges and keeps the name");

  MomentsProfile doubled("w","",10,0.0,10.0), weighted("w2","",10,0.0,10.0);
  fillSample(doubled,nullptr,4,3000,2.0);
  fillSample(weighted,nullptr,4,3000,1.0);
  MomentsProfile scaled("s","",10,0.0,10.0);
  scaled.add(weighted,2.0);
  CHECK(sameProfiles(scaled,doubled), "add() with a coefficient multiplies the weights");

  bool thrown = false;
  try { c.add(b,-1.0); } catch (...) { thrown = true; }
  CHECK(thrown, "entries cannot be removed");
  thrown = false;
  try { MomentsProfile e = a - b; (void) e; } catch (...) { thrown = true; }
  CHECK(thrown, "operator- throws");
  thrown = false;
  MomentsProfile other("o","",5,0.0,10.0);
  try { c.add(other); } catch (...) { thrown = true; }
  CHECK(thrown, "different binnings are refused");
}

void testRebinScale()
{
  MomentsProfile p("p","",10,0.0,10.0);
  fillSample(p,nullptr,5,8000);
  MomentsProfile r = p.rebin(std::vector<unsigned int>{2});
  RunningMoments<double> merged = p.moments(2) + p.moments(3);
  CHECK(r.nBinsTotal()==5 && sameMoments(r.moments(1),merged), "rebin merges the moments of the bins");
  std::unique_ptr<Histogram> copy(p.rebinned(std::vector<unsigned int>{5}));
  CHECK(dynamic_cast<MomentsProfile*>(copy.get())!=nullptr, "rebinned() returns a MomentsProfile");

  MomentsProfile s(p);
  s.scale(-2.0);
  const RunningMoments<double> & a = p.moments(4), & b = s.moments(4);
  CHECK(near(b.mean(),-2.0*a.mean()) && near(b.cumulant(2),4.0*a.cumulant(2)) && near(b.cumulant(3),-8.0*a.cumulant(3))
        && near(b.cumulant(4),16.0*a.cumulant(4)), "scale(c) multiplies the cumulant of order n by c^n");
  CHECK(near(s.binValueAtGlobal(4),-2.0*p.binValueAtGlobal(4)), "scale(c) multiplies the bin values");
  s.reset();
  CHECK(s.moments(4).entries()==0 && s.binEntriesAtGlobal(4)==0, "reset() empties the bins and the moments");
}

void testFile()
{
  MomentsProfile p("moments","n_{ch}",10,0.0,10.0);
  fillSample(p,nullptr,6,4000,1.5);
  Folder top("top");
  top.add(new MomentsProfile(p),"moments");
  const String fileName = "TestMomentsProfile.datum";
  top.saveBinary(fileName);
  Folder back;
  back.loadBinary(fileName);
  std::remove(fileName.c_str());
  const MomentsProfile * q = back.get<MomentsProfile>("moments");
  CHECK(q!=nullptr, "read back as a MomentsProfile");
  if (q)
    {
    CHECK(sameProfiles(*q,p,0.0), "moments read back exactly");
    bool values = true;
    for (unsigned int k=0; k<p.nBinsTotal(); k++)
      values = values && q->binValueAtGlobal(k)==p.binValueAtGlobal(k) && q->binEntriesAtGlobal(k)==p.binEntriesAtGlobal(k);
    CHECK(values, "bin values read back exactly");
    CHECK(q->moments(3).minimum()==p.moments(3).minimum() && q->moments(3).maximum()==p.moments(3).maximum(),
          "minimum and maximum read back");
    }
  CHECK(back.get<Histogram>("moments")!=nullptr, "also found as a Histogram");
  Folder copy(back);
  const MomentsProfile * c = copy.get<MomentsProfile>("moments");
  CHECK(c!=nullptr && sameProfiles(*c,p,0.0), "copied with its folder");
}
}

int main()
{
  testFill();
  testMerge();
  testRebinScale();
  testFile();
  std::printf("TestMomentsProfile: %d checks, %d failures\n", nChecks, nFailures);
  return nFailures==0 ? 0 : 1;
}
