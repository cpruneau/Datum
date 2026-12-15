/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file RegularMesh.cpp
//! @brief Implementation of RegularMesh.
#include <cmath>
#include <string>
#include "RegularMesh.hpp"
#include "BinaryIO.hpp"
#include "Exceptions.hpp"
#include "InterpolationTools.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  RegularMesh::RegularMesh(const std::vector<double> & minima, const std::vector<double> & maxima, const std::vector<unsigned int> & nPoints)
  {
  set(minima, maxima, nPoints);
  }

  void RegularMesh::checkBounds(const std::vector<double> & minima, const std::vector<double> & maxima,
                                const std::vector<unsigned int> & nPoints, const char * source)
  {
  for (unsigned int k=0; k<minima.size(); k++)
    {
    if (!std::isfinite(minima[k]) || !std::isfinite(maxima[k]))
      throw InvalidBoundsException(minima[k], maxima[k], "Mesh boundaries must be finite", source);
    if (nPoints[k] > 1 && maxima[k] <= minima[k])
      throw InvalidBoundsException(minima[k], maxima[k], "Maximum must be larger than minimum", source);
    }
  }

  void RegularMesh::set(const std::vector<double> & minima, const std::vector<double> & maxima, const std::vector<unsigned int> & nPoints)
  {
  const char * source = "RegularMesh::set";
  if (minima.empty()) throw MathException("The mesh must have at least one axis", source);
  if (maxima.size() != minima.size() || nPoints.size() != minima.size())
    throw MathException("minima, maxima and nPoints must have the same size", source);
  unsigned long long total = 1;
  for (unsigned int n : nPoints)
    {
    if (n == 0) throw MathException("Number of points along an axis must be at least 1", source);
    total *= n;
    if (total > 0xFFFFFFFFull) throw MathException("Too many mesh nodes", source);
    }
  checkBounds(minima, maxima, nPoints, source);
  _minima = minima;
  _maxima = maxima;
  _nPoints = nPoints;
  }

  unsigned int RegularMesh::nNodes() const
  {
  if (_nPoints.empty()) return 0;
  unsigned int total = 1;
  for (unsigned int n : _nPoints) total *= n;
  return total;
  }

  void RegularMesh::checkAxis(unsigned int axis, const char * source, const char * emptyMessage) const
  {
  if (axis < _minima.size()) return;
  String message = isEmpty() ? emptyMessage : "No mesh axis ";
  message += std::to_string(axis).c_str();
  throw MathException(message, source);
  }

  double RegularMesh::minimum(unsigned int axis) const       { checkAxis(axis, __FUNCTION__); return _minima[axis]; }
  double RegularMesh::maximum(unsigned int axis) const       { checkAxis(axis, __FUNCTION__); return _maxima[axis]; }
  unsigned int RegularMesh::nPoints(unsigned int axis) const { checkAxis(axis, __FUNCTION__); return _nPoints[axis]; }

  double RegularMesh::spacing(unsigned int axis) const
  {
  checkAxis(axis, __FUNCTION__);
  return _nPoints[axis] > 1 ? (_maxima[axis] - _minima[axis])/double(_nPoints[axis] - 1) : 0.0;
  }

  double RegularMesh::coordinate(unsigned int axis, unsigned int index) const
  {
  checkAxis(axis, __FUNCTION__);
  if (index >= _nPoints[axis]) throw IndexOutOfBoundException(index, _nPoints[axis], "Node index out of range", __FUNCTION__);
  return _minima[axis] + index*spacing(axis);
  }

  std::vector<double> RegularMesh::position(const std::vector<unsigned int> & indices) const
  {
  nodeIndex(indices, __FUNCTION__);                 // checks the size and the ranges
  std::vector<double> x(indices.size());
  for (unsigned int k=0; k<indices.size(); k++) x[k] = coordinate(k, indices[k]);
  return x;
  }

  std::vector<unsigned int> RegularMesh::indices(unsigned int node) const
  {
  if (node >= nNodes()) throw IndexOutOfBoundException(node, nNodes(), "Node number out of range", __FUNCTION__);
  std::vector<unsigned int> result(_nPoints.size());
  for (unsigned int k=0; k<_nPoints.size(); k++) { result[k] = node % _nPoints[k]; node /= _nPoints[k]; }
  return result;
  }

  double RegularMesh::volume() const
  {
  double v = 1.0;
  for (unsigned int k=0; k<_minima.size(); k++) v *= _maxima[k] - _minima[k];
  return v;
  }

  double RegularMesh::random(unsigned int axis, double r) const
  {
  checkAxis(axis, __FUNCTION__);
  return _minima[axis] + (_maxima[axis] - _minima[axis])*r;
  }

  void RegularMesh::setMinima(const std::vector<double> & minima)
  {
  if (isEmpty()) throw MathException("A constant field has no mesh", __FUNCTION__);
  if (minima.size() != _minima.size()) throw MathException("Size of minima differs from the mesh rank", __FUNCTION__);
  checkBounds(minima, _maxima, _nPoints, __FUNCTION__);
  _minima = minima;
  }

  void RegularMesh::setMaxima(const std::vector<double> & maxima)
  {
  if (isEmpty()) throw MathException("A constant field has no mesh", __FUNCTION__);
  if (maxima.size() != _maxima.size()) throw MathException("Size of maxima differs from the mesh rank", __FUNCTION__);
  checkBounds(_minima, maxima, _nPoints, __FUNCTION__);
  _maxima = maxima;
  }

  void RegularMesh::setMinimum(unsigned int axis, double minimum)
  {
  checkAxis(axis, __FUNCTION__, "A constant field has no mesh axis ");
  std::vector<double> minima(_minima);
  minima[axis] = minimum;
  checkBounds(minima, _maxima, _nPoints, __FUNCTION__);
  _minima = minima;
  }

  void RegularMesh::setMaximum(unsigned int axis, double maximum)
  {
  checkAxis(axis, __FUNCTION__, "A constant field has no mesh axis ");
  std::vector<double> maxima(_maxima);
  maxima[axis] = maximum;
  checkBounds(_minima, maxima, _nPoints, __FUNCTION__);
  _maxima = maxima;
  }

  unsigned int RegularMesh::nodeIndex(const std::vector<unsigned int> & indices, const char * source) const
  {
  if (indices.size() != _nPoints.size())
    {
    String message = "Mesh of rank ";
    message += std::to_string(_nPoints.size()).c_str();
    message += " addressed with ";
    message += std::to_string(indices.size()).c_str();
    message += " index(es)";
    throw MathException(message, source);
    }
  unsigned int index  = 0;
  unsigned int stride = 1;
  for (unsigned int k=0; k<indices.size(); k++)
    {
    if (indices[k] >= _nPoints[k]) throw IndexOutOfBoundException(indices[k], _nPoints[k], "Node index out of range", source);
    index  += indices[k]*stride;
    stride *= _nPoints[k];
    }
  return index;
  }

  void RegularMesh::interpolate(const double * values, unsigned int nValues, const double * x, double * result, const char * source) const
  {
  const unsigned int n = (unsigned int) _nPoints.size();
  double spacings[16];
  std::vector<double> more;
  double * h = spacings;
  if (n > 16) { more.resize(n); h = more.data(); }
  for (unsigned int k=0; k<n; k++) h[k] = _nPoints[k] > 1 ? (_maxima[k] - _minima[k])/double(_nPoints[k] - 1) : 0.0;
  interpolateMultilinear(values, nValues, n, _nPoints.data(), _minima.data(), h, x, result, source);
  }

  double RegularMesh::interpolate(const double * values, const double * x, const char * source) const
  {
  double result = 0.0;
  interpolate(values, 1, x, &result, source);
  return result;
  }

  void RegularMesh::encodeBinary(BinaryWriter & w) const
  {
  w.writeVarUInt(_minima.size());
  for (unsigned int k=0; k<_minima.size(); k++)
    {
    w.writeFloat64(_minima[k]);
    w.writeFloat64(_maxima[k]);
    w.writeVarUInt(_nPoints[k]);
    }
  }

  void RegularMesh::decodeBinary(BinaryReader & r, const char * source)
  {
  uint64_t rank = r.readVarUInt();
  if (rank > 64) throw Exception("Invalid mesh rank", source);
  if (rank == 0) { clear(); return; }
  std::vector<double> minima(rank), maxima(rank);
  std::vector<unsigned int> nPoints(rank);
  for (uint64_t k=0; k<rank; k++)
    {
    minima[k] = r.readFloat64();
    maxima[k] = r.readFloat64();
    uint64_t n = r.readVarUInt();
    if (n == 0 || n > 0xFFFFFFFFull) throw Exception("Invalid number of points", source);
    nPoints[k] = (unsigned int) n;
    }
  set(minima, maxima, nPoints);
  }

  } // namespace MATH
} // namespace Datum
