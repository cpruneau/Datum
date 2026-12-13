/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * *********************************************************************/
//! @file BenchCommon.hpp
//! @brief What the benchmark programs of Datum and of ROOT share: the random numbers (so both fill and fit exactly the
//! same data), the clock, the resident memory of the process and the output (CSV lines).
//!
//! Header only, standard C++17: it depends on neither Datum nor ROOT.
//!
//! Output: one CSV line per measurement, written to standard output,
//!   section,package,case,variant,metric,value,unit
//! e.g. fill,Datum,h2_100x100,float,time_per_fill,3.1,ns
//!
#ifndef DATUM_BENCH_COMMON_HPP
#define DATUM_BENCH_COMMON_HPP

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#if defined(__APPLE__)
#include <mach/mach.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace Bench
{

//! @brief Random numbers of the benchmarks: xoshiro256** seeded by splitmix64. Both programs draw the same sequence.
class Random
{
public:
  explicit Random(std::uint64_t seed=20261126ULL)
  {
  for (int k=0; k<4; k++)
    {
    seed += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = seed;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    _s[k] = z ^ (z >> 31);
    }
  }
  //! @brief Next 64 random bits.
  std::uint64_t next()
  {
  const std::uint64_t result = rotl(_s[1]*5, 7)*9;
  const std::uint64_t t = _s[1] << 17;
  _s[2] ^= _s[0]; _s[3] ^= _s[1]; _s[1] ^= _s[2]; _s[0] ^= _s[3];
  _s[2] ^= t; _s[3] = rotl(_s[3], 45);
  return result;
  }
  //! @brief Uniform in [0,1).
  double uniform() { return double(next() >> 11)*0x1.0p-53; }
  //! @brief Uniform in [a,b).
  double uniform(double a, double b) { return a + (b-a)*uniform(); }
  //! @brief Standard normal (Box-Muller, the second value kept for the next call).
  double gauss()
  {
  if (_hasSpare) { _hasSpare = false; return _spare; }
  double u1 = uniform(), u2 = uniform();
  if (u1 < 1e-300) u1 = 1e-300;
  double r = std::sqrt(-2.0*std::log(u1)), a = 6.283185307179586*u2;
  _spare = r*std::sin(a); _hasSpare = true;
  return r*std::cos(a);
  }
  //! @brief Poisson deviate (inversion for small means, normal approximation above 500).
  long poisson(double mean)
  {
  if (mean <= 0) return 0;
  if (mean > 500) { long n = std::lround(mean + std::sqrt(mean)*gauss()); return n < 0 ? 0 : n; }
  double l = std::exp(-mean), p = 1.0; long n = -1;
  do { n++; p *= uniform(); } while (p > l);
  return n;
  }
private:
  static std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
  std::uint64_t _s[4];
  bool _hasSpare = false;
  double _spare = 0;
};

//! @brief Seconds since an arbitrary origin (steady clock).
inline double now()
{
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

//! @brief Smallest time (seconds) of `repeats` runs of `work`, `prepare` being called (not timed) before each run.
//! The smallest time is the least disturbed by the rest of the system.
inline double bestTime(int repeats, const std::function<void()> & prepare, const std::function<void()> & work)
{
  double best = 1e300;
  for (int r=0; r<repeats; r++)
    {
    prepare();
    double t0 = now();
    work();
    double t = now() - t0;
    if (t < best) best = t;
    }
  return best;
}

//! @brief Median of a vector of times (copied).
inline double median(std::vector<double> v)
{
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  std::size_t n = v.size();
  return n % 2 ? v[n/2] : 0.5*(v[n/2-1] + v[n/2]);
}

//! @brief Resident memory of the process, in bytes (0 if not known on this system).
inline double residentBytes()
{
#if defined(__APPLE__)
  mach_task_basic_info_data_t info;
  mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS) return 0;
  return double(info.resident_size);
#elif defined(__linux__)
  long pages = 0, resident = 0;
  FILE * f = std::fopen("/proc/self/statm", "r");
  if (!f) return 0;
  if (std::fscanf(f, "%ld %ld", &pages, &resident) != 2) resident = 0;
  std::fclose(f);
  return double(resident)*double(sysconf(_SC_PAGESIZE));
#else
  return 0;
#endif
}

//! @brief Size of a file in bytes (-1 if it cannot be read).
inline double fileBytes(const std::string & path)
{
  FILE * f = std::fopen(path.c_str(), "rb");
  if (!f) return -1;
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);
  std::fclose(f);
  return double(n);
}

//! @brief Write one result line: section,package,case,variant,metric,value,unit.
inline void report(const std::string & section, const std::string & package, const std::string & name,
                   const std::string & variant, const std::string & metric, double value, const std::string & unit)
{
  std::printf("%s,%s,%s,%s,%s,%.6g,%s\n", section.c_str(), package.c_str(), name.c_str(), variant.c_str(),
              metric.c_str(), value, unit.c_str());
  std::fflush(stdout);
}

//! @brief Whether a section is requested on the command line (no argument: all).
inline bool wanted(int argc, char ** argv, const char * section)
{
  if (argc < 2) return true;
  for (int k=1; k<argc; k++) if (std::string(argv[k]) == section || std::string(argv[k]) == "all") return true;
  return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// The workloads, identical for Datum and ROOT
// ---------------------------------------------------------------------------------------------------------------------

//! @brief A histogram filling case: binning (up to 4 axes, regular) and the number of fills.
struct FillCase
{
  std::string name;                 //!< e.g. h2_100x100
  std::vector<int> nBins;           //!< bins of each axis
  std::vector<double> low, high;    //!< ranges of the axes
  long nFills;                      //!< fills per run
};

//! @brief The filling cases: 1D small and large, 2D, 3D, and a 4D pair histogram (eta1,phi1,eta2,phi2).
inline std::vector<FillCase> fillCases()
{
  const double twoPi = 6.283185307179586;
  return {
    { "h1_100",       {100},             {-5.0},               {5.0},                 20000000 },
    { "h1_10000",     {10000},           {-5.0},               {5.0},                 20000000 },
    { "h2_100x100",   {100,100},         {-5.0,-5.0},          {5.0,5.0},             10000000 },
    { "h3_50x50x50",  {50,50,50},        {-5.0,-5.0,-5.0},     {5.0,5.0,5.0},         10000000 },
    { "h4_20x36x20x36", {20,36,20,36},   {-1.0,0.0,-1.0,0.0},  {1.0,twoPi,1.0,twoPi}, 10000000 },
  };
}

//! @brief Coordinates of the fills of a case, axis by axis (Gaussian, 1.5 standard deviations across the range, so
//! some fall outside), and weights (uniform in [0.5,1.5)). Drawn before timing: random numbers are not timed.
inline void fillData(const FillCase & c, std::vector<std::vector<double>> & x, std::vector<double> & w)
{
  Random r(1234567 + c.nBins.size());
  std::size_t n = std::min<long>(c.nFills, 4000000);    // a stream of 4 million points, replayed
  x.assign(c.nBins.size(), std::vector<double>(n));
  w.resize(n);
  for (std::size_t i=0; i<n; i++)
    {
    for (std::size_t a=0; a<c.nBins.size(); a++)
      {
      double center = 0.5*(c.low[a]+c.high[a]), width = (c.high[a]-c.low[a])/3.0;
      x[a][i] = center + width*0.5*r.gauss();
      }
    w[i] = r.uniform(0.5, 1.5);
    }
}

//! @brief Bin contents of the 1D fit: a Gaussian peak (amplitude 2000, mean 0.3, width 0.8) on a linear background
//! (200 + 10 x), 100 bins in [-5,5], Poisson fluctuations. Same numbers in both programs.
inline std::vector<long> fit1DCounts(std::uint64_t seed=99)
{
  Random r(seed);
  std::vector<long> counts(100);
  for (int i=0; i<100; i++)
    {
    double x = -5.0 + 0.1*(i+0.5);
    double mu = 2000.0*std::exp(-0.5*std::pow((x-0.3)/0.8, 2)) + 200.0 + 10.0*x;
    counts[i] = r.poisson(mu);
    }
  return counts;
}
//! @brief True parameters of the 1D fit: amplitude, mean, width, c0, c1.
inline std::vector<double> fit1DTruth() { return { 2000.0, 0.3, 0.8, 200.0, 10.0 }; }
//! @brief Starting values of the 1D fit (deliberately off).
inline std::vector<double> fit1DStart() { return { 1500.0, 0.0, 1.2, 150.0, 0.0 }; }

//! @brief Bin contents of the 2D fit: a correlated Gaussian (amplitude 300, means 0.3 and -0.2, widths 0.8 and 1.2,
//! correlation 0.5), 40x40 bins in [-5,5]^2, Poisson fluctuations.
inline std::vector<long> fit2DCounts(std::uint64_t seed=77)
{
  Random r(seed);
  std::vector<long> counts(40*40);
  for (int j=0; j<40; j++)
    for (int i=0; i<40; i++)
      {
      double x = -5.0 + 0.25*(i+0.5), y = -5.0 + 0.25*(j+0.5);
      double u = (x-0.3)/0.8, v = (y+0.2)/1.2, rho = 0.5;
      double mu = 300.0*std::exp(-(u*u - 2*rho*u*v + v*v)/(2*(1-rho*rho)));
      counts[i + 40*j] = r.poisson(mu);
      }
  return counts;
}
//! @brief True parameters of the 2D fit: amplitude, mean x, mean y, width x, width y, correlation.
inline std::vector<double> fit2DTruth() { return { 300.0, 0.3, -0.2, 0.8, 1.2, 0.5 }; }
//! @brief Starting values of the 2D fit.
inline std::vector<double> fit2DStart() { return { 200.0, 0.0, 0.0, 1.0, 1.0, 0.0 }; }

//! @brief Report a fit: time per fit, and each parameter (value, error) and the chi square and degrees of freedom.
inline void reportFit(const std::string & package, const std::string & name, const std::string & variant,
                      double seconds, bool converged, const std::vector<double> & values,
                      const std::vector<double> & errors, double chi2, int ndf)
{
  report("fit", package, name, variant, "time_per_fit", seconds*1e3, "ms");
  report("fit", package, name, variant, "converged", converged ? 1 : 0, "bool");
  for (std::size_t k=0; k<values.size(); k++)
    {
    report("fit", package, name, variant, "p" + std::to_string(k), values[k], "");
    report("fit", package, name, variant, "e" + std::to_string(k), k < errors.size() ? errors[k] : 0, "");
    }
  report("fit", package, name, variant, "chi2", chi2, "");
  report("fit", package, name, variant, "ndf", ndf, "");
}

} // namespace Bench

#endif
