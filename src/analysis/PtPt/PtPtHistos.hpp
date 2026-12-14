/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#ifndef DATUM__PtPtHistos
#define DATUM__PtPtHistos
#include <array>
#include <vector>
#include "HistogramFolder.hpp"
#include "DerivedCalculator.hpp"
#include "ParticleFilter.hpp"
#include "Configuration.hpp"

namespace Datum
{

//!
//! @brief Event-by-event transverse-momentum correlators of orders 1 to 4, and multiplicity factorial moments, as
//! functions of an event variable.
//!
//! For an event with M accepted particles of weights w_i (1, or the inverse of their efficiency) and transverse momenta
//! p_i, the distinct n-tuples (i != j != k != l) are counted without nested loops, by inclusion-exclusion on the
//! power sums W_a = sum_i w_i^a and Q_k = sum_i w_i^k (p_i - mu)^k, mu being the ensemble mean <<pT>>:
//!
//!   D_1 = W_1                       N_1 = Q_1
//!   D_2 = W_1^2 - W_2               N_2 = Q_1^2 - Q_2
//!   D_3 = W_1^3 - 3 W_1 W_2 + 2 W_3 N_3 = Q_1^3 - 3 Q_1 Q_2 + 2 Q_3
//!   D_4 = W_1^4 - 6 W_1^2 W_2 + 3 W_2^2 + 8 W_1 W_3 - 6 W_4
//!                                   N_4 = Q_1^4 - 6 Q_1^2 Q_2 + 3 Q_2^2 + 8 Q_1 Q_3 - 6 Q_4
//!
//! D_n is the weighted number of distinct n-tuples and N_n = D_n c_n the sum over them of the products of the
//! deviations, c_n being the event correlator. The ensemble correlators, each n-tuple weighted equally, are
//! <<dpT_1 ... dpT_n>> = sum_ev N_n / sum_ev D_n, and the cumulants kappa_2 = C2, kappa_3 = C3, kappa_4 = C4 - 3 C2^2.
//!
//! <b>Single pass.</b> mu is known only once all the events are read. The events are therefore accumulated with the
//! deviations from a fixed reference r (key PtReference, in GeV/c; best close to <<pT>>, for precision), using the
//! sums T_{a,b} = sum_i w_i^a (p_i - r)^b, 0 <= b <= a <= 4. With delta = mu - r, Q_k = sum_b C(k,b) (-delta)^(k-b)
//! T_{k,b}, so that N_n is a polynomial of degree n in delta: its n+1 coefficients are averaged, per bin of the event
//! variable, in profiles (N1_0 ... N4_4), together with D_1 ... D_4. The derived stage computes
//! delta = <T_{1,1}> / <W_1>, the correlators and the cumulants. An event with fewer than n particles has D_n = N_n = 0
//! and is not counted for order n. The profiles merge exactly (sub-samples, bins of pT-hat); the reference is kept in a
//! profile, PtReference, so that the derived stage uses the one of the analysis.
//!
//! The multiplicity factorial moments n(n-1)...(n-k+1), k = 1 to 4, are also accumulated, with the factorial
//! cumulants F1 to F4 and R2 to R4 derived from them.
//!
class PtPtHistos : public HistogramFolder
{
public:
  //! @brief Default constructor.
  PtPtHistos();
  //! @brief Copy constructor. @param source group to copy
  PtPtHistos(const PtPtHistos & source);
  //! @brief Copy assignment. @param rhs group to copy @return this group
  PtPtHistos & operator=(const PtPtHistos & rhs);
  //! @brief Destructor.
  virtual ~PtPtHistos(){ }
  //!
  //! @brief Add the default histogram settings (keys \<taskName\>:HISTOGRAM:evtName, evt_nbins, evt_min, evt_max and
  //! PtReference) to a configuration: those of every task working on these histograms (PtPtAnalyzer,
  //! PtPtDerivedCalculator). @param configuration configuration @param taskName name of the task
  //!
  static void addDefaultConfiguration(Configuration & configuration, const String & taskName);
  //! @brief Name of the task computing the derived histograms of these folders (see DerivedCalculator). @return name
  static const char * derivedCalculatorName() { return "PtPtDerivedCalculator"; }
  //! @brief Default name of the analyzer task filling these folders. @return name
  static const char * analyzerName() { return "PtPtAnalyzer"; }
  //! @brief Read the event variable name and binning and the pT reference. @param taskName name of the task
  //! @param objectType object type @param configuration configuration @param index index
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
  bool hasDerived() const { return h_F1_evt!=nullptr; }
  //! @brief Load the derived histograms from a folder of a file, if it has all of them (they are there once a derived
  //! calculator computed them); otherwise none is loaded, and no exception is thrown. @param inputFile folder
  virtual void loadDerivedFrom(const Folder & inputFile);
  //! @brief The derived histograms: the members pointing to them and their names, as createDerived() makes them.
  //! @return list
  HistogramList derivedHistograms();
  //! @brief Compute the derived histograms from the base histograms (createDerived() first).
  //! @throws Exception if the derived histograms were not created
  virtual void calculateDerived();
  //!
  //! @brief Fill the moments of an event. @param mult event variable @param pt transverse momenta of the accepted
  //! particles @param weights their weights (empty: all 1) @throws Exception if the sizes differ or a weight is negative
  //!
  virtual void fill(double mult, const std::vector<double> & pt, const std::vector<double> & weights);
  //! @brief Scale the histograms. @param factor factor
  virtual void scaleObject(double factor);
  //! @brief Reference of the deviations, r (GeV/c). @return reference
  double ptReference() const { return _ptReference; }

  //! @brief Polynomial in delta = mu - r, coefficients of the powers 0 to 4.
  typedef std::array<double,5> Polynomial;
  //!
  //! @brief Numerators N_1 to N_4 of an event, as polynomials in delta, and the denominators D_1 to D_4.
  //! @param pt transverse momenta @param weights weights (empty: all 1) @param reference r
  //! @param numerators N_n (index n-1) @param denominators D_n (index n-1)
  //!
  static void eventSums(const std::vector<double> & pt, const std::vector<double> & weights, double reference,
                        std::array<Polynomial,4> & numerators, std::array<double,4> & denominators);

protected:
  //! @brief Copy the content of another group. @param group group to copy
  void cloneB(const PtPtHistos & group);
  //! @brief Name of the profile of coefficient j of N_n. @param n order (1 to 4) @param j power of delta (0 to n)
  //! @return name
  String coefficientName(int n, int j) const;

  //! Distribution of the event variable.
  Histogram * h_evt;
  //! Factorial moments f1 to f4 of the multiplicity vs event variable.
  Profile* h_f1_evt;
  Profile* h_f2_evt;
  Profile* h_f3_evt;
  Profile* h_f4_evt;
  //! Reference r of the deviations (GeV/c) vs event variable (filled with r by every event).
  Profile* h_ptReference_evt;
  //! Denominators D_1 to D_4 vs event variable (index n-1).
  Profile* h_D_evt[4];
  //! Coefficients of the powers of delta of the numerators N_1 to N_4 vs event variable ([n-1][j], j <= n).
  Profile* h_N_evt[4][5];

  //! Name of the event variable.
  String evtName;
  int    evt_nbins;     ///< number of bins of the event variable axis
  double evt_min;       ///< lower edge of the event variable axis
  double evt_max;       ///< upper edge of the event variable axis
  double _ptReference;  ///< reference r of the deviations (GeV/c)

  // Derived histograms (createDerived(), calculateDerived(); computed by PtPtDerivedCalculator)
  Histogram * h_F1_evt;   ///< multiplicity factorial cumulants
  Histogram * h_F2_evt;
  Histogram * h_F3_evt;
  Histogram * h_F4_evt;
  Histogram * h_R2_evt;   ///< normalized factorial cumulants
  Histogram * h_R3_evt;
  Histogram * h_R4_evt;
  Histogram * h_meanPt_evt;        ///< <<pT>>
  Histogram * h_C2_evt;            ///< <<dpT1 dpT2>> = kappa_2
  Histogram * h_C3_evt;            ///< <<dpT1 dpT2 dpT3>> = kappa_3
  Histogram * h_C4_evt;            ///< <<dpT1 dpT2 dpT3 dpT4>>
  Histogram * h_K4_evt;            ///< kappa_4 = C4 - 3 C2^2
  Histogram * h_sqrtC2_meanPt_evt; ///< sqrt(C2) / <<pT>>
  Histogram * h_skewness_evt;      ///< standardized skewness C3 / C2^(3/2)
  Histogram * h_intensiveSkewness_evt; ///< intensive skewness C3 <<pT>> / C2^2
  Histogram * h_kurtosis_evt;      ///< standardized kurtosis K4 / C2^2
};

//!
//! @brief Derived histograms of the pT-pT analysis (second phase): DerivedCalculator with the folders PtPtHistos,
//! registered as the task class Datum::PtPtDerivedCalculator.
//!
using PtPtDerivedCalculator = DerivedCalculator<PtPtHistos,1>;

} // namespace Datum

#endif /* DATUM__PtPtHistos  */
