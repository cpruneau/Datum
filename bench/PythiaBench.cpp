/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * *********************************************************************/
//! @file PythiaBench.cpp
//! @brief PYTHIA 8 alone, and PYTHIA 8 with the single-particle analysis of Datum's ParticleSingleAnalyzer written by
//! hand with ROOT histograms: the references of the timing of Datum's workflow (bench/RunBenchmarks.py).
//!
//!   PythiaBench settings.cmnd nEvents output.root     (built with -DWITH_ROOT: the analysis with ROOT histograms)
//!   PythiaBench settings.cmnd nEvents                 (built without ROOT: PYTHIA alone)
//!
//! settings.cmnd holds the settings of the PYTHIA generator of the Datum workflow (written by MakeDatumWorkflows.py
//! from the same XML), so both programs generate the same events.
//!
//! The analysis is that of ParticleSingleAnalyzer with the histograms of the workflow: six particle filters
//! (pi+, K+, p, pi-, K-, pbar: PDG code, pT > 0) on the final-state particles; for each filter, per particle, pT
//! (800 bins), pT with weight 1/pT, (y, phi) (480 x 72) and (y, phi) with weight pT; per event, the number of
//! accepted particles (500 bins) and their total energy (500 bins).
//!
//! Prints CSV lines (see BenchCommon.hpp): initialization time, event loop time, time per event, mean multiplicities.
//!
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "BenchCommon.hpp"
#include "Pythia8/Pythia.h"
#ifdef WITH_ROOT
#include "TFile.h"
#include "TH1D.h"
#include "TH2D.h"
#endif

int main(int argc, char ** argv)
{
  if (argc < 3) { std::fprintf(stderr, "Usage: PythiaBench settings.cmnd nEvents [output.root]\n"); return 1; }
  const std::string settings = argv[1];
  const long nEvents = std::atol(argv[2]);
#ifdef WITH_ROOT
  const std::string package = "ROOT+PYTHIA";
  if (argc < 4) { std::fprintf(stderr, "PythiaBench: an output file is needed\n"); return 1; }
  TH1::AddDirectory(false);
#else
  const std::string package = "PYTHIA";
#endif

  double t0 = Bench::now();
  Pythia8::Pythia pythia("", false);
  if (!pythia.readFile(settings)) { std::fprintf(stderr, "PythiaBench: cannot read %s\n", settings.c_str()); return 1; }
  if (!pythia.init()) { std::fprintf(stderr, "PythiaBench: PYTHIA initialization failed\n"); return 1; }

  const int species[6] = { 211, 321, 2212, -211, -321, -2212 };
  const char * names[6] = { "PiP", "KP", "PP", "PiM", "KM", "PM" };
  std::vector<double> multiplicitySums(6, 0.0);
#ifdef WITH_ROOT
  const double twoPi = 6.283185307179586;
  struct Histos { TH1D * n1, * n1_eTotal, * n1_pt, * n1_ptXS; TH2D * n1_phiY, * spt_phiY; };
  std::vector<Histos> histos(6);
  for (int f=0; f<6; f++)
    {
    std::string b = std::string("ParticleSingleAnalyzer_ALL_") + names[f] + "_";
    histos[f].n1        = new TH1D((b+"n1").c_str(),        "", 500, 0.0, 500.0);
    histos[f].n1_eTotal = new TH1D((b+"n1_eTotal").c_str(), "", 500, 0.0, 5000.0);
    histos[f].n1_pt     = new TH1D((b+"n1_pt").c_str(),     "", 800, 0.0, 8.0);
    histos[f].n1_ptXS   = new TH1D((b+"n1_ptXS").c_str(),   "", 800, 0.0, 8.0);
    histos[f].n1_phiY   = new TH2D((b+"n1_phiY").c_str(),   "", 480, -12.0, 12.0, 72, 0.0, twoPi);
    histos[f].spt_phiY  = new TH2D((b+"spt_phiY").c_str(),  "", 480, -12.0, 12.0, 72, 0.0, twoPi);
    histos[f].n1_ptXS->Sumw2();       // weighted fills
    histos[f].spt_phiY->Sumw2();
    }
#endif
  double tInit = Bench::now() - t0;

  double t1 = Bench::now();
  long generated = 0;
  for (long iEvent=0; generated<nEvents; iEvent++)
    {
    if (!pythia.next()) continue;
    generated++;
    int n[6] = { 0, 0, 0, 0, 0, 0 };
    double e[6] = { 0, 0, 0, 0, 0, 0 };
    const Pythia8::Event & event = pythia.event;
    for (int i=0; i<event.size(); i++)
      {
      const Pythia8::Particle & p = event[i];
      if (!p.isFinal()) continue;
      int id = p.id();
      for (int f=0; f<6; f++)
        {
        if (id != species[f]) continue;
        double pt = p.pT();
        if (!(pt > 0.0 && pt < 1000000.0)) break;
        n[f]++;
        e[f] += p.e();
#ifdef WITH_ROOT
        double phi = p.phi();
        if (phi < 0) phi += twoPi;
        double y = p.y();
        histos[f].n1_pt->Fill(pt);
        histos[f].n1_ptXS->Fill(pt, 1.0/pt);
        histos[f].n1_phiY->Fill(y, phi);
        histos[f].spt_phiY->Fill(y, phi, pt);
#endif
        break;
        }
      }
    for (int f=0; f<6; f++)
      {
      multiplicitySums[f] += n[f];
#ifdef WITH_ROOT
      histos[f].n1->Fill(n[f]);
      histos[f].n1_eTotal->Fill(e[f]);
#endif
      }
    }
  double tLoop = Bench::now() - t1;

#ifdef WITH_ROOT
  double t2 = Bench::now();
  {
    std::unique_ptr<TFile> file(TFile::Open(argv[3], "RECREATE"));
    for (Histos & h : histos)
      {
      h.n1->Write(); h.n1_eTotal->Write(); h.n1_pt->Write(); h.n1_ptXS->Write(); h.n1_phiY->Write(); h.spt_phiY->Write();
      delete h.n1; delete h.n1_eTotal; delete h.n1_pt; delete h.n1_ptXS; delete h.n1_phiY; delete h.spt_phiY;
      }
    file->Close();
  }
  double tWrite = Bench::now() - t2;
  Bench::report("pythia", package, "single_analyzer", "", "write_time", 1e3*tWrite, "ms");
#endif
  Bench::report("pythia", package, "single_analyzer", "", "events", double(generated), "");
  Bench::report("pythia", package, "single_analyzer", "", "init_time", tInit, "s");
  Bench::report("pythia", package, "single_analyzer", "", "loop_time", tLoop, "s");
  Bench::report("pythia", package, "single_analyzer", "", "time_per_event", 1e3*tLoop/double(generated), "ms");
  for (int f=0; f<6; f++)
    Bench::report("pythia", package, "single_analyzer", names[f], "mean_multiplicity", multiplicitySums[f]/double(generated), "");
  return 0;
}
