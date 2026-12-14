/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
#ifndef DATUM__MomentsProfile
#define DATUM__MomentsProfile
#include <vector>
#include "Histogram.hpp"
#include "RunningMoments.hpp"
#include "DatumFile.hpp"

namespace Datum
{
namespace MATH
{

//!
//! @brief Profile of the moments of a value: in each bin of a rank 1 or rank 2 binning, a RunningMoments of the
//! values filled, which gives their mean, variance, skewness, kurtosis and cumulants up to order 4.
//!
//! As a Profile, each call fill(x, value, weight) adds an entry to the bin of x; but where a Profile keeps the sums
//! of the values and of their squares, a MomentsProfile keeps, per bin, the sum of the weights, the mean and the sums
//! of the powers 2 to 4 of the deviations from the mean (see RunningMoments). The higher moments thus keep their
//! precision when the mean is large compared to the width (multiplicities of thousands of particles, for example).
//!
//! <b>As a Histogram.</b> The bins of the underlying Histogram hold the mean of each bin as value and its uncertainty
//! as uncertainty, as for a Profile. The functions overridden here (fill(), reset(), scale(), add(), setAsSumOf(),
//! rebin(), operator+) keep the moments and the bins consistent; add() and setAsSumOf() merge the moments exactly, so
//! that sub-samples, replicas or bins of a production combine into the moments of the whole sample. Entries cannot be
//! removed: add() with a negative coefficient throws.
//!
//! A MomentsProfile is not a Profile: code handling profiles must test for it first (HistogramFolder and
//! SubSampleStatCalculator do).
//!
//! <b>Binary files.</b> "DTMC" records: the Histogram record followed by the moments of the non-empty bins. The class
//! is registered with Folder.
//!
//! Example:
//! @code
//!   Datum::MATH::MomentsProfile m("nchVsCent","N_{ch} vs centrality",10,0.0,100.0);
//!   m.fill(centrality, nCharged);
//!   double k4 = m.moments(m.binIndex(5.0)).cumulant(4);
//! @endcode
//!
class MomentsProfile : public Histogram
{
public:
  //! @brief Default constructor: an empty profile (rank 0).
  MomentsProfile();
  //! @brief Profile with the binning of a partition (rank 1 or 2). @param partition binning
  //! @throws Exception if the rank is not 1 or 2
  MomentsProfile(const Partition & partition);
  //! @brief Rank 1 profile. @param name name @param title title @param n number of bins
  //! @param minimum lower edge @param maximum upper edge
  MomentsProfile(const String & name, const String & title, unsigned int n, double minimum, double maximum);
  //! @brief Copy constructor. @param source profile to copy
  MomentsProfile(const MomentsProfile & source);
  //! @brief Copy assignment. @param rhs profile to copy @return this profile
  MomentsProfile & operator=(const MomentsProfile & rhs);
  //! @brief Destructor.
  virtual ~MomentsProfile() {}
  //! @brief Polymorphic copy. @return new copy, owned by the caller
  MomentsProfile * clone() const override { return new MomentsProfile(*this); }

  //! @name Filling
  //! @{
  //! @brief Add an entry to a rank 1 profile. @param x coordinate @param value value @param weight weight (>= 0)
  void fill(double x, double value, double weight=1.0);
  //! @brief Add an entry to a rank 2 profile. @param x0 coordinate along axis 0 @param x1 coordinate along axis 1
  //! @param value value @param weight weight (>= 0)
  void fill(double x0, double x1, double value, double weight);
  //! @}

  //! @brief Moments of a bin. @param k global bin index @return its accumulator
  const RunningMoments<double> & moments(unsigned int k) const { checkGlobal(k,__FUNCTION__); return _moments[k]; }
  //! @brief Set the moments of a bin; its mean and uncertainty follow. @param k global bin index @param m moments
  void setMoments(unsigned int k, const RunningMoments<double> & m);

  //! @name Operations keeping the moments
  //! @{
  //! @brief Empty all bins.
  void reset() override;
  //! @brief Remove the binning and the content.
  void clear() override;
  //! @brief Multiply the values by a coefficient (the moment of order k by its k-th power). @param coefficient coefficient
  void scale(double coefficient) override;
  //!
  //! @brief Merge a MomentsProfile: its entries, their weights multiplied by coefficient, are added to those of this
  //! one. @param h MomentsProfile with the same binning @param coefficient weight of h's entries (> 0)
  //! @throws Exception if h is not a MomentsProfile, the binnings differ or the coefficient is not positive
  //!
  void add(const Histogram & h, double coefficient=1.0) override;
  //! @brief Set to the merge of two profiles (see add()). @param h1 first @param h2 second
  //! @param coefficient1 weight of h1 @param coefficient2 weight of h2
  void setAsSumOf(const Histogram & h1, const Histogram & h2,
                  double coefficient1=1.0, double coefficient2=1.0) override;
  //! @brief Set to the merge of profiles (see add()). @param histograms profiles @param coefficients weights
  void setAsSumOf(const std::vector<const Histogram *> & histograms,
                  const std::vector<double> & coefficients) override;
  //! @brief A profile with the bins merged factors[k] by factors[k] along axis k, their moments merged.
  //! @param factors one per axis (each >= 1) @return rebinned profile
  MomentsProfile rebin(const std::vector<unsigned int> & factors) const;
  //! @brief Rebinned copy (a MomentsProfile), owned by the caller. @param factors one per axis @return new profile
  Histogram * rebinned(const std::vector<unsigned int> & factors) const override;
  //! @}

  //! @brief Print the profile.
  void print() const override;

  //! @name Binary files (independent of ROOT)
  //! @{
  //! @brief Tag of the records of this class. @return "DTMC"
  static const char * binaryTag() { return "DTMC"; }
  //! @brief Version of the record format. @return version
  static unsigned int binaryVersion() { return 1; }
  //! @brief Encode the profile. @param w writer
  void encodeBinary(BinaryWriter & w) const;
  //! @brief Decode a profile. @param r reader @param name name of the record @param version version of the record
  void decodeBinary(BinaryReader & r, const String & name, unsigned int version);
  //! @}

protected:
  //! @brief Size the accumulators to the number of bins (all empty).
  void resizeMoments();
  //! @brief Set the mean and its uncertainty of bin k from its moments. @param k global bin index
  void updateBin(unsigned int k);
  //! @brief Check that h is a MomentsProfile with the same binning. @param h histogram @param source calling function
  //! @return h as a MomentsProfile
  const MomentsProfile & checkMomentsProfile(const Histogram & h, const char * source) const;

  std::vector<RunningMoments<double>> _moments;  //!< moments of each bin
};

//! @brief Merge of two profiles (see MomentsProfile::add()). @param lhs first @param rhs second @return merge
MomentsProfile operator+(const MomentsProfile & lhs, const MomentsProfile & rhs);
//! @brief Not defined for moments (entries cannot be removed): throws. Declared so that folders can combine
//! MomentsProfile objects with +. @throws Exception always
MomentsProfile operator-(const MomentsProfile & lhs, const MomentsProfile & rhs);

} // namespace MATH

using MATH::MomentsProfile;

} // namespace Datum
#endif
