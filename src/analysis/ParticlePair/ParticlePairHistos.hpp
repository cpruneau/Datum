/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#ifndef DATUM__ParticlePairHistos
#define DATUM__ParticlePairHistos
#include "HistogramFolder.hpp"
#include "PairDerivedCalculator.hpp"
#include "Particle.hpp"
#include "ParticleSingleHistos.hpp"


namespace Datum
{

//!
//! @brief Pair histograms of one (event filter, particle filter 1, particle filter 2) combination.
//!
//! Filled for each pair: n2 vs (pT1, pT2) and (phi1, phi2); if eta_fill, vs (eta1, eta2) and (Delta eta, Delta phi);
//! if rapidity_fill, vs (y1, y2) and (Delta y, Delta phi); if p2_fill, the same weighted by pT1 pT2 (DptDpt). The
//! number of pairs per event is filled in n2. Pairs with a particle outside the pT, phi, or both eta and y ranges are
//! skipped. Binning keys: \<taskName\>:HISTOGRAM:n2_nbins, n2_min, n2_max, pt_*, phi_*, eta_*, rapidity_*.
//!
class ParticlePairHistos : public HistogramFolder
{
public:


  //! @brief Default constructor.
  ParticlePairHistos();
  //! @brief Copy constructor. @param group group to copy
  ParticlePairHistos(const ParticlePairHistos & group);
  //! @brief Copy assignment. @param group group to copy @return this group
  ParticlePairHistos & operator=(const ParticlePairHistos & group);
  //! @brief Destructor.
  virtual ~ParticlePairHistos() {}
  //!
  //! @brief Add the default binning and fill options of a pair analysis to a configuration: those of its particles
  //! (ParticleSingleHistos::addDefaultConfiguration()) and of its pairs (keys \<taskName\>:HISTOGRAM:n2_nbins, ...), for
  //! every task working on these histograms (ParticlePairAnalyzer, ParticlePairDerivedCalculator).
  //! @param configuration configuration @param taskName name of the task
  //!
  static void addDefaultConfiguration(Configuration & configuration, const String & taskName);
  //! @brief Name of the task computing the derived histograms of these folders (see PairDerivedCalculator). @return name
  static const char * derivedCalculatorName() { return "ParticlePairDerivedCalculator"; }
  //! @brief Default name of the analyzer task filling these folders. @return name
  static const char * analyzerName() { return "ParticlePairAnalyzer"; }
  //! @brief Read the binning and fill options. @param taskName name of the task @param objectType object type
  //! @param configuration configuration @param index index
  virtual void configure(const String & taskName,
                               const String & objectType,
                               const Configuration & configuration,
                               unsigned int index);
  //! @brief Create the histograms (according to the fill options).
  virtual void create();
  //! @brief Load the base histograms from a folder of a file, and the derived histograms if the folder has them.
  //! @param inputFile folder @throws FileException if a base histogram is missing
  virtual void loadFrom(const Folder & inputFile);
  //! @brief Fill the histograms with a pair. @param particle1 first particle @param particle2 second particle
  //! @param weight weight
  virtual void fill(Particle & particle1, Particle & particle2, double weight=1.0);
  //! @brief Fill the number of pairs of the event. @param nPairs number of pairs @param weigh weight
  virtual void fillMultiplicity(double nPairs, double weigh=1.0);
  //! @brief Scale the histograms. @param factor factor
  virtual void scaleObject(double factor);

  //! @brief pT bin of a value. @param v value @return bin (1 to pt_nbins), or 0 if out of range
  inline int ptBinFor(float v) const
  {
  int index = 0; // indicates a value out of bounds
  if (v<pt_min || v>=pt_max) return index;
  index = 1+int(pt_scale*(v-pt_min));
  if (index>pt_nbins) index = pt_nbins; // rounding at the upper edge
  return index;
  }

  //! @brief phi bin of a value. @param v value @return bin (1 to phi_nbins), or 0 if out of range
  inline int phiBinFor(float v) const
  {
  int index = 0; // indicates a value out of bounds
  if (v<phi_min || v>=phi_max) return index;
  index = 1+int(phi_scale*(v-phi_min));
  if (index>phi_nbins) index = phi_nbins; // rounding at the upper edge
  return index;
  }

  //! @brief eta bin of a value. @param v value @return bin (1 to eta_nbins), or 0 if out of range
  inline int getEtaBinFor(float v) const
  {
  int index = 0; // indicates a value out of bounds
  if (v<eta_min || v>=eta_max) return index;
  index = 1+int(eta_scale*(v-eta_min));
  if (index>eta_nbins) index = eta_nbins; // rounding at the upper edge
  return index;
  }

  //! @brief Rapidity bin of a value. @param v value @return bin (1 to rapidity_nbins), or 0 if out of range
  inline int getYBinFor(float v) const
  {
  int index = 0; // indicates a value out of bounds
  if (v<rapidity_minimum || v>=rapidity_maximum) return index;
  index = 1+int(rapidity_scale*(v-rapidity_minimum));
  if (index>rapidity_nbins) index = rapidity_nbins; // rounding at the upper edge
  return index;
  }

  //! @brief Create the derived histograms (according to the fill options), empty; see calculateDerived().
  virtual void createDerived();
  //! @brief Load the derived histograms from a folder of a file, if it has all of them (they are there once a derived
  //! calculator computed them); otherwise none is loaded, and no exception is thrown. @param inputFile folder
  virtual void loadDerivedFrom(const Folder & inputFile);
  //! @brief The derived histograms (according to the fill options): the members pointing to them and their names,
  //! as createDerived() makes them. @return list
  HistogramList derivedHistograms();
  //!
  //! @brief Compute the derived histograms of this pair group (n1n1, C2, C2N, C2O, R2, G2, P2 and the shifted
  //! Delta phi versions) from its base histograms and the base and derived histograms of its two particles.
  //! @param single1 histograms of particle 1 (derived computed) @param single2 histograms of particle 2 (derived computed)
  //!
  virtual void calculateDerived(const ParticleSingleHistos & single1, const ParticleSingleHistos & single2);
  //! @brief Same as calculateDerived(single1, single2), with the signature of ParticlePair3DHistos::calculateDerived()
  //! (used by the calculators common to both, see PairBFCalculator). @param single1 histograms of particle 1
  //! @param single2 histograms of particle 2 @param same whether the two particle filters are the same (not used)
  void calculateDerived(const ParticleSingleHistos & single1, const ParticleSingleHistos & single2, bool same)
  { (void) same; calculateDerived(single1,single2); }
  //! @brief Whether the derived histograms exist (created or loaded). @return true if they do
  bool hasDerived() const { return h_n1n1_phiphi!=nullptr; }
  //! @brief Omega factor of each Delta y bin (fraction of the acceptance). @param h_DyDphi histogram @param omegaFactor [out] factors
  void calculateOmegaFactor(Histogram * h_DyDphi, std::vector<double> & omegaFactor, double width);
  //! @brief Divide each Delta y column by its omega factor. @param h_DyDphi source @param h_DyDphi_Avg target @param omegaFactor factors
  void calculateAverageYbar(Histogram * h_DyDphi, Histogram * h_DyDphi_Avg, std::vector<double> & omegaFactor);
  //!
  //! @brief <pT1><pT2> vs (Delta eta or y, Delta phi): the pT sums of the two particles reduced as n1n1 is, divided by
  //! n1n1 (so that G2 = S_pp/n1n1 - pt1pt1 = (S_pp - S_p S_p)/n1n1).
  //! @param spt1 pT sum of particle 1 vs (eta or y, phi) @param spt2 same for particle 2 @param n1n1 n1n1 reduced
  //! @param target [out] <pT1><pT2>
  //!
  void calculatePt1Pt1(const Histogram * spt1, const Histogram * spt2, const Histogram * n1n1, Histogram * target);
  //!
  //! @brief <Delta pT1 Delta pT2> of the pairs in each bin, with Delta pT = pT - <pT>:
  //! (S_pp - <pT2> S_pn - <pT1> S_np + <pT1><pT2> n2)/n2, where S_pp, S_pn and S_np are the pair densities weighted by
  //! pT1 pT2, pT1 and pT2; 0 in bins without pairs.
  //! @param spp pairs weighted by pT1 pT2 @param spn pairs weighted by pT1 @param snp pairs weighted by pT2
  //! @param n2 pair density @param avgPt1 <pT> of particle 1 @param avgPt2 <pT> of particle 2 @param target [out] <Delta pT Delta pT>
  //!
  void calculateDptDpt(const Histogram * spp, const Histogram * spn, const Histogram * snp, const Histogram * n2,
                       double avgPt1, double avgPt2, Histogram * target);
  //! @brief Inclusive <pT> of a particle: pT sum over number of particles. @param spt pT sum vs a variable
  //! @param n1 density vs the same variable @return <pT> (0 if no particles)
  static double inclusiveAvgPt(const Histogram * spt, const Histogram * n1);

public:

  //! @brief Copy the content of another group. @param source group to copy
  virtual void cloneB(const ParticlePairHistos & source);

  //! Whether the eta histograms are filled.
  bool eta_fill;
  //! Whether the rapidity histograms are filled.
  bool rapidity_fill;
  //! Whether the pT1 pT2 weighted histograms are filled.
  bool p2_fill;
  int n2_nbins;  ///< number of bins of the pair multiplicity axis
  int pt_nbins;  ///< number of bins of the pT axis
  int phi_nbins;  ///< number of bins of the azimuth axis
  int eta_nbins;  ///< number of bins of the pseudorapidity axis
  int rapidity_nbins;  ///< number of bins of the rapidity axis
  int Dphi_nbins;  ///< number of bins of the Delta phi axis
  int Deta_nbins;  ///< number of bins of the Delta eta axis
  int Drapidity_nbins;  ///< number of bins of the Delta y axis
  int Dphi_nbins_shft;

  double n2_min,  n2_max;
  double pt_min,  pt_max;
  double phi_min, phi_max;
  double eta_min, eta_max;
  double rapidity_minimum, rapidity_maximum;
  double phi_scale;  ///< inverse bin width of the azimuth axis
  double rapidity_scale;  ///< inverse bin width of the rapidity axis
  double eta_scale;  ///< inverse bin width of the pseudorapidity axis
  double pt_scale;  ///< inverse bin width of the pT axis
  double Dphi_width;  ///< bin width of the Delta phi axis
  double Dphi_min;  ///< lower edge of the Delta phi axis
  double Dphi_max;  ///< upper edge of the Delta phi axis
  double Deta_min;  ///< lower edge of the Delta eta axis
  double Deta_max;  ///< upper edge of the Delta eta axis
  double Drapidity_min;  ///< lower edge of the Delta y axis
  double Drapidity_max;  ///< upper edge of the Delta y axis
  double Dphi_min_shft;
  double Dphi_max_shft;

  //! Number of pairs per event.
  Histogram * h_n2;
  Histogram * h_n2_ptpt;  ///< pair density vs (pT1, pT2)
  Histogram * h_n2_etaeta;  ///< pair density vs (eta1, eta2)
  Histogram * h_ptpt_etaeta;  ///< pair density weighted by pT1 pT2 vs (eta1, eta2)
  Histogram * h_n2_phiphi;  ///< pair density vs (phi1, phi2)
  Histogram * h_ptpt_phiphi;  ///< pair density weighted by pT1 pT2 vs (phi1, phi2)
  Histogram * h_n2_yY;  ///< pair density vs (y1, y2)
  Histogram * h_ptpt_yY;  ///< pair density weighted by pT1 pT2 vs (y1, y2)
  Histogram * h_n2_DetaDphi;  ///< pair density vs (Delta eta, Delta phi)
  Histogram * h_ptpt_DetaDphi;  ///< pair density weighted by pT1 pT2 vs (Delta eta, Delta phi)
  Histogram * h_n2_DyDphi;  ///< pair density vs (Delta y, Delta phi)
  Histogram * h_ptpt_DyDphi;  ///< pair density weighted by pT1 pT2 vs (Delta y, Delta phi)
  Histogram * h_ptn_phiphi;  ///< pair density weighted by pT1 vs (phi1, phi2) (p2_fill)
  Histogram * h_npt_phiphi;  ///< pair density weighted by pT2 vs (phi1, phi2) (p2_fill)
  Histogram * h_ptn_etaeta;  ///< pair density weighted by pT1 vs (eta1, eta2) (p2_fill)
  Histogram * h_npt_etaeta;  ///< pair density weighted by pT2 vs (eta1, eta2) (p2_fill)
  Histogram * h_ptn_yY;  ///< pair density weighted by pT1 vs (y1, y2) (p2_fill)
  Histogram * h_npt_yY;  ///< pair density weighted by pT2 vs (y1, y2) (p2_fill)
  Histogram * h_ptn_DetaDphi;  ///< pair density weighted by pT1 vs (Delta eta, Delta phi) (p2_fill)
  Histogram * h_npt_DetaDphi;  ///< pair density weighted by pT2 vs (Delta eta, Delta phi) (p2_fill)
  Histogram * h_ptn_DyDphi;  ///< pair density weighted by pT1 vs (Delta y, Delta phi) (p2_fill)
  Histogram * h_npt_DyDphi;  ///< pair density weighted by pT2 vs (Delta y, Delta phi) (p2_fill)

  // Derived histograms (createDerived(), calculateDerived())
  Histogram* h_n1n1_ptpt;  ///< product of the single-particle densities n1(1) n1(2) vs (pT1, pT2)
  Histogram* h_C2_ptpt;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (pT1, pT2)
  Histogram* h_C2N_ptpt;  ///< normalized cumulant A2 vs (pT1, pT2)
  Histogram* h_R2_ptpt;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (pT1, pT2)
  Histogram* h_n1n1_phiphi;  ///< product of the single-particle densities n1(1) n1(2) vs (phi1, phi2)
  Histogram* h_C2_phiphi;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (phi1, phi2)
  Histogram* h_C2N_phiphi;  ///< normalized cumulant A2 vs (phi1, phi2)
  Histogram* h_R2_phiphi;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (phi1, phi2)
  Histogram* h_P2_phiphi;  ///< transverse momentum correlator P2 vs (phi1, phi2)
  Histogram* h_G2_phiphi;  ///< transverse momentum correlator G2 vs (phi1, phi2)
  Histogram* h_DptDpt_phiphi;  ///< pair density weighted by pT1 pT2 vs (phi1, phi2)
  Histogram* h_pt1pt1_phiphi;  ///< product of the single-particle pT densities vs (phi1, phi2)
  Histogram* h_n1n1_etaeta;  ///< product of the single-particle densities n1(1) n1(2) vs (eta1, eta2)
  Histogram* h_C2_etaeta;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (eta1, eta2)
  Histogram* h_C2N_etaeta;  ///< normalized cumulant A2 vs (eta1, eta2)
  Histogram* h_R2_etaeta;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (eta1, eta2)
  Histogram* h_G2_etaeta;  ///< transverse momentum correlator G2 vs (eta1, eta2)
  Histogram* h_P2_etaeta;  ///< transverse momentum correlator P2 vs (eta1, eta2)
  Histogram* h_DptDpt_etaeta;  ///< pair density weighted by pT1 pT2 vs (eta1, eta2)
  Histogram* h_pt1pt1_etaeta;  ///< product of the single-particle pT densities vs (eta1, eta2)
  Histogram* h_n1n1_yY;  ///< product of the single-particle densities n1(1) n1(2) vs (y1, y2)
  Histogram* h_C2_yY;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (y1, y2)
  Histogram* h_C2N_yY;  ///< normalized cumulant A2 vs (y1, y2)
  Histogram* h_R2_yY;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (y1, y2)
  Histogram* h_G2_yY;  ///< transverse momentum correlator G2 vs (y1, y2)
  Histogram* h_P2_yY;  ///< transverse momentum correlator P2 vs (y1, y2)
  Histogram* h_DptDpt_yY;  ///< pair density weighted by pT1 pT2 vs (y1, y2)
  Histogram* h_pt1pt1_yY;  ///< product of the single-particle pT densities vs (y1, y2)
  Histogram* h_n1n1_DetaDphi;  ///< product of the single-particle densities n1(1) n1(2) vs (Delta eta, Delta phi)
  Histogram* h_C2_DetaDphi;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (Delta eta, Delta phi)
  Histogram* h_C2N_DetaDphi;  ///< normalized cumulant A2 vs (Delta eta, Delta phi)
  Histogram* h_C2O_DetaDphi;  ///< cumulant D2 (A2 averaged over the mean (pseudo)rapidity, see calculateAverageYbar()) vs (Delta eta, Delta phi)
  Histogram* h_R2_DetaDphi;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (Delta eta, Delta phi)
  Histogram* h_P2_DetaDphi;  ///< transverse momentum correlator P2 vs (Delta eta, Delta phi)
  Histogram* h_G2_DetaDphi;  ///< transverse momentum correlator G2 vs (Delta eta, Delta phi)
  Histogram* h_DptDpt_DetaDphi;  ///< pair density weighted by pT1 pT2 vs (Delta eta, Delta phi)
  Histogram* h_pt1pt1_DetaDphi;  ///< product of the single-particle pT densities vs (Delta eta, Delta phi)
  Histogram* h_n1n1_DetaDphi_shft;  ///< product of the single-particle densities n1(1) n1(2) vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_C2_DetaDphi_shft;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_C2N_DetaDphi_shft;  ///< normalized cumulant A2 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_C2O_DetaDphi_shft;  ///< cumulant D2 (A2 averaged over the mean (pseudo)rapidity, see calculateAverageYbar()) vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_R2_DetaDphi_shft;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_P2_DetaDphi_shft;  ///< transverse momentum correlator P2 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_G2_DetaDphi_shft;  ///< transverse momentum correlator G2 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_DptDpt_DetaDphi_shft;  ///< pair density weighted by pT1 pT2 vs (Delta eta, Delta phi), Delta phi range shifted
  Histogram* h_n1n1_DyDphi;  ///< product of the single-particle densities n1(1) n1(2) vs (Delta y, Delta phi)
  Histogram* h_C2_DyDphi;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (Delta y, Delta phi)
  Histogram* h_C2N_DyDphi;  ///< normalized cumulant A2 vs (Delta y, Delta phi)
  Histogram* h_C2O_DyDphi;  ///< cumulant D2 (A2 averaged over the mean (pseudo)rapidity, see calculateAverageYbar()) vs (Delta y, Delta phi)
  Histogram* h_R2_DyDphi;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (Delta y, Delta phi)
  Histogram* h_P2_DyDphi;  ///< transverse momentum correlator P2 vs (Delta y, Delta phi)
  Histogram* h_G2_DyDphi;  ///< transverse momentum correlator G2 vs (Delta y, Delta phi)
  Histogram* h_DptDpt_DyDphi;  ///< pair density weighted by pT1 pT2 vs (Delta y, Delta phi)
  Histogram* h_pt1pt1_DyDphi;  ///< product of the single-particle pT densities vs (Delta y, Delta phi)
  Histogram* h_n1n1_DyDphi_shft;  ///< product of the single-particle densities n1(1) n1(2) vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_C2_DyDphi_shft;  ///< pair correlation (cumulant) C2 = n2 - n1n1 vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_C2N_DyDphi_shft;  ///< normalized cumulant A2 vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_C2O_DyDphi_shft;  ///< cumulant D2 (A2 averaged over the mean (pseudo)rapidity, see calculateAverageYbar()) vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_R2_DyDphi_shft;  ///< normalized cumulant R2 = n2/(n1n1) - 1 vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_P2_DyDphi_shft;  ///< transverse momentum correlator P2 vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_G2_DyDphi_shft;  ///< transverse momentum correlator G2 vs (Delta y, Delta phi), Delta phi range shifted
  Histogram* h_DptDpt_DyDphi_shft;  ///< pair density weighted by pT1 pT2 vs (Delta y, Delta phi), Delta phi range shifted

};

//!
//! @brief Derived histograms of the pair analysis (second phase): PairDerivedCalculator with the pair folders
//! ParticlePairHistos, registered as the task class Datum::ParticlePairDerivedCalculator.
//!
using ParticlePairDerivedCalculator = PairDerivedCalculator<ParticlePairHistos>;

} // namespace Datum

#endif /* DATUM__ParticlePairHistos  */
