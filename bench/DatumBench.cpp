/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * *********************************************************************/
//! @file DatumBench.cpp
//! @brief Benchmarks of Datum, the counterpart of RootBench.cpp: filling histograms, memory per bin, files (size,
//! writing, reading), fits, and the sizes of the objects.
//!
//!   DatumBench [fill] [memory] [file] [fit] [objects]      (no argument: all)
//!
//! Writes CSV lines (see BenchCommon.hpp) to standard output. The files of the "file" section are written in the
//! directory given by the environment variable BENCH_TMP (default: the current directory) and removed afterwards.
//!
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "BenchCommon.hpp"
#include "DataPoints.hpp"
#include "DatumFile.hpp"
#include "ExtremumSearch.hpp"
#include "BayesianFitter.hpp"
#include "Fitter.hpp"
#include "Folder.hpp"
#include "Histogram.hpp"
#include "Linear.hpp"
#include "Normal.hpp"
#include "Normal2D.hpp"
#include "Object.hpp"
#include "ParameterizedComposite.hpp"
#include "Partition.hpp"

using namespace Datum;
using namespace Datum::MATH;

namespace
{
const char * kPackage = "Datum";
volatile double gSink = 0;   // keeps the compiler from dropping the work

std::string tmpDir()
{
  const char * d = std::getenv("BENCH_TMP");
  std::string dir = d ? d : ".";
  if (!dir.empty() && dir.back() != '/') dir += "/";
  return dir;
}

//! @brief An empty histogram of a filling case (any rank: ranks above 3 through a Partition).
Histogram * makeHistogram(const Bench::FillCase & c, const std::string & name, Histogram::Precision precision)
{
  Histogram * h = nullptr;
  switch (c.nBins.size())
    {
    case 1: h = new Histogram(name, name, c.nBins[0], c.low[0], c.high[0]); break;
    case 2: h = new Histogram(name, name, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1]); break;
    case 3: h = new Histogram(name, name, c.nBins[0], c.low[0], c.high[0], c.nBins[1], c.low[1], c.high[1],
                              c.nBins[2], c.low[2], c.high[2]); break;
    default:
      {
      Partition p;
      for (std::size_t a=0; a<c.nBins.size(); a++) p.addDimension(c.nBins[a], float(c.low[a]), float(c.high[a]), "x" + std::to_string(a));
      h = new Histogram(p);
      h->setName(name);
      }
    }
  h->setPrecision(precision);
  return h;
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
    for (Histogram::Precision precision : { Histogram::kFloat, Histogram::kDouble })
      for (bool weighted : { false, true })
        {
        std::unique_ptr<Histogram> h(makeHistogram(c, c.name, precision));
        std::vector<double> point(rank);
        double t = Bench::bestTime(3, [&]{ h->reset(); }, [&]
          {
          std::size_t j = 0;
          for (long i=0; i<c.nFills; i++)
            {
            double weight = weighted ? w[j] : 1.0;
            switch (rank)
              {
              case 1: h->fill(x[0][j], weight); break;
              case 2: h->fill(x[0][j], x[1][j], weight); break;
              case 3: h->fill(x[0][j], x[1][j], x[2][j], weight); break;
              default:
                for (int a=0; a<rank; a++) point[a] = x[a][j];
                h->fill(point, weight);
              }
            if (++j == n) j = 0;
            }
          });
        gSink = gSink + h->binValueAtGlobal(h->size()/2);
        std::string variant = std::string(precision == Histogram::kFloat ? "float" : "double") + (weighted ? "_weighted" : "_unit");
        Bench::report("fill", kPackage, c.name, variant, "time_per_fill", 1e9*t/double(c.nFills), "ns");
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Memory per bin: resident memory taken by many histograms, divided by their bins. Each case runs in a process of its
// own (this program started again with "memory-one <case> <precision>"), before any other allocation: in a process
// that has freed memory, new histograms reuse it and the resident memory does not grow.
// ---------------------------------------------------------------------------------------------------------------------
struct MemoryCase { int caseIndex; int copies; };
const std::vector<MemoryCase> kMemoryCases = { { 2, 400 }, { 4, 8 } };   // 2D 100x100 (4 million bins), 4D (4.1 million)

void benchMemoryOne(int index, Histogram::Precision precision)
{
  const MemoryCase & m = kMemoryCases.at(index);
  const Bench::FillCase c = Bench::fillCases()[m.caseIndex];
  std::vector<std::unique_ptr<Histogram>> keep;
  keep.reserve(m.copies);
  double bins = 0, arrays = 0;
  double before = Bench::residentBytes();
  for (int k=0; k<m.copies; k++)
    {
    keep.emplace_back(makeHistogram(c, c.name + "_" + std::to_string(k), precision));
    keep.back()->fill(std::vector<double>(c.nBins.size(), 0.01), 1.0);
    bins += double(keep.back()->size());
    // the bin arrays: a 32-bit count, an average and its uncertainty per bin
    arrays += double(keep.back()->size())*(sizeof(Histogram::Count) + 2.0*(precision == Histogram::kFloat ? sizeof(float) : sizeof(double)));
    }
  double after = Bench::residentBytes();
  std::string variant = precision == Histogram::kFloat ? "float" : "double";
  Bench::report("memory", kPackage, c.name, variant, "bytes_per_bin", (after-before)/bins, "B");
  Bench::report("memory", kPackage, c.name, variant, "bytes_per_bin_arrays", arrays/bins, "B");
}

void benchMemory(const char * self)
{
  for (std::size_t i=0; i<kMemoryCases.size(); i++)
    for (const char * precision : { "float", "double" })
      {
      std::string command = std::string("\"") + self + "\" memory-one " + std::to_string(i) + " " + precision;
      FILE * p = popen(command.c_str(), "r");
      if (!p) { std::fprintf(stderr, "DatumBench: cannot run %s\n", command.c_str()); continue; }
      char line[512];
      while (std::fgets(line, sizeof(line), p)) std::fputs(line, stdout);
      pclose(p);
      }
}

// ---------------------------------------------------------------------------------------------------------------------
// Files: size, writing, reading (all objects, and lazily: the list of the objects only)
// ---------------------------------------------------------------------------------------------------------------------
struct FileCase
{
  std::string name;
  int caseIndex;        // in fillCases()
  int nHistograms;
  long fillsEach;
  bool weighted;
  bool scaled;          // scaled after filling (e.g. normalized per event): no longer counts
};

std::vector<FileCase> fileCases()
{
  return {
    { "counts_2d",   2, 100, 100000,  false, false },
    { "weighted_2d", 2, 100, 100000,  true,  false },
    { "scaled_2d",   2, 100, 100000,  false, true  },
    { "counts_4d",   4,   4, 2000000, false, false },
    { "scaled_4d",   4,   4, 2000000, false, true  },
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
    std::vector<std::unique_ptr<Histogram>> histograms;
    double bins = 0;
    std::size_t j = 0;
    for (int k=0; k<f.nHistograms; k++)
      {
      histograms.emplace_back(makeHistogram(c, "h" + std::to_string(k), f.scaled ? Histogram::kDouble : Histogram::kFloat));
      Histogram & h = *histograms.back();
      std::vector<double> point(c.nBins.size());
      for (long i=0; i<f.fillsEach; i++)
        {
        for (std::size_t a=0; a<point.size(); a++) point[a] = x[a][j];
        h.fill(point, f.weighted ? w[j] : 1.0);
        if (++j == w.size()) j = 0;
        }
      if (f.scaled) h.scale(1.0/3.0);
      bins += double(h.size());
      }
    std::string path = tmpDir() + "bench_" + f.name + ".datum";
    double tWrite = Bench::bestTime(3, []{}, [&]
      {
      DatumFile file(path, File::kWriteOnly);
      Folder * folder = file.addFolder("results");
      for (auto & h : histograms) folder->add(new Histogram(*h), h->name());
      file.write();
      });
    double bytes = Bench::fileBytes(path);
    double tRead = Bench::bestTime(3, []{}, [&]
      {
      DatumFile file(path, File::kReadOnly);
      file.read();
      const Histogram * h = file.get<Histogram>("results/h0");
      gSink = gSink + (h ? h->binValueAtGlobal(0) : 0.0);
      });
    double tList = Bench::bestTime(3, []{}, [&]
      {
      DatumFile file(path, File::kReadOnly);
      file.load(File::Loading::kLazy);
      gSink = gSink + double(file.paths().size());
      });
    // the copy made for writing is not counted: the time of making it is measured once and subtracted
    double tCopy = Bench::bestTime(3, []{}, [&]
      {
      std::vector<std::unique_ptr<Histogram>> copies;
      for (auto & h : histograms) copies.emplace_back(new Histogram(*h));
      });
    Bench::report("file", kPackage, f.name, "default", "bytes_per_bin", bytes/bins, "B");
    Bench::report("file", kPackage, f.name, "default", "file_size", bytes/1e6, "MB");
    Bench::report("file", kPackage, f.name, "default", "write_time", 1e3*std::max(0.0, tWrite - tCopy), "ms");
    Bench::report("file", kPackage, f.name, "default", "read_time", 1e3*tRead, "ms");
    Bench::report("file", kPackage, f.name, "default", "list_time", 1e3*tList, "ms");
    std::remove(path.c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Fits
// ---------------------------------------------------------------------------------------------------------------------
//! @brief A histogram holding the given counts (uncertainty sqrt(n); empty bins left empty).
void setCounts(Histogram & h, const std::vector<long> & counts)
{
  for (unsigned int k=0; k<counts.size(); k++)
    if (counts[k] > 0) h.setBinAtGlobal(k, counts[k], double(counts[k]), std::sqrt(double(counts[k])));
}

//! @brief Gaussian + linear background (5 parameters), with limits for the global search and the Bayesian fit.
ParameterizedComposite model1D()
{
  ParameterizedComposite m;
  m.add("signal", Normal(1.0, 0.0, 1.0));
  m.add("background", Linear(0.0, 0.0));
  m.setParameterValues(Bench::fit1DStart());
  m.setParameterLimits(0, 0.0, 10000.0);
  m.setParameterLimits(1, -3.0, 3.0);
  m.setParameterLimits(2, 0.05, 5.0);
  m.setParameterLimits(3, -1000.0, 2000.0);
  m.setParameterLimits(4, -200.0, 200.0);
  return m;
}

//! @brief Time per fit (median of `repeats` fits from the same starting values) and the result of the last one.
template <class Run>
double timeFits(int repeats, Run run)
{
  std::vector<double> times;
  for (int r=0; r<repeats; r++) { double t0 = Bench::now(); run(); times.push_back(Bench::now() - t0); }
  return Bench::median(times);
}

void benchFit()
{
  // ---- 1D: Gaussian + linear, 100 bins
  Histogram h1("fit1D", "fit1D", 100, -5.0, 5.0);
  h1.setPrecision(Histogram::kDouble);
  setCounts(h1, Bench::fit1DCounts());
  struct Variant { const char * name; Fitter::Statistic statistic; bool search; int repeats; };
  for (Variant v : { Variant{ "chi2_LM", Fitter::kChiSquare, false, 200 }, Variant{ "poisson_LM", Fitter::kPoisson, false, 200 },
                     Variant{ "chi2_DE+LM", Fitter::kChiSquare, true, 10 } })
    {
    FitResult result;
    double t = timeFits(v.repeats, [&]
      {
      ParameterizedComposite m = model1D();
      Fitter fitter(m, h1, v.statistic);
      if (v.search)
        {
        fitter.setMethod(Fitter::kSearch);
        fitter.search().setMethod(ExtremumSearch::kDifferentialEvolution);
        }
      result = fitter.fit();
      });
    Bench::reportFit(kPackage, "gauss_linear_1d", v.name, t, result.converged, result.values, result.errors,
                     result.chiSquare, result.nDegreesOfFreedom);
    }
  // Bayesian fit (MCMC): posterior means and standard deviations
  {
    BayesianResult result;
    double t = timeFits(3, [&]
      {
      ParameterizedComposite m = model1D();
      BayesianFitter bayes(m, h1);
      bayes.sampler().setChains(4);
      bayes.sampler().setBurnIn(2000);
      bayes.sampler().setSamples(5000);
      bayes.sampler().setSeed(12345);
      bayes.setStartFromFit(true);
      result = bayes.sample();
      });
    Bench::reportFit(kPackage, "gauss_linear_1d", "bayes_MCMC_4x5000", t, result.valid, result.means,
                     result.standardDeviations, 0, 0);
  }

  // ---- 2D: correlated Gaussian, 40x40 bins
  Histogram h2("fit2D", "fit2D", 40, -5.0, 5.0, 40, -5.0, 5.0);
  h2.setPrecision(Histogram::kDouble);
  setCounts(h2, Bench::fit2DCounts());
  for (Variant v : { Variant{ "chi2_LM", Fitter::kChiSquare, false, 100 }, Variant{ "poisson_LM", Fitter::kPoisson, false, 100 } })
    {
    FitResult result;
    double t = timeFits(v.repeats, [&]
      {
      Normal2D m;
      m.setParameterValues(Bench::fit2DStart());
      Fitter fitter(m, h2, v.statistic);
      result = fitter.fit();
      });
    Bench::reportFit(kPackage, "gauss_2d", v.name, t, result.converged, result.values, result.errors,
                     result.chiSquare, result.nDegreesOfFreedom);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Sizes of the objects (the object model)
// ---------------------------------------------------------------------------------------------------------------------
void benchObjects()
{
  Bench::report("objects", kPackage, "Object", "", "sizeof", sizeof(Object), "B");
  Bench::report("objects", kPackage, "Partition", "", "sizeof", sizeof(Partition), "B");
  Bench::report("objects", kPackage, "DataPoints", "", "sizeof", sizeof(DataPoints), "B");
  Bench::report("objects", kPackage, "Histogram", "", "sizeof", sizeof(Histogram), "B");
  Bench::report("objects", kPackage, "Normal", "", "sizeof", sizeof(Normal), "B");
  // an empty 1D histogram of 100 bins: the object and its arrays
  double before = Bench::residentBytes();
  std::vector<std::unique_ptr<Histogram>> keep;
  for (int k=0; k<20000; k++) { keep.emplace_back(new Histogram("h" + std::to_string(k), "h", 100, 0.0, 1.0)); keep.back()->fill(0.5); }
  Bench::report("objects", kPackage, "Histogram_1d_100_bins", "float", "bytes_each", (Bench::residentBytes()-before)/20000.0, "B");
}
} // namespace

int main(int argc, char ** argv)
{
  try
    {
    if (argc == 4 && std::string(argv[1]) == "memory-one")
      {
      benchMemoryOne(std::atoi(argv[2]), std::string(argv[3]) == "double" ? Histogram::kDouble : Histogram::kFloat);
      return 0;
      }
    if (Bench::wanted(argc, argv, "objects")) benchObjects();
    if (Bench::wanted(argc, argv, "fill"))    benchFill();
    if (Bench::wanted(argc, argv, "memory"))  benchMemory(argv[0]);
    if (Bench::wanted(argc, argv, "file"))    benchFile();
    if (Bench::wanted(argc, argv, "fit"))     benchFit();
    }
  catch (const std::exception & e) { std::fprintf(stderr, "DatumBench: %s\n", e.what()); return 1; }
  catch (...) { std::fprintf(stderr, "DatumBench: unknown exception\n"); return 1; }
  return 0;
}
