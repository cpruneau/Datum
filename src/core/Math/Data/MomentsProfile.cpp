/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
#include "MomentsProfile.hpp"
#include "BinaryIO.hpp"
#include <cmath>
#include <iostream>

namespace Datum
{
namespace MATH
{

  MomentsProfile::MomentsProfile()
  :
  Histogram(),
  _moments()
  {
  setClassName("MomentsProfile");
  }

  MomentsProfile::MomentsProfile(const Partition & partition)
  :
  Histogram(partition),
  _moments()
  {
  if (rank()!=1 && rank()!=2) throw Exception("A MomentsProfile must have rank 1 or 2",__FUNCTION__);
  setClassName("MomentsProfile");
  setPrecision(kDouble);
  resizeMoments();
  }

  MomentsProfile::MomentsProfile(const String & name, const String & title, unsigned int n, double minimum, double maximum)
  :
  Histogram(name,title,n,minimum,maximum),
  _moments()
  {
  setClassName("MomentsProfile");
  setPrecision(kDouble);
  resizeMoments();
  }

  MomentsProfile::MomentsProfile(const MomentsProfile & source)
  :
  Histogram(source),
  _moments(source._moments)
  { }

  MomentsProfile & MomentsProfile::operator=(const MomentsProfile & rhs)
  {
  if (this!=&rhs)
    {
    Histogram::operator=(rhs);
    _moments = rhs._moments;
    }
  return *this;
  }

  void MomentsProfile::resizeMoments()
  {
  _moments.assign(nBinsTotal(),RunningMoments<double>());
  }

  // Mean and standard error of the mean (spread / sqrt(effective entries)), as for a Profile; 0 with a single entry.
  void MomentsProfile::updateBin(unsigned int k)
  {
  const RunningMoments<double> & m = _moments[k];
  if (m.entries()==0 || !(m.sumOfWeights()>0.0))
    {
    setEmpty(k);
    return;
    }
  double error = m.entries()>1 ? m.meanUncertainty() : 0.0;
  if (!std::isfinite(error)) error = 0.0;
  setValue(k,1,m.mean(),error);
  }

  void MomentsProfile::setMoments(unsigned int k, const RunningMoments<double> & m)
  {
  checkGlobal(k,__FUNCTION__);
  _moments[k] = m;
  updateBin(k);
  }

  void MomentsProfile::fill(double x, double value, double weight)
  {
  int k = binIndex(x);
  if (k<0) return;
  _moments[k].fill(value,weight);
  updateBin(k);
  }

  void MomentsProfile::fill(double x0, double x1, double value, double weight)
  {
  int k = binIndex(x0,x1);
  if (k<0) return;
  _moments[k].fill(value,weight);
  updateBin(k);
  }

  void MomentsProfile::reset()
  {
  Histogram::reset();
  resizeMoments();
  }

  void MomentsProfile::clear()
  {
  Histogram::clear();
  resizeMoments();
  }

  void MomentsProfile::scale(double coefficient)
  {
  for (unsigned int k=0; k<_moments.size(); k++)
    {
    _moments[k].scaleValues(coefficient);
    updateBin(k);
    }
  }

  const MomentsProfile & MomentsProfile::checkMomentsProfile(const Histogram & h, const char * source) const
  {
  const MomentsProfile * p = dynamic_cast<const MomentsProfile *>(&h);
  if (!p) throw Exception(String("Histogram ")+h.name()+" is not a MomentsProfile",source);
  if (!compatibleWith(*p)) throw Exception(String("MomentsProfile ")+h.name()+" has a different binning",source);
  return *p;
  }

  void MomentsProfile::add(const Histogram & h, double coefficient)
  {
  const MomentsProfile & p = checkMomentsProfile(h,__FUNCTION__);
  if (!(coefficient>0.0))
    throw Exception("Entries cannot be removed from a MomentsProfile (coefficient must be > 0)",__FUNCTION__);
  for (unsigned int k=0; k<_moments.size(); k++)
    {
    if (p._moments[k].entries()==0) continue;
    RunningMoments<double> other = p._moments[k];
    if (coefficient!=1.0) other.scaleWeights(coefficient);
    _moments[k] += other;
    updateBin(k);
    }
  }

  void MomentsProfile::setAsSumOf(const Histogram & h1, const Histogram & h2, double coefficient1, double coefficient2)
  {
  setAsSumOf(std::vector<const Histogram *>{&h1,&h2},std::vector<double>{coefficient1,coefficient2});
  }

  void MomentsProfile::setAsSumOf(const std::vector<const Histogram *> & histograms, const std::vector<double> & coefficients)
  {
  if (histograms.empty()) throw Exception("No profiles given",__FUNCTION__);
  if (histograms.size()!=coefficients.size()) throw Exception("histograms and coefficients sizes differ",__FUNCTION__);
  for (auto h : histograms)
    {
    if (!h) throw NullPointerException("histograms",__FUNCTION__);
    checkMomentsProfile(*h,__FUNCTION__);
    }
  MomentsProfile result(*static_cast<const MomentsProfile *>(histograms[0]));
  result.reset();
  for (unsigned int i=0; i<histograms.size(); i++) result.add(*histograms[i],coefficients[i]);
  String keepName = name(), keepTitle = title();
  *this = result;
  setName(keepName);
  setTitle(keepTitle);
  }

  MomentsProfile MomentsProfile::rebin(const std::vector<unsigned int> & factors) const
  {
  Partition partition = rebinnedPartition(factors);
  MomentsProfile result(partition);
  result.setName(name());
  result.setTitle(title());
  for (unsigned int k=0; k<_moments.size(); k++)
    {
    if (_moments[k].entries()==0) continue;
    result._moments[rebinnedBin(k,factors,partition)] += _moments[k];
    }
  for (unsigned int t=0; t<result._moments.size(); t++) result.updateBin(t);
  return result;
  }

  Histogram * MomentsProfile::rebinned(const std::vector<unsigned int> & factors) const
  {
  return new MomentsProfile(rebin(factors));
  }

  void MomentsProfile::print() const
  {
  std::cout << "MomentsProfile ";
  Histogram::print();
  }

  // ---------------------------------------------------------------- binary I/O

  void MomentsProfile::encodeBinary(BinaryWriter & w) const
  {
  Histogram::encodeBinary(w);
  // the non-empty bins in increasing global index (gap, entries), then their moments, quantity by quantity
  std::vector<std::size_t> nonEmpty;
  for (std::size_t k=0; k<_moments.size(); k++) if (_moments[k].entries()!=0) nonEmpty.push_back(k);
  w.writeVarUInt(nonEmpty.size());
  std::size_t next = 0;
  for (std::size_t k : nonEmpty)
    {
    w.writeVarUInt(k-next);
    w.writeVarInt(_moments[k].entries());
    next = k+1;
    }
  for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].sumOfWeights());
  for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].sumOfWeights2());
  for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].mean());
  for (int order=2; order<=4; order++)
    for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].centralSum(order));
  for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].minimum());
  for (std::size_t k : nonEmpty) w.writeFloat64(_moments[k].maximum());
  }

  void MomentsProfile::decodeBinary(BinaryReader & r, const String & profileName, unsigned int version __attribute__((unused)))
  {
  Histogram::decodeBinary(r,profileName,7);   // version 1: histogram record of version 7
  if (rank()!=1 && rank()!=2) throw Exception("A MomentsProfile must have rank 1 or 2","MomentsProfile::decodeBinary()");
  setClassName("MomentsProfile");
  setPrecision(kDouble);
  resizeMoments();
  uint64_t n = nBinsTotal();
  uint64_t nNonEmpty = r.readVarUInt();
  if (nNonEmpty > n) throw Exception("More non-empty bins than bins","MomentsProfile::decodeBinary()");
  if (8*8*nNonEmpty > r.remaining()) throw Exception("More moments than data","MomentsProfile::decodeBinary()");
  std::vector<std::size_t> indices;
  std::vector<long> entries;
  indices.reserve(nNonEmpty);
  uint64_t k = 0;
  for (uint64_t i=0; i<nNonEmpty; i++)
    {
    k += r.readVarUInt();
    if (k>=n) throw Exception("Bin index out of range","MomentsProfile::decodeBinary()");
    long count = long(r.readVarInt());
    if (count<=0) throw Exception("Invalid number of entries","MomentsProfile::decodeBinary()");
    indices.push_back(k);
    entries.push_back(count);
    k++;
    }
  const std::size_t m = indices.size();
  std::vector<double> sumW(m), sumW2(m), mean(m), m2(m), m3(m), m4(m), minimum(m), maximum(m);
  for (auto * v : {&sumW, &sumW2, &mean, &m2, &m3, &m4, &minimum, &maximum})
    for (std::size_t i=0; i<m; i++) (*v)[i] = r.readFloat64();
  for (std::size_t i=0; i<m; i++)
    _moments[indices[i]].setState(entries[i],sumW[i],sumW2[i],mean[i],m2[i],m3[i],m4[i],minimum[i],maximum[i]);
  }

  MomentsProfile operator+(const MomentsProfile & lhs, const MomentsProfile & rhs)
  {
  MomentsProfile result(lhs);
  result.add(rhs,1.0);
  return result;
  }

  MomentsProfile operator-(const MomentsProfile & lhs __attribute__((unused)), const MomentsProfile & rhs __attribute__((unused)))
  {
  throw Exception("Entries cannot be removed from a MomentsProfile","MomentsProfile operator-");
  }

} // namespace MATH
} // namespace Datum
