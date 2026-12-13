/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * *********************************************************************/
//! @file RootBench.cpp
//! @brief Benchmarks of ROOT, the counterpart of DatumBench.cpp: filling histograms, memory per bin, files (size,
//! writing, reading), fits (TH1::Fit with each minimizer available, and Minuit2 used directly), sizes of the objects.
//!
//!   RootBench [fill] [memory] [file] [fit] [objects]       (no argument: all)
//!
//! Built outside the build of Datum (bench/RunBenchmarks.py):
//!   c++ -O2 -std=c++17 RootBench.cpp $(root-config --cflags --libs) -lMinuit2 -o RootBench
//! Histograms are not attached to the current directory (TH1::AddDirectory(false)), as is usual in programs that
//! create many of them; the files of the "file" section are written in $BENCH_TMP (default: the current directory).
//!
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "BenchCommon.hpp"
#include "Math/Factory.h"
#include "Math/Functor.h"
#include "Math/Minimizer.h"
#include "Math/MinimizerOptions.h"
#include "TF1.h"
#include "TF2.h"
#include "TFile.h"
#include "TFitResult.h"
#include "TH1D.h"
#include "TH1F.h"
#include "TH2D.h"
#include "TH2F.h"
#include "TH3D.h"
#include "TH3F.h"
#include "THn.h"
#include "THnSparse.h"
#include "TKey.h"
#include "TList.h"
#include "TNamed.h"
#include "TObject.h"
#include "TROOT.h"

namespace
{
const char * kPackage = "ROOT";
volatile double gSink = 0;

std::string tmpDir()
{
  const char * d = std::getenv("BENCH_TMP");
  std::string dir = d ? d : ".";
  if (!dir.empty() && dir.back() != '/') dir += "/";
  return dir;
}

//! @brief Number of bins of a case (without underflow and overflow).
double inRangeBins(const Bench::FillCase & c)
{
  double n = 1;
  for (int b : c.nBins) n *= b;
  return n;
}

//! @brief A histogram of the case: TH1/TH2/TH3 F or D, or a THnD (dense) or THnSparseD for rank 4.
//! kind: "F", "D" (float or double contents), "Dsparse" for THnSparseD.
TObject * makeHistogram(const Bench::FillCase & c, const std::string & name, const std::string & kind, bool sumw2)
{
  TObject * object = nullptr;
  const char * n = name.c_str();
  bool f = kind == "F";
  switch (c.nBins.size())
    {
    case 1:
      { TH1 * h = f ? (TH1*)new TH1F(n, n, c.nBins[0], c.low[0], c.high[0]) : (TH1*)new TH1D(n, n, c.nBins[0], c.low[0], c.high[0]);
        if (sumw2) h->Sumw2(); object = h; break; }
    case 2:
      { TH1 * h = f ? (TH1*)new TH2F(n, n, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1])
                    : (TH1*)new TH2D(n, n, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1]);
        if (sumw2) h->Sumw2(); object = h; break; }
    case 3:
      { TH1 * h = f ? (TH1*)new TH3F(n, n, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1], c.nBins[2], c.low[2], c.high[2])
                    : (TH1*)new TH3D(n, n, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1], c.nBins[2], c.low[2], c.high[2]);
        if (sumw2) h->Sumw2(); object = h; break; }
    default:
      {
      int dim = int(c.nBins.size());
      std::vector<Int_t> bins(c.nBins.begin(), c.nBins.end());
      THnBase * h = nullptr;
      if (kind == "Dsparse") h = new THnSparseD(n, n, dim, bins.data(), c.low.data(), c.high.data());
      else if (f)            h = new THnF(n, n, dim, bins.data(), c.low.data(), c.high.data());
      else                   h = new THnD(n, n, dim, bins.data(), c.low.data(), c.high.data());
      if (sumw2) h->Sumw2();
      object = h;
      }
    }
  return object;
}

void resetHistogram(TObject * o)
{
  if (TH1 * h = dynamic_cast<TH1*>(o)) h->Reset();
  else if (THnBase * hn = dynamic_cast<THnBase*>(o)) hn->Reset();
}

// ---------------------------------------------------------------------------------------------------------------------
// Filling
// ---------------------------------------------------------------------------------------------------------------------
void benchFill()
{
  for (const Bench::FillCase & c : Bench::fillCases())
    {
    std::vector<std::vector<double>> x;
    std::vector<double> w;
    Bench::fillData(c, x, w);
    const std::size_t n = w.size();
    const int rank = int(c.nBins.size());
    struct Variant { std::string kind; bool sumw2; bool weighted; std::string name; };
    std::vector<Variant> variants = {
      { "F", false, false, "float_unit" },        { "D", false, false, "double_unit" },
      { "D", true,  false, "double_unit_sumw2" }, { "F", true,  true,  "float_weighted" },
      { "D", true,  true,  "double_weighted" } };
    if (rank > 3) { variants.push_back({ "Dsparse", false, false, "sparse_unit" }); variants.push_back({ "Dsparse", true, true, "sparse_weighted" }); }
    for (const Variant & v : variants)
      {
      std::unique_ptr<TObject> o(makeHistogram(c, c.name, v.kind, v.sumw2));
      TH1 * h = dynamic_cast<TH1*>(o.get());
      THnBase * hn = dynamic_cast<THnBase*>(o.get());
      std::vector<double> point(rank);
      double t = Bench::bestTime(3, [&]{ resetHistogram(o.get()); }, [&]
        {
        std::size_t j = 0;
        for (long i=0; i<c.nFills; i++)
          {
          double weight = v.weighted ? w[j] : 1.0;
          switch (rank)
            {
            case 1: if (v.weighted) h->Fill(x[0][j], weight); else h->Fill(x[0][j]); break;
            case 2: static_cast<TH2*>(h)->Fill(x[0][j], x[1][j], weight); break;
            case 3: static_cast<TH3*>(h)->Fill(x[0][j], x[1][j], x[2][j], weight); break;
            default:
              for (int a=0; a<rank; a++) point[a] = x[a][j];
              hn->Fill(point.data(), weight);
            }
          if (++j == n) j = 0;
          }
        });
      gSink = gSink + (h ? h->GetBinContent(1) : hn->GetBinContent(Long64_t(0)));
      Bench::report("fill", kPackage, c.name, v.name, "time_per_fill", 1e9*t/double(c.nFills), "ns");
      }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Memory per bin
// ---------------------------------------------------------------------------------------------------------------------
// Each case runs in a process of its own (this program started again with "memory-one <case>"), before any other
// allocation: in a process that has freed memory, new histograms reuse it and the resident memory does not grow.
struct MemoryCase { int index; int copies; std::string kind; bool sumw2; std::string name; long fills; };
const std::vector<MemoryCase> kMemoryCases = {
  { 2, 400, "F", false, "float", 0 },       { 2, 400, "D", false, "double", 0 },   { 2, 400, "D", true, "double_sumw2", 0 },
  { 4, 8,   "F", false, "float", 0 },       { 4, 8,   "D", false, "double", 0 },   { 4, 8,   "D", true, "double_sumw2", 0 },
  { 4, 8,   "Dsparse", false, "sparse_2M_fills", 2000000 } };

void benchMemoryOne(int index)
{
  const MemoryCase & m = kMemoryCases.at(index);
  const Bench::FillCase c = Bench::fillCases()[m.index];
  std::vector<std::vector<double>> x;
  std::vector<double> w;
  if (m.fills) Bench::fillData(c, x, w);
  std::vector<std::unique_ptr<TObject>> keep;
  keep.reserve(m.copies);
  double arrays = 0;
  double before = Bench::residentBytes();
  for (int k=0; k<m.copies; k++)
    {
    keep.emplace_back(makeHistogram(c, c.name + "_" + std::to_string(k), m.kind, m.sumw2));
    TObject * o = keep.back().get();
    if (TH1 * h = dynamic_cast<TH1*>(o))
      {
      h->Fill(0.01, 0.01);
      // the arrays: contents (all cells, underflow and overflow included) and, with Sumw2(), the sums of squared weights
      arrays += double(h->GetNcells())*(m.kind == "F" ? sizeof(Float_t) : sizeof(Double_t)) + double(h->GetSumw2N())*sizeof(Double_t);
      }
    else
      {
      THnBase * hn = dynamic_cast<THnBase*>(o);
      std::vector<double> p(c.nBins.size(), 0.01);
      hn->Fill(p.data());
      for (long i=0; i<m.fills; i++) { for (std::size_t a=0; a<p.size(); a++) p[a] = x[a][i % w.size()]; hn->Fill(p.data()); }
      }
    }
  double after = Bench::residentBytes();
  Bench::report("memory", kPackage, c.name, m.name, "bytes_per_bin", (after-before)/(inRangeBins(c)*m.copies), "B");
  if (arrays > 0) Bench::report("memory", kPackage, c.name, m.name, "bytes_per_bin_arrays", arrays/(inRangeBins(c)*m.copies), "B");
  if (m.kind == "Dsparse")
    {
    THnSparse * s = static_cast<THnSparse*>(keep.back().get());
    Bench::report("memory", kPackage, c.name, m.name, "bytes_per_filled_bin", (after-before)/(double(s->GetNbins())*m.copies), "B");
    Bench::report("memory", kPackage, c.name, m.name, "filled_fraction", double(s->GetNbins())/inRangeBins(c), "");
    }
}

void benchMemory(const char * self)
{
  for (std::size_t i=0; i<kMemoryCases.size(); i++)
    {
    std::string command = std::string("\"") + self + "\" memory-one " + std::to_string(i);
    FILE * p = popen(command.c_str(), "r");
    if (!p) { std::fprintf(stderr, "RootBench: cannot run %s\n", command.c_str()); continue; }
    char line[512];
    while (std::fgets(line, sizeof(line), p)) std::fputs(line, stdout);
    pclose(p);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------------------------------------------------
struct FileCase { std::string name; int caseIndex; int nHistograms; long fillsEach; bool weighted; bool scaled; std::string kind; };

std::vector<FileCase> fileCases()
{
  return {
    { "counts_2d",   2, 100, 100000,  false, false, "D" },
    { "weighted_2d", 2, 100, 100000,  true,  false, "D" },
    { "scaled_2d",   2, 100, 100000,  false, true,  "D" },
    { "counts_4d",   4,   4, 2000000, false, false, "D" },
    { "scaled_4d",   4,   4, 2000000, false, true,  "D" },
    { "counts_4d",   4,   4, 2000000, false, false, "Dsparse" },
  };
}

void benchFile()
{
  std::vector<Bench::FillCase> cases = Bench::fillCases();
  for (const FileCase & f : fileCases())
    {
    const Bench::FillCase & c = cases[f.caseIndex];
    std::vector<std::vector<double>> x;
    std::vector<double> w;
    Bench::fillData(c, x, w);
    std::vector<std::unique_ptr<TObject>> histograms;
    std::size_t j = 0;
    for (int k=0; k<f.nHistograms; k++)
      {
      // weights and scaling need the sums of the squares of the weights (Sumw2) to keep the uncertainties
      histograms.emplace_back(makeHistogram(c, "h" + std::to_string(k), f.kind, f.weighted || f.scaled));
      TObject * o = histograms.back().get();
      TH1 * h = dynamic_cast<TH1*>(o);
      THnBase * hn = dynamic_cast<THnBase*>(o);
      std::vector<double> p(c.nBins.size());
      for (long i=0; i<f.fillsEach; i++)
        {
        double weight = f.weighted ? w[j] : 1.0;
        if (c.nBins.size() == 2) static_cast<TH2*>(h)->Fill(x[0][j], x[1][j], weight);
        else { for (std::size_t a=0; a<p.size(); a++) p[a] = x[a][j]; hn->Fill(p.data(), weight); }
        if (++j == w.size()) j = 0;
        }
      if (f.scaled) { if (h) h->Scale(1.0/3.0); else hn->Scale(1.0/3.0); }
      }
    double bins = inRangeBins(c)*f.nHistograms;
    std::string variant = f.kind == "Dsparse" ? "THnSparseD" : (c.nBins.size() == 2 ? "TH2D" : "THnD");
    std::string path = tmpDir() + "bench_" + f.name + "_" + variant + ".root";
    double tWrite = Bench::bestTime(3, []{}, [&]
      {
      std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "RECREATE"));
      for (auto & h : histograms) h->Write();
      file->Close();
      });
    double bytes = Bench::fileBytes(path);
    double tRead = Bench::bestTime(3, []{}, [&]
      {
      std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
      TIter next(file->GetListOfKeys());
      while (TKey * key = (TKey*)next()) { TObject * o = key->ReadObj(); gSink = gSink + 1; delete o; }
      file->Close();
      });
    double tList = Bench::bestTime(3, []{}, [&]
      {
      std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
      gSink = gSink + file->GetListOfKeys()->GetSize();
      file->Close();
      });
    Bench::report("file", kPackage, f.name, variant, "bytes_per_bin", bytes/bins, "B");
    Bench::report("file", kPackage, f.name, variant, "file_size", bytes/1e6, "MB");
    Bench::report("file", kPackage, f.name, variant, "write_time", 1e3*tWrite, "ms");
    Bench::report("file", kPackage, f.name, variant, "read_time", 1e3*tRead, "ms");
    Bench::report("file", kPackage, f.name, variant, "list_time", 1e3*tList, "ms");
    std::remove(path.c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Fits
// ---------------------------------------------------------------------------------------------------------------------
template <class Run>
double timeFits(int repeats, Run run)
{
  std::vector<double> times;
  for (int r=0; r<repeats; r++) { double t0 = Bench::now(); run(); times.push_back(Bench::now() - t0); }
  return Bench::median(times);
}

bool minimizerAvailable(const char * type, const char * algorithm)
{
  std::unique_ptr<ROOT::Math::Minimizer> m(ROOT::Math::Factory::CreateMinimizer(type, algorithm));
  return m != nullptr;
}

//! @brief The chi square of the 1D model over the bins of a histogram (empty bins left out, as TH1::Fit does), for
//! Minuit2 used without TH1::Fit (through ROOT::Math::Minimizer, whose interface is stable across ROOT versions).
class Chi2
{
public:
  explicit Chi2(const TH1D & h)
  {
  for (int i=1; i<=h.GetNbinsX(); i++)
    if (h.GetBinError(i) > 0) { _x.push_back(h.GetBinCenter(i)); _y.push_back(h.GetBinContent(i)); _e.push_back(h.GetBinError(i)); }
  }
  double operator()(const double * p) const
  {
  double chi2 = 0;
  for (std::size_t k=0; k<_x.size(); k++)
    {
    double u = (_x[k]-p[1])/p[2];
    double r = (_y[k] - (p[0]*std::exp(-0.5*u*u) + p[3] + p[4]*_x[k]))/_e[k];
    chi2 += r*r;
    }
  return chi2;
  }
  int nPoints() const { return int(_x.size()); }
private:
  std::vector<double> _x, _y, _e;
};

void reportRootFit(const std::string & name, const std::string & variant, double t, TFitResultPtr r, int nPar)
{
  std::vector<double> values, errors;
  for (int k=0; k<nPar; k++) { values.push_back(r->Parameter(k)); errors.push_back(r->ParError(k)); }
  Bench::reportFit(kPackage, name, variant, t, r->IsValid(), values, errors, r->Chi2(), int(r->Ndf()));
}

void benchFit()
{
  // ---- 1D: Gaussian + linear, 100 bins
  TH1D h1("fit1D", "fit1D", 100, -5.0, 5.0);
  std::vector<long> counts = Bench::fit1DCounts();
  for (int i=0; i<100; i++) { h1.SetBinContent(i+1, double(counts[i])); h1.SetBinError(i+1, std::sqrt(double(counts[i]))); }
  h1.SetEntries(1.0);   // any: TH1::Fit uses the contents and errors
  std::vector<double> start = Bench::fit1DStart();
  TF1 f1("f1", "[0]*exp(-0.5*((x-[1])/[2])^2)+[3]+[4]*x", -5.0, 5.0);
  struct Variant { std::string name; const char * type; const char * algorithm; const char * options; int repeats; };
  std::vector<Variant> variants = {
    { "chi2_Minuit2_Migrad",  "Minuit2", "Migrad",   "Q N S 0",   200 },
    { "chi2_Minuit_Migrad",   "Minuit",  "Migrad",   "Q N S 0",   200 },
    { "chi2_Fumili2",         "Minuit2", "Fumili2",  "Q N S 0",   200 },
    { "chi2_GSL_LM",          "GSLMultiFit", "",     "Q N S 0",   200 },
    { "poisson_Minuit2",      "Minuit2", "Migrad",   "Q N S 0 L", 200 },
    { "chi2_Minuit2_Minos",   "Minuit2", "Migrad",   "Q N S 0 E", 50 },
  };
  for (const Variant & v : variants)
    {
    if (!minimizerAvailable(v.type, v.algorithm)) { Bench::report("fit", kPackage, "gauss_linear_1d", v.name, "available", 0, "bool"); continue; }
    ROOT::Math::MinimizerOptions::SetDefaultMinimizer(v.type, v.algorithm);
    TFitResultPtr r;
    double t = timeFits(v.repeats, [&]
      {
      f1.SetParameters(start.data());
      r = h1.Fit(&f1, v.options);
      });
    reportRootFit("gauss_linear_1d", v.name, t, r, 5);
    }
  // Minuit2 used without TH1::Fit: Migrad (and Hesse) on a hand-written chi square
  if (minimizerAvailable("Minuit2", "Migrad"))
  {
    Chi2 chi2(h1);
    ROOT::Math::Functor function([&chi2](const double * p) { return chi2(p); }, 5);
    std::vector<double> values(5), errors(5);
    double minimum = 0;
    bool valid = false;
    double t = timeFits(200, [&]
      {
      std::unique_ptr<ROOT::Math::Minimizer> m(ROOT::Math::Factory::CreateMinimizer("Minuit2", "Migrad"));
      m->SetFunction(function);
      m->SetErrorDef(1.0);
      m->SetPrintLevel(0);
      const char * names[] = { "a", "m", "s", "c0", "c1" };
      for (int k=0; k<5; k++) m->SetVariable(k, names[k], start[k], 0.1*std::max(1.0, std::fabs(start[k])));
      valid = m->Minimize();
      m->Hesse();
      for (int k=0; k<5; k++) { values[k] = m->X()[k]; errors[k] = m->Errors()[k]; }
      minimum = m->MinValue();
      });
    Bench::reportFit(kPackage, "gauss_linear_1d", "chi2_Minuit2_direct", t, valid, values, errors, minimum, chi2.nPoints()-5);
  }

  // ---- 2D: correlated Gaussian, 40x40 bins
  TH2D h2("fit2D", "fit2D", 40, -5.0, 5.0, 40, -5.0, 5.0);
  std::vector<long> counts2 = Bench::fit2DCounts();
  for (int j=0; j<40; j++)
    for (int i=0; i<40; i++)
      {
      double n = double(counts2[i + 40*j]);
      h2.SetBinContent(i+1, j+1, n);
      h2.SetBinError(i+1, j+1, std::sqrt(n));
      }
  h2.SetEntries(1.0);
  std::vector<double> start2 = Bench::fit2DStart();
  TF2 f2("f2", "[0]*exp(-(((x-[1])/[3])^2 - 2*[5]*((x-[1])/[3])*((y-[2])/[4]) + ((y-[2])/[4])^2)/(2*(1-[5]^2)))", -5, 5, -5, 5);
  std::vector<Variant> variants2 = {
    { "chi2_Minuit2_Migrad", "Minuit2", "Migrad", "Q N S 0",   100 },
    { "chi2_Minuit_Migrad",  "Minuit",  "Migrad", "Q N S 0",   100 },
    { "chi2_GSL_LM",         "GSLMultiFit", "",   "Q N S 0",   100 },
    { "poisson_Minuit2",     "Minuit2", "Migrad", "Q N S 0 L", 100 },
  };
  for (const Variant & v : variants2)
    {
    if (!minimizerAvailable(v.type, v.algorithm)) { Bench::report("fit", kPackage, "gauss_2d", v.name, "available", 0, "bool"); continue; }
    ROOT::Math::MinimizerOptions::SetDefaultMinimizer(v.type, v.algorithm);
    TFitResultPtr r;
    double t = timeFits(v.repeats, [&]
      {
      f2.SetParameters(start2.data());
      r = h2.Fit(&f2, v.options);
      });
    reportRootFit("gauss_2d", v.name, t, r, 6);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Sizes of the objects
// ---------------------------------------------------------------------------------------------------------------------
void benchObjects()
{
  Bench::report("objects", kPackage, "TObject", "", "sizeof", sizeof(TObject), "B");
  Bench::report("objects", kPackage, "TNamed", "", "sizeof", sizeof(TNamed), "B");
  Bench::report("objects", kPackage, "TH1", "", "sizeof", sizeof(TH1), "B");
  Bench::report("objects", kPackage, "TH1D", "", "sizeof", sizeof(TH1D), "B");
  Bench::report("objects", kPackage, "TH2D", "", "sizeof", sizeof(TH2D), "B");
  Bench::report("objects", kPackage, "TH3D", "", "sizeof", sizeof(TH3D), "B");
  Bench::report("objects", kPackage, "THnD", "", "sizeof", sizeof(THnD), "B");
  Bench::report("objects", kPackage, "TF1", "", "sizeof", sizeof(TF1), "B");
  double before = Bench::residentBytes();
  std::vector<std::unique_ptr<TH1D>> keep;
  for (int k=0; k<20000; k++)
    {
    std::string name = "h" + std::to_string(k);
    keep.emplace_back(new TH1D(name.c_str(), "h", 100, 0.0, 1.0));
    keep.back()->Fill(0.5);
    }
  Bench::report("objects", kPackage, "TH1D_1d_100_bins", "double", "bytes_each", (Bench::residentBytes()-before)/20000.0, "B");
  Bench::report("objects", kPackage, "version", gROOT->GetVersion(), "version", gROOT->GetVersionInt(), "");
}
} // namespace

int main(int argc, char ** argv)
{
  TH1::AddDirectory(false);
  gROOT->SetBatch(true);
  if (argc == 3 && std::string(argv[1]) == "memory-one") { benchMemoryOne(std::atoi(argv[2])); return 0; }
  if (Bench::wanted(argc, argv, "objects")) benchObjects();
  if (Bench::wanted(argc, argv, "fill"))    benchFill();
  if (Bench::wanted(argc, argv, "memory"))  benchMemory(argv[0]);
  if (Bench::wanted(argc, argv, "file"))    benchFile();
  if (Bench::wanted(argc, argv, "fit"))     benchFit();
  return 0;
}
