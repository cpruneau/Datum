/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file RunningMoments.hpp
//! @brief One-pass, numerically stable accumulation of the mean, variance, and third and fourth central moments of
//! a sample, with weights, and merging of accumulators (replaces the draft RobustMoments.hpp).
#ifndef DATUM_RunningMoments
#define DATUM_RunningMoments
#include <cmath>
#include <limits>
#include <type_traits>
#include "MathExceptions.hpp"

namespace Datum
{
namespace MATH
{

//!
//! @brief Running moments of a sample: mean, variance, skewness, kurtosis and cumulants up to order 4, in one pass.
//!
//! The values are accumulated as the sum of the weights W and the sums of the powers of the deviations from the
//! current mean, M_k = sum_i w_i (x_i - mean)^k for k = 2, 3, 4, updated with each value as in Welford's algorithm,
//! extended to weights and to orders 3 and 4 by the formulas of P. Pebay (Sandia report SAND2008-6212, 2008) and
//! T. F. Chan, G. H. Golub and R. J. LeVeque (1979). Unlike the sums of the powers of the values, they keep their
//! precision when the mean is large compared to the width of the distribution. Two accumulators, filled with two
//! parts of a sample (sub-samples, threads, files), are merged by operator+= into the moments of the whole sample.
//!
//! Weights are reliability weights: each value counts in proportion to its weight. With unit weights, variance(),
//! cumulant() and meanUncertainty() are the usual unbiased estimates; with other weights they use the effective number
//! of entries W^2 / sum w^2 (exact for the variance, an approximation for the cumulants of orders 3 and 4).
//!
//! @tparam T floating-point type of the accumulated values (double by default)
//!
template<typename T=double>
class RunningMoments
{
  static_assert(std::is_floating_point<T>::value, "RunningMoments<T>: T must be a floating-point type");

public:

  //! @brief Empty accumulator.
  RunningMoments() { reset(); }

  //! @brief Empty the accumulator.
  void reset()
  {
  _entries = 0;
  _sumW = _sumW2 = 0;
  _mean = _m2 = _m3 = _m4 = 0;
  _min =  std::numeric_limits<T>::infinity();
  _max = -std::numeric_limits<T>::infinity();
  }

  //! @brief Add a value with unit weight. @param x value
  void fill(T x)
  {
  // n is the sum of the weights after this value (the number of entries if all the weights are 1)
  const T n1 = _sumW;
  const T n  = n1 + 1;
  _entries++;
  const T delta  = x - _mean;
  const T deltaN = delta/n;
  const T deltaN2 = deltaN*deltaN;
  const T term1  = delta*deltaN*n1;
  _mean += deltaN;
  _m4 += term1*deltaN2*(n*n - 3*n + 3) + 6*deltaN2*_m2 - 4*deltaN*_m3;
  _m3 += term1*deltaN*(n - 2) - 3*deltaN*_m2;
  _m2 += term1;
  _sumW  += 1;
  _sumW2 += 1;
  if (x<_min) _min = x;
  if (x>_max) _max = x;
  }

  //! @brief Add a value with a weight. A zero weight is ignored; a negative weight throws a MathException.
  //! @param x value @param w weight
  void fill(T x, T w)
  {
  if (w<0) throw MathException("negative weight","RunningMoments::fill()");
  if (w==0) return;
  if (w==1) { fill(x); return; }
  const T wA = _sumW;
  const T wN = wA + w;
  const T delta = x - _mean;
  const T r = delta*w/wN;               // change of the mean
  const T m2 = _m2, m3 = _m3;
  _mean += r;
  _m4 += delta*delta*delta*delta*wA*w*(wA*wA - wA*w + w*w)/(wN*wN*wN)
       + 6*r*r*m2 - 4*r*m3;
  _m3 += delta*delta*delta*wA*w*(wA - w)/(wN*wN) - 3*r*m2;
  _m2 += delta*r*wA;
  _entries++;
  _sumW  = wN;
  _sumW2 += w*w;
  if (x<_min) _min = x;
  if (x>_max) _max = x;
  }

  //! @brief Add the values of a range, with unit weights. @param first begin of the range @param last its end
  template<typename Iterator>
  void fill(Iterator first, Iterator last)
  {
  for (; first!=last; ++first) fill(T(*first));
  }

  //! @brief Add the values of a range with the weights of a second range of the same length.
  //! @param first begin of the values @param last end of the values @param weight begin of the weights
  template<typename Iterator, typename WeightIterator>
  void fill(Iterator first, Iterator last, WeightIterator weight)
  {
  for (; first!=last; ++first, ++weight) fill(T(*first), T(*weight));
  }

  //! @brief Merge another accumulator into this one: the result is that of a single accumulator filled with the
  //! values of both. @param other accumulator to merge @return this accumulator
  RunningMoments & operator+=(const RunningMoments & other)
  {
  if (other._sumW<=0) return *this;
  if (_sumW<=0) { *this = other; return *this; }
  const T wA = _sumW, wB = other._sumW, wN = wA + wB;
  const T delta  = other._mean - _mean;
  const T delta2 = delta*delta;
  const T m2A = _m2, m3A = _m3;
  const T m2B = other._m2, m3B = other._m3;
  _m4 += other._m4
       + delta2*delta2*wA*wB*(wA*wA - wA*wB + wB*wB)/(wN*wN*wN)
       + 6*delta2*(wA*wA*m2B + wB*wB*m2A)/(wN*wN)
       + 4*delta*(wA*m3B - wB*m3A)/wN;
  _m3 += m3B
       + delta2*delta*wA*wB*(wA - wB)/(wN*wN)
       + 3*delta*(wA*m2B - wB*m2A)/wN;
  _m2 += m2B + delta2*wA*wB/wN;
  _mean += delta*wB/wN;
  _entries += other._entries;
  _sumW  = wN;
  _sumW2 += other._sumW2;
  if (other._min<_min) _min = other._min;
  if (other._max>_max) _max = other._max;
  return *this;
  }

  //! @brief Multiply all the weights by a positive factor (the moments are unchanged; the sums of weights scale).
  //! @param factor factor (> 0) @throws MathException if the factor is not positive
  void scaleWeights(T factor)
  {
  if (!(factor>0)) throw MathException("the factor must be > 0","RunningMoments::scaleWeights()");
  _sumW *= factor; _sumW2 *= factor*factor;
  _m2 *= factor; _m3 *= factor; _m4 *= factor;
  }

  //! @brief Multiply all the values by a factor: the mean by c, the central sums of order k by c^k.
  //! @param factor factor
  void scaleValues(T factor)
  {
  _mean *= factor;
  _m2 *= factor*factor; _m3 *= factor*factor*factor; _m4 *= factor*factor*factor*factor;
  if (_entries>0)
    {
    T a = _min*factor, b = _max*factor;
    _min = a<b ? a : b;
    _max = a<b ? b : a;
    }
  }

  //! @brief Sum of the weighted powers of the deviations from the mean, M_k = sum_i w_i (x_i - mean)^k.
  //! @param order k, 2 to 4 @return M_k @throws MathException for another order
  T centralSum(int order) const
  {
  switch (order)
    {
      case 2: return _m2;
      case 3: return _m3;
      case 4: return _m4;
      default: throw MathException("order must be 2 to 4","RunningMoments::centralSum()");
    }
  }

  //! @brief Set the state of the accumulator (e.g. read from a file): see entries(), sumOfWeights(),
  //! sumOfWeights2(), mean(), centralSum(), minimum() and maximum().
  void setState(long entries, T sumW, T sumW2, T mean, T m2, T m3, T m4, T minimum, T maximum)
  {
  _entries = entries; _sumW = sumW; _sumW2 = sumW2;
  _mean = mean; _m2 = m2; _m3 = m3; _m4 = m4;
  _min = minimum; _max = maximum;
  }

  //! @brief Number of values filled (with a non-zero weight).
  long entries() const { return _entries; }
  //! @brief Sum of the weights.
  T sumOfWeights() const { return _sumW; }
  //! @brief Sum of the squares of the weights.
  T sumOfWeights2() const { return _sumW2; }
  //! @brief Effective number of entries, W^2 / sum w^2 (the number of entries for unit weights).
  T effectiveEntries() const { return _sumW2>0 ? _sumW*_sumW/_sumW2 : T(0); }
  //! @brief Smallest value filled (+infinity if none).
  T minimum() const { return _min; }
  //! @brief Largest value filled (-infinity if none).
  T maximum() const { return _max; }

  //! @brief Weighted mean (NaN if empty).
  T mean() const { return _sumW>0 ? _mean : nan(); }

  //! @brief Central moment of order 2, 3 or 4 of the sample, M_k / W (biased; NaN if empty).
  //! @param order order of the moment, 2 to 4
  T centralMoment(int order) const
  {
  if (!(_sumW>0)) return nan();
  switch (order)
    {
      case 0: return T(1);
      case 1: return T(0);
      case 2: return _m2/_sumW;
      case 3: return _m3/_sumW;
      case 4: return _m4/_sumW;
      default: throw MathException("order must be 0 to 4","RunningMoments::centralMoment()");
    }
  }

  //! @brief Variance. Unbiased (default): M_2 / (W - sum w^2 / W), which is M_2 / (n-1) for unit weights (NaN for
  //! fewer than two entries); otherwise the variance of the sample, M_2 / W. @param unbiased which estimate
  T variance(bool unbiased=true) const
  {
  if (!unbiased) return centralMoment(2);
  if (_entries<2) return nan();
  const T denominator = _sumW - _sumW2/_sumW;
  return denominator>0 ? _m2/denominator : nan();
  }

  //! @brief Standard deviation, the square root of variance(). @param unbiased which variance
  T standardDeviation(bool unbiased=true) const { return std::sqrt(variance(unbiased)); }

  //! @brief Uncertainty of the mean, sqrt(variance() / effectiveEntries()) (NaN for fewer than two entries).
  T meanUncertainty() const { return std::sqrt(variance()/effectiveEntries()); }

  //! @brief Skewness of the sample, m_3 / m_2^{3/2} (NaN if the variance is zero).
  T skewness() const
  {
  if (!(_m2>0)) return nan();
  return std::sqrt(_sumW)*_m3/std::pow(_m2,T(1.5));
  }

  //! @brief Excess kurtosis of the sample, m_4 / m_2^2 - 3 (NaN if the variance is zero).
  T kurtosis() const
  {
  if (!(_m2>0)) return nan();
  return _sumW*_m4/(_m2*_m2) - 3;
  }

  //! @brief Cumulant of order 1 to 4. Unbiased (default): the k-statistics k_1 to k_4, with n the effective number
  //! of entries (exact for unit weights; NaN when n is not larger than the order); otherwise the cumulants of the
  //! sample, m_2, m_3 and m_4 - 3 m_2^2. @param order order, 1 to 4 @param unbiased which estimate
  T cumulant(int order, bool unbiased=true) const
  {
  if (!(_sumW>0)) return nan();
  const T m2 = _m2/_sumW, m3 = _m3/_sumW, m4 = _m4/_sumW;
  if (order==1) return _mean;
  if (!unbiased)
    {
    switch (order)
      {
        case 2: return m2;
        case 3: return m3;
        case 4: return m4 - 3*m2*m2;
        default: throw MathException("order must be 1 to 4","RunningMoments::cumulant()");
      }
    }
  const T n = effectiveEntries();
  switch (order)
    {
      case 2: return n>1 ? n*m2/(n-1) : nan();
      case 3: return n>2 ? n*n*m3/((n-1)*(n-2)) : nan();
      case 4: return n>3 ? n*n*((n+1)*m4 - 3*(n-1)*m2*m2)/((n-1)*(n-2)*(n-3)) : nan();
      default: throw MathException("order must be 1 to 4","RunningMoments::cumulant()");
    }
  }

private:

  static T nan() { return std::numeric_limits<T>::quiet_NaN(); }

  long _entries;  //!< number of values filled
  T    _sumW;     //!< sum of the weights, W
  T    _sumW2;    //!< sum of the squares of the weights
  T    _mean;     //!< weighted mean
  T    _m2;       //!< sum_i w_i (x_i - mean)^2
  T    _m3;       //!< sum_i w_i (x_i - mean)^3
  T    _m4;       //!< sum_i w_i (x_i - mean)^4
  T    _min;      //!< smallest value
  T    _max;      //!< largest value
};

//! @brief Merge of two accumulators. @param a first @param b second @return the accumulator of both samples
template<typename T>
RunningMoments<T> operator+(RunningMoments<T> a, const RunningMoments<T> & b) { a += b; return a; }

} // namespace MATH
} // namespace Datum

#endif // DATUM_RunningMoments
