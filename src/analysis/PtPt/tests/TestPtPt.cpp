/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestPtPt.cpp
//! @brief Tests of PtPtHistos: the event sums against explicit loops over distinct tuples, the ensemble correlators
//! against a direct calculation, independent and correlated transverse momenta, the independence of the reference,
//! the round trip through a folder, and the refusal of merged events with different references.
#include <cmath>
#include <array>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "Configuration.hpp"
#include "Folder.hpp"
#include "PtPtHistos.hpp"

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

bool near(double a, double b, double tolerance)
{
  bool ok = std::fabs(a-b) <= tolerance*(1.0+std::fabs(b));
  if (!ok) std::printf("  %.12g vs %.12g\n", a, b);
  return ok;
}

//! Access to the histograms of the folder for the test.
class TestHistos : public PtPtHistos
{
public:
  double value(Histogram * h, unsigned int k) const { return h->binValueAtGlobal(k); }
  long   entries(Histogram * h, unsigned int k) const { return h->binEntriesAtGlobal(k); }
  double meanPt(unsigned int k) const { return value(h_meanPt_evt,k); }
  double C2(unsigned int k) const { return value(h_C2_evt,k); }
  double C3(unsigned int k) const { return value(h_C3_evt,k); }
  double C4(unsigned int k) const { return value(h_C4_evt,k); }
  double K4(unsigned int k) const { return value(h_K4_evt,k); }
  double F2(unsigned int k) const { return value(h_F2_evt,k); }
  double F4(unsigned int k) const { return value(h_F4_evt,k); }
  long   C4entries(unsigned int k) const { return entries(h_C4_evt,k); }
};

Configuration configuration(double reference)
{
  Configuration c;
  PtPtHistos::addDefaultConfiguration(c,"PtPt");
  c.addProperty(createKey("PtPt","HISTOGRAM","evt_nbins"),2);
  c.addProperty(createKey("PtPt","HISTOGRAM","evt_min"),0.0);
  c.addProperty(createKey("PtPt","HISTOGRAM","evt_max"),2.0);
  c.addProperty(createKey("PtPt","HISTOGRAM","PtReference"),reference);
  return c;
}

void setUp(TestHistos & h, double reference)
{
  h.configure("PtPt","HISTOGRAM",configuration(reference),0);
  h.setHistogramBaseName("All_All");
  h.setName("All_All");
  h.create();
}

struct Event { std::vector<double> pt, w; };

//! Sums over the distinct ordered n-tuples of the products of w_i and of w_i (p_i - mu): D_n and N_n.
void bruteForce(const Event & e, double mu, double D[5], double N[5])
{
  const size_t M = e.pt.size();
  for (int n=0; n<5; n++) D[n] = N[n] = 0.0;
  auto w = [&](size_t i) { return e.w.empty() ? 1.0 : e.w[i]; };
  auto d = [&](size_t i) { return w(i)*(e.pt[i]-mu); };
  for (size_t i=0; i<M; i++)
    {
    D[1] += w(i); N[1] += d(i);
    for (size_t j=0; j<M; j++)
      {
      if (j==i) continue;
      D[2] += w(i)*w(j); N[2] += d(i)*d(j);
      for (size_t k=0; k<M; k++)
        {
        if (k==i || k==j) continue;
        D[3] += w(i)*w(j)*w(k); N[3] += d(i)*d(j)*d(k);
        for (size_t l=0; l<M; l++)
          {
          if (l==i || l==j || l==k) continue;
          D[4] += w(i)*w(j)*w(k)*w(l); N[4] += d(i)*d(j)*d(k)*d(l);
          }
        }
      }
    }
}

double evaluate(const PtPtHistos::Polynomial & p, double delta)
{
  double value = 0.0, power = 1.0;
  for (int j=0; j<5; j++) { value += p[j]*power; power *= delta; }
  return value;
}

void testEventSums()
{
  std::mt19937_64 engine(11);
  std::exponential_distribution<double> exponential(2.0);
  std::uniform_real_distribution<double> uniform(0.5,2.0);
  Event e;
  for (int i=0; i<7; i++) { e.pt.push_back(exponential(engine)); e.w.push_back(uniform(engine)); }
  const double reference = 0.4, mu = 0.57;
  std::array<PtPtHistos::Polynomial,4> numerators;
  std::array<double,4> denominators;
  PtPtHistos::eventSums(e.pt,e.w,reference,numerators,denominators);
  double D[5], N[5];
  bruteForce(e,mu,D,N);
  for (int n=1; n<=4; n++)
    {
    CHECK(near(denominators[n-1],D[n],1e-12), "D_" + std::to_string(n) + " against the distinct tuples");
    CHECK(near(evaluate(numerators[n-1],mu-reference),N[n],1e-11), "N_" + std::to_string(n) + " against the distinct tuples");
    }
  Event three; three.pt = { 0.3, 0.9, 1.4 };
  PtPtHistos::eventSums(three.pt,three.w,0.5,numerators,denominators);
  CHECK(denominators[3]==0.0 && std::fabs(evaluate(numerators[3],0.2))<1e-12, "three particles: no 4-tuple");
}

void testEnsemble()
{
  // a few events of a bin, against the direct calculation with mu = sum P1 / sum W1
  std::mt19937_64 engine(5);
  std::exponential_distribution<double> exponential(1.8);
  std::uniform_real_distribution<double> uniform(0.5,2.0);
  std::uniform_int_distribution<int> size(0,9);
  std::vector<Event> events(40);
  for (Event & e : events)
    {
    int M = size(engine);
    for (int i=0; i<M; i++) { e.pt.push_back(exponential(engine)); e.w.push_back(uniform(engine)); }
    }
  double sumP = 0.0, sumW = 0.0;
  for (const Event & e : events) for (size_t i=0; i<e.pt.size(); i++) { sumP += e.w[i]*e.pt[i]; sumW += e.w[i]; }
  const double mu = sumP/sumW;
  double sumD[5] = {}, sumN[5] = {};
  for (const Event & e : events)
    {
    double D[5], N[5];
    bruteForce(e,mu,D,N);
    for (int n=1; n<=4; n++) { sumD[n] += D[n]; sumN[n] += N[n]; }
    }
  TestHistos h;
  setUp(h,0.5);
  for (const Event & e : events) h.fill(0.5,e.pt,e.w);
  h.createDerived();
  h.calculateDerived();
  CHECK(near(h.meanPt(0),mu,1e-12), "<<pT>>");
  CHECK(near(h.C2(0),sumN[2]/sumD[2],1e-10), "C2 against the direct calculation");
  CHECK(near(h.C3(0),sumN[3]/sumD[3],1e-10), "C3 against the direct calculation");
  CHECK(near(h.C4(0),sumN[4]/sumD[4],1e-10), "C4 against the direct calculation");
  const double C2 = sumN[2]/sumD[2];
  CHECK(near(h.K4(0),sumN[4]/sumD[4]-3*C2*C2,1e-9), "K4 = C4 - 3 C2^2");
  CHECK(h.C4entries(1)==0, "empty bin left empty");
}

//! Events of M particles, pT = base + offset, the offset common to the particles of an event.
void fillSample(TestHistos & h, double bin, int nEvents, int M, bool correlated, unsigned int seed)
{
  std::mt19937_64 engine(seed);
  std::exponential_distribution<double> base(2.0), offset(10.0);
  std::vector<double> pt(M), w;
  for (int ev=0; ev<nEvents; ev++)
    {
    const double o = correlated ? offset(engine) - 0.1 : 0.0;   // cumulants 0.01, 0.002, 0.0006
    for (int i=0; i<M; i++) pt[i] = base(engine) + o;
    h.fill(bin,pt,w);
    }
}

void testPhysics()
{
  TestHistos h;
  setUp(h,0.5);
  fillSample(h,0.5,200000,12,false,21);
  fillSample(h,1.5,200000,12,true,22);
  h.createDerived();
  h.calculateDerived();
  // independent pT: every correlator vanishes (statistical precision of a few 1e-5 for C2 here)
  CHECK(std::fabs(h.C2(0)) < 3e-4, "independent pT: C2 = 0");
  CHECK(std::fabs(h.C3(0)) < 1e-4, "independent pT: C3 = 0");
  CHECK(std::fabs(h.C4(0)) < 1e-4 && std::fabs(h.K4(0)) < 1e-4, "independent pT: C4 = K4 = 0");
  CHECK(near(h.meanPt(0),0.5,0.01), "independent pT: <<pT>> = 0.5");
  // a common offset: the correlators are its cumulants
  CHECK(std::fabs(h.C2(1)-0.01) < 5e-4, "common offset: C2 = 0.01");
  CHECK(std::fabs(h.C3(1)-0.002) < 2e-4, "common offset: C3 = 0.002");
  CHECK(std::fabs(h.K4(1)-0.0006) < 1.5e-4, "common offset: K4 = 0.0006");
  std::printf("  offset: C2 %.6g, C3 %.6g, K4 %.6g\n", h.C2(1), h.C3(1), h.K4(1));
  // fixed multiplicity: factorial cumulants of a constant M = 12
  CHECK(near(h.F2(0),-12.0,1e-9), "F2 of a fixed multiplicity is -M");
  CHECK(near(h.F4(0),-6.0*12.0,1e-9), "F4 of a fixed multiplicity is -6M");
}

void testReference()
{
  TestHistos a, b;
  setUp(a,0.0);
  setUp(b,0.6);
  fillSample(a,0.5,20000,15,true,31);
  fillSample(b,0.5,20000,15,true,31);
  for (TestHistos * h : {&a,&b}) { h->createDerived(); h->calculateDerived(); }
  CHECK(near(a.C2(0),b.C2(0),1e-8) && near(a.C3(0),b.C3(0),1e-7) && near(a.C4(0),b.C4(0),1e-6),
        "the correlators do not depend on the reference");

  // the moments are saved and read back with the folder
  Folder file("file");
  b.saveTo(file);
  TestHistos back;
  back.configure("PtPt","HISTOGRAM",configuration(0.6),0);
  back.setHistogramBaseName("All_All");
  back.loadFrom(file);
  CHECK(back.hasDerived(), "derived histograms read back");
  back.calculateDerived();
  CHECK(back.C4(0)==b.C4(0) && back.meanPt(0)==b.meanPt(0), "correlators recomputed after reading back are identical");

  // events accumulated with two references cannot be combined
  TestHistos mixed;
  setUp(mixed,0.5);
  fillSample(mixed,0.5,100,10,true,41);
  mixed.configure("PtPt","HISTOGRAM",configuration(0.7),0);
  fillSample(mixed,0.5,100,10,true,42);
  mixed.createDerived();
  bool thrown = false;
  try { mixed.calculateDerived(); } catch (...) { thrown = true; }
  CHECK(thrown, "two references in one bin are refused");
}
}

int main()
{
  testEventSums();
  testEnsemble();
  testPhysics();
  testReference();
  std::printf("TestPtPt: %d checks, %d failures\n", nChecks, nFailures);
  return nFailures==0 ? 0 : 1;
}
