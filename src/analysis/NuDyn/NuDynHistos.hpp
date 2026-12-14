/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#ifndef DATUM__NuDynHistos
#define DATUM__NuDynHistos
#include "HistogramFolder.hpp"
#include "DerivedCalculator.hpp"
#include "ParticleFilter.hpp"

namespace Datum
{


//!
//! @brief Multiplicity moments of two particle selections (1 and 2) as a function of an event variable: profiles of
//! the first-order moments f1_1, f1_2 and of the second-order factorial moments f2_11 = n1(n1-1), f2_12 = n1 n2,
//! f2_22 = n2(n2-1), the distribution of the event variable, and profiles of the moments (MATH::MomentsProfile) of
//! n1, n2 and of the net multiplicity n1 - n2, from which the derived stage computes their cumulants of orders 1 to 4
//! (k-statistics) and the ratios K2/K1, K3/K2 and K4/K2.
//!
//! Calculate lowest moments up to order 4
//! The calculation is carried out for N distinct types (species) of particles (N distinct filters)
//!
//! Let the species be: a, b, c, etc
//! First order moments:  f_1(a), f_1(b), f_1(c), etc
//! Second order moments: f_2(a,a), f_2(a,b), f_2(a,c), .., f_2(b,b), f_2(b,c), etc
//! Third order moments: f_3(a,a,a), f_3(a,a,b), f_3(a,a,c), f(a,a,d), f(a,b,b), etc
//! Fourth order moments: f_4(a,a,a,a), f_(a,a,a,b), f_4(a,a,b,b), etc
//!
//!// ================================================================================
// Naming convention
// ================================================================================
// fk_i     : factorial moments of order "k" for particle "i" (i.e., accepted by filter 1)
// Fk_i.j  : factorial cumulants of order "k" for particles "i, .., j" (i.e., accepted by filter i.j)
// rk_i     : ratio of factorial moments of order "k" for particle "i" (i.e., accepted by filter 1)
//            to product of f1_i
//




class NuDynHistos : public HistogramFolder
{
public:

  //! @brief Default constructor.
  NuDynHistos();
  //! @brief Copy constructor. @param source group to copy
  NuDynHistos(const NuDynHistos & source);
  //! @brief Copy assignment. @param rhs group to copy @return this group
  NuDynHistos & operator=(const NuDynHistos & rhs);
  //! @brief Destructor.
  virtual ~NuDynHistos(){ }

  //!
  //! @brief Add the default event variable and binning (keys \<taskName\>:HISTOGRAM:evtName, evt_nbins, evt_min,
  //! evt_max) to a configuration: that of every task working on these histograms (NuDynAnalyzer,
  //! NuDynDerivedCalculator). @param configuration configuration @param taskName name of the task
  //!
  static void addDefaultConfiguration(Configuration & configuration, const String & taskName);
  //! @brief Name of the task computing the derived histograms of these folders (see DerivedCalculator). @return name
  static const char * derivedCalculatorName() { return "NuDynDerivedCalculator"; }
  //! @brief Default name of the analyzer task filling these folders. @return name
  static const char * analyzerName() { return "NuDynAnalyzer"; }
  //! @brief Read the event variable name and binning (\<taskName\>:\<objectType\>:evtName, evt_nbins, evt_min, evt_max).
  //! @param taskName name of the task @param objectType object type @param configuration configuration @param index index
  virtual void configure(const String & taskName,
                               const String & objectType,
                               const Configuration & configuration,
                               unsigned int index);
  //! @brief Create the histograms.
  virtual void create();
  //! @brief Load the base histograms from a folder of a file, and the derived histograms if the folder has them.
  //! @param inputFile folder @throws FileException if a base histogram is missing
  virtual void loadFrom(const Folder & inputFile);
  //! @brief Create the derived histograms, empty; see calculateDerived().
  virtual void createDerived();
  //! @brief Whether the derived histograms exist (created or loaded). @return true if they do
  bool hasDerived() const { return h_F2_11_evt!=nullptr; }
  //! @brief Whether the folder has the profiles of moments (files written before they were added do not).
  //! @return true if it has them
  bool hasMoments() const { return h_moments[0]!=nullptr; }
  //! @brief Names of the multiplicities whose cumulants are computed: "1", "2" and "net" (n1 - n2).
  static const char * const * momentNames();
  //! @brief Number of derived histograms of cumulants per multiplicity: K1 to K4, K2/K1, K3/K2, K4/K2.
  static constexpr int nCumulantHistograms = 7;
  //! @brief Load the derived histograms from a folder of a file, if it has all of them (they are there once a derived
  //! calculator computed them); otherwise none is loaded, and no exception is thrown. @param inputFile folder
  virtual void loadDerivedFrom(const Folder & inputFile);
  //! @brief The derived histograms (according to the fill options): the members pointing to them and their names,
  //! as createDerived() makes them. @return list
  HistogramList derivedHistograms();
  //! @brief Compute the derived histograms from the base histograms (createDerived() first).
  //! @throws Exception if the derived histograms were not created
  virtual void calculateDerived();
  //! @brief Fill the moments of an event. @param mult event variable @param n1_1 multiplicity of selection 1
  //! @param n1_2 multiplicity of selection 2 @param n2_11 n1(n1-1) @param n2_12 n1 n2 @param n2_22 n2(n2-1)
  virtual void fill(double mult, double n1_1, double n1_2, double n2_11, double n2_12, double n2_22);
  //! @brief Scale the histograms. @param factor factor
  virtual void scaleObject(double factor);


protected:

  //! @brief Copy the content of another group. @param source group to copy
  void cloneB(const NuDynHistos & source);


  //! Distribution of the event variable.
  Histogram * h_evt;
  //! Average multiplicity of selection 1 vs event variable.
  Profile* h_f1_1_evt;
  //! Average multiplicity of selection 2 vs event variable.
  Profile* h_f1_2_evt;
  //! Average of n1(n1-1) vs event variable.
  Profile* h_f2_11_evt;
  //! Average of n1 n2 vs event variable.
  Profile* h_f2_12_evt;
  //! Average of n2(n2-1) vs event variable.
  Profile* h_f2_22_evt;

  //! Moments of n1, n2 and n1 - n2 vs event variable (null when loaded from a file written without them).
  MomentsProfile * h_moments[3];
  //! Name of the event variable.
  String evtName;
  int evt_nbins;  ///< number of bins of the event variable axis
  double evt_min;  ///< lower edge of the event variable axis
  double evt_max;  ///< upper edge of the event variable axis



  // Derived histograms (createDerived(), calculateDerived(); computed by NuDynDerivedCalculator)
  //! Factorial cumulant F2 of selection 1 vs event variable.
  Histogram * h_F2_11_evt;
  //! Factorial cumulant F2 of selections 1 and 2 vs event variable.
  Histogram * h_F2_12_evt;
  //! Factorial cumulant F2 of selection 2 vs event variable.
  Histogram * h_F2_22_evt;
  //! R2 of selection 1 vs event variable.
  Histogram * h_R2_11_evt;
  //! R2 of selections 1 and 2 vs event variable.
  Histogram * h_R2_12_evt;
  //! R2 of selection 2 vs event variable.
  Histogram * h_R2_22_evt;
  //! nu_dyn vs event variable.
  Histogram * h_nudyn_evt;
  //! Cumulants vs event variable, for n1, n2 and n1 - n2: K1, K2, K3, K4, K2/K1, K3/K2, K4/K2.
  Histogram * h_cumulants[3][nCumulantHistograms];
  //! @brief Name of a histogram of cumulants. @param q multiplicity (0: 1, 1: 2, 2: net) @param c histogram (0 to 6)
  //! @return name
  String cumulantName(int q, int c) const;
  //! @brief Compute the cumulants of one multiplicity from its moments. @param q multiplicity (0, 1 or 2)
  void calculateCumulants(int q);

};


//!
//! @brief Derived histograms of the nu-dynamic analysis (second phase): DerivedCalculator with the folders NuDynHistos,
//! registered as the task class Datum::NuDynDerivedCalculator.
//!
using NuDynDerivedCalculator = DerivedCalculator<NuDynHistos,2>;

} // namespace Datum

#endif /* DATUM__NuDynHistos  */



