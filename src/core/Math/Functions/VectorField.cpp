/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file VectorField.cpp
//! @brief Implementation of VectorField.
#include <cmath>
#include <string>
#include "VectorField.hpp"
#include "FiniteDifference.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  // ---------------------------------------------------------------- construction

  VectorField::VectorField()
  :
  VectorFunction(String("Null"), String("Null"), String("VectorField"), 1, 1),
  _constValue(1, 0.0), _mesh(), _values()
  { }

  VectorField::VectorField(const String & name, const std::vector<double> & value, unsigned int rank)
  :
  VectorFunction(name, name, String("VectorField"), rank, value.empty() ? 1u : (unsigned int) value.size()),
  _constValue(value), _mesh(), _values()
  {
  if (value.empty()) throw MathException("A vector field needs at least one component", __FUNCTION__);
  }

  VectorField::VectorField(const String & name, const std::vector<double> & minima, const std::vector<double> & maxima,
                           const std::vector<unsigned int> & nPoints, unsigned int nComponents,
                           const std::vector<double> & initialValue)
  :
  VectorFunction(name, name, String("VectorField"), 1, nComponents == 0 ? 1u : nComponents),
  _constValue(), _mesh(), _values()
  {
  if (nComponents == 0) throw MathException("A vector field needs at least one component", __FUNCTION__);
  setMesh(minima, maxima, nPoints, nComponents, initialValue);
  }

  void VectorField::setValue(const std::vector<double> & value)
  {
  if (value.empty()) throw MathException("A vector field needs at least one component", __FUNCTION__);
  _mesh.clear();
  _values.clear();
  _constValue = value;
  _nComponents = (unsigned int) value.size();
  if (_viewed >= _nComponents) _viewed = 0;
  }

  void VectorField::setMesh(const std::vector<double> & minima, const std::vector<double> & maxima,
                            const std::vector<unsigned int> & nPoints, unsigned int nComponents,
                            const std::vector<double> & initialValue)
  {
  if (nComponents == 0) throw MathException("A vector field needs at least one component", __FUNCTION__);
  if (!initialValue.empty() && initialValue.size() != nComponents)
    throw MathException("The initial value must have as many components as the field", __FUNCTION__);
  RegularMesh mesh(minima, maxima, nPoints);       // validates; unchanged if it throws
  unsigned long long total = (unsigned long long) mesh.nNodes()*nComponents;
  if (total > 0xFFFFFFFFull) throw MathException("Too many values", __FUNCTION__);
  Function::setRank(mesh.rank());
  _mesh = mesh;
  _nComponents = nComponents;
  if (_viewed >= _nComponents) _viewed = 0;
  _values.assign(total, 0.0);
  if (!initialValue.empty())
    for (std::size_t i=0; i<_values.size(); i++) _values[i] = initialValue[i % nComponents];
  _constValue.clear();
  }

  void VectorField::setRank(unsigned int rank)
  {
  if (!isConstant() && rank != _mesh.rank())
    throw MathException("Cannot change the rank of a mesh field: use setMesh()", __FUNCTION__);
  Function::setRank(rank);
  }

  void VectorField::reset()
  {
  for (auto & v : _constValue) v = 0.0;
  for (auto & v : _values) v = 0.0;
  }

  // ---------------------------------------------------------------- nodes

  VectorND VectorField::value() const
  {
  if (!isConstant()) throw MathException("Not a constant field: specify a position or node indices", __FUNCTION__);
  return VectorND(_constValue);
  }

  double & VectorField::operator()(const std::vector<unsigned int> & indices, unsigned int c)
  {
  checkComponent(c, __FUNCTION__);
  if (isConstant()) return _constValue[c];
  return _values[std::size_t(_mesh.nodeIndex(indices, __FUNCTION__))*_nComponents + c];
  }

  double VectorField::valueAt(const std::vector<unsigned int> & indices, unsigned int c) const
  {
  checkComponent(c, __FUNCTION__);
  if (isConstant()) return _constValue[c];
  return _values[std::size_t(_mesh.nodeIndex(indices, __FUNCTION__))*_nComponents + c];
  }

  VectorND VectorField::nodeValue(const std::vector<unsigned int> & indices) const
  {
  if (isConstant()) return VectorND(_constValue);
  std::size_t first = std::size_t(_mesh.nodeIndex(indices, __FUNCTION__))*_nComponents;
  return VectorND(std::vector<double>(_values.begin() + first, _values.begin() + first + _nComponents));
  }

  void VectorField::setNodeValue(const std::vector<unsigned int> & indices, const std::vector<double> & value)
  {
  if (value.size() != _nComponents) throw MathException("The value must have as many components as the field", __FUNCTION__);
  if (isConstant()) { _constValue = value; return; }
  std::size_t first = std::size_t(_mesh.nodeIndex(indices, __FUNCTION__))*_nComponents;
  for (unsigned int c=0; c<_nComponents; c++) _values[first + c] = value[c];
  }

  // ---------------------------------------------------------------- evaluation

  void VectorField::evaluateInto(const double * x, double * v) const
  {
  if (isConstant())
    {
    for (unsigned int k=0; k<rank(); k++)
      if (!std::isfinite(x[k])) throw MathException("Coordinate is not finite", "VectorField::evaluateInto");
    for (unsigned int c=0; c<_nComponents; c++) v[c] = _constValue[c];
    return;
    }
  _mesh.interpolate(_values.data(), _nComponents, x, v, "VectorField::evaluateInto");
  }

  // ---------------------------------------------------------------- fields derived from this one

  std::vector<double> VectorField::componentValues(unsigned int k) const
  {
  std::vector<double> values(_mesh.nNodes());
  for (std::size_t i=0; i<values.size(); i++) values[i] = _values[i*_nComponents + k];
  return values;
  }

  void VectorField::setComponentValues(unsigned int k, const std::vector<double> & values)
  {
  for (std::size_t i=0; i<values.size(); i++) _values[i*_nComponents + k] = values[i];
  }

  VectorField VectorField::derivative(unsigned int axis, const String & name) const
  {
  if (isConstant()) throw MathException("A constant field has no mesh axis", __FUNCTION__);
  _mesh.checkAxis(axis, __FUNCTION__);
  if (_mesh.nPoints(axis) <= 1) throw DivByZeroException("nPoints<=1", "Too few points along the axis", __FUNCTION__);
  VectorField result(*this);
  result.setName(name);
  result.setTitle(name);
  result.clearFits();
  for (unsigned int k=0; k<_nComponents; k++)
    result.setComponentValues(k, derivativeOnGrid(componentValues(k), _mesh.nPoints(), axis, _mesh.spacing(axis), 1, 2));
  return result;
  }

  ScalarField VectorField::componentField(unsigned int k, const String & name) const
  {
  checkComponent(k, __FUNCTION__);
  String fieldName = name.length() > 0 ? name : this->name() + String("_") + String(std::to_string(k).c_str());
  if (isConstant()) return ScalarField(fieldName, _constValue[k], rank());
  ScalarField field(fieldName, _mesh.minima(), _mesh.maxima(), _mesh.nPoints());
  std::vector<double> values = componentValues(k);
  unsigned int node = 0;
  for (double v : values) field(_mesh.indices(node++)) = v;
  return field;
  }

  Function * VectorField::component(unsigned int k) const
  {
  return new ScalarField(componentField(k));
  }

  ScalarField VectorField::divergence(const String & name) const
  {
  if (_nComponents != rank()) throw MathException("The divergence needs as many components as variables", __FUNCTION__);
  if (isConstant()) return ScalarField(name, 0.0, rank());
  ScalarField result(name, _mesh.minima(), _mesh.maxima(), _mesh.nPoints());
  std::vector<double> sum(_mesh.nNodes(), 0.0);
  for (unsigned int a=0; a<rank(); a++)
    {
    if (_mesh.nPoints(a) <= 1) continue;                 // constant along that axis
    std::vector<double> d = derivativeOnGrid(componentValues(a), _mesh.nPoints(), a, _mesh.spacing(a), 1, 2);
    for (std::size_t i=0; i<sum.size(); i++) sum[i] += d[i];
    }
  for (unsigned int node=0; node<sum.size(); node++) result(_mesh.indices(node)) = sum[node];
  return result;
  }

  namespace
  {
  //! d v_component / d x_axis at the nodes (0 along an axis of one node).
  std::vector<double> partial(const RegularMesh & mesh, const std::vector<double> & component, unsigned int axis)
  {
  if (mesh.nPoints(axis) <= 1) return std::vector<double>(component.size(), 0.0);
  return derivativeOnGrid(component, mesh.nPoints(), axis, mesh.spacing(axis), 1, 2);
  }
  }

  VectorField VectorField::curl(const String & name) const
  {
  if (_nComponents != 3 || rank() != 3) throw MathException("curl() needs 3 components of 3 variables (scalarCurl(): 2)", __FUNCTION__);
  if (isConstant()) return VectorField(name, {0.0, 0.0, 0.0}, 3);
  VectorField result(name, _mesh.minima(), _mesh.maxima(), _mesh.nPoints(), 3);
  std::vector<double> v1 = componentValues(0), v2 = componentValues(1), v3 = componentValues(2);
  std::vector<double> d32 = partial(_mesh, v3, 1), d23 = partial(_mesh, v2, 2);
  std::vector<double> d13 = partial(_mesh, v1, 2), d31 = partial(_mesh, v3, 0);
  std::vector<double> d21 = partial(_mesh, v2, 0), d12 = partial(_mesh, v1, 1);
  for (std::size_t i=0; i<v1.size(); i++)
    {
    result._values[3*i]     = d32[i] - d23[i];
    result._values[3*i + 1] = d13[i] - d31[i];
    result._values[3*i + 2] = d21[i] - d12[i];
    }
  return result;
  }

  ScalarField VectorField::scalarCurl(const String & name) const
  {
  if (_nComponents != 2 || rank() != 2) throw MathException("scalarCurl() needs 2 components of 2 variables (curl(): 3)", __FUNCTION__);
  if (isConstant()) return ScalarField(name, 0.0, 2);
  ScalarField result(name, _mesh.minima(), _mesh.maxima(), _mesh.nPoints());
  std::vector<double> d21 = partial(_mesh, componentValues(1), 0), d12 = partial(_mesh, componentValues(0), 1);
  for (unsigned int node=0; node<d21.size(); node++) result(_mesh.indices(node)) = d21[node] - d12[node];
  return result;
  }

  ScalarField VectorField::norm(const String & name) const
  {
  auto magnitude = [this](const double * v)
    { double s = 0.0; for (unsigned int c=0; c<_nComponents; c++) s += v[c]*v[c]; return std::sqrt(s); };
  if (isConstant()) return ScalarField(name, magnitude(_constValue.data()), rank());
  ScalarField result(name, _mesh.minima(), _mesh.maxima(), _mesh.nPoints());
  for (unsigned int node=0; node<_mesh.nNodes(); node++) result(_mesh.indices(node)) = magnitude(&_values[std::size_t(node)*_nComponents]);
  return result;
  }

  ScalarField VectorField::dot(const VectorField & other, const String & name) const
  {
  if (rank() != other.rank()) throw MathException("Fields have different ranks", __FUNCTION__);
  if (_nComponents != other._nComponents) throw MathException("Fields have different numbers of components", __FUNCTION__);
  if (!isConstant() && !other.isConstant() && _mesh != other._mesh) throw MathException("Fields are defined on different meshes", __FUNCTION__);
  const VectorField & meshField = isConstant() ? other : *this;
  auto at = [this](const VectorField & f, unsigned int node, unsigned int c)
    { return f.isConstant() ? f._constValue[c] : f._values[std::size_t(node)*_nComponents + c]; };
  if (meshField.isConstant())
    {
    double s = 0.0;
    for (unsigned int c=0; c<_nComponents; c++) s += _constValue[c]*other._constValue[c];
    return ScalarField(name, s, rank());
    }
  ScalarField result(name, meshField._mesh.minima(), meshField._mesh.maxima(), meshField._mesh.nPoints());
  for (unsigned int node=0; node<meshField._mesh.nNodes(); node++)
    {
    double s = 0.0;
    for (unsigned int c=0; c<_nComponents; c++) s += at(*this, node, c)*at(other, node, c);
    result(meshField._mesh.indices(node)) = s;
    }
  return result;
  }

  VectorField VectorField::fromComponents(const String & name, const std::vector<ScalarField> & components)
  {
  if (components.empty()) throw MathException("A vector field needs at least one component", __FUNCTION__);
  unsigned int rank = components[0].rank();
  const ScalarField * meshField = nullptr;
  for (const ScalarField & f : components)
    {
    if (f.rank() != rank) throw MathException("The components have different ranks", __FUNCTION__);
    if (f.isConstant()) continue;
    if (!meshField) meshField = &f;
    else if (f.mesh() != meshField->mesh()) throw MathException("The components are defined on different meshes", __FUNCTION__);
    }
  unsigned int m = (unsigned int) components.size();
  if (!meshField)
    {
    std::vector<double> value(m);
    for (unsigned int c=0; c<m; c++) value[c] = components[c].value();
    return VectorField(name, value, rank);
    }
  const RegularMesh & mesh = meshField->mesh();
  VectorField result(name, mesh.minima(), mesh.maxima(), mesh.nPoints(), m);
  for (unsigned int node=0; node<mesh.nNodes(); node++)
    {
    std::vector<unsigned int> indices = mesh.indices(node);
    for (unsigned int c=0; c<m; c++)
      result._values[std::size_t(node)*m + c] = components[c].isConstant() ? components[c].value() : components[c].valueAt(indices);
    }
  return result;
  }

  VectorField VectorField::gradient(const ScalarField & f, const String & name)
  {
  if (f.isConstant()) throw MathException("The gradient of a constant field is 0: give it a mesh", __FUNCTION__);
  const RegularMesh & mesh = f.mesh();
  VectorField result(name, mesh.minima(), mesh.maxima(), mesh.nPoints(), mesh.rank());
  std::vector<double> values(mesh.nNodes());
  for (unsigned int node=0; node<mesh.nNodes(); node++) values[node] = f.valueAt(mesh.indices(node));
  for (unsigned int a=0; a<mesh.rank(); a++)
    {
    if (mesh.nPoints(a) <= 1) throw DivByZeroException("nPoints<=1", "Too few points along the axis", __FUNCTION__);
    result.setComponentValues(a, derivativeOnGrid(values, mesh.nPoints(), a, mesh.spacing(a), 1, 2));
    }
  return result;
  }

  // ---------------------------------------------------------------- arithmetic

  void VectorField::combineWith(const VectorField & rhs, double sign, const char * source)
  {
  if (rank() != rhs.rank()) throw MathException("Fields have different ranks", source);
  if (_nComponents != rhs._nComponents) throw MathException("Fields have different numbers of components", source);
  const unsigned int m = _nComponents;
  if (rhs.isConstant())
    {
    if (isConstant()) for (unsigned int c=0; c<m; c++) _constValue[c] += sign*rhs._constValue[c];
    else for (std::size_t i=0; i<_values.size(); i++) _values[i] += sign*rhs._constValue[i % m];
    return;
    }
  if (isConstant())
    {
    // constant +- mesh: the result is defined on the mesh of rhs
    std::vector<double> values(rhs._values.size());
    for (std::size_t i=0; i<values.size(); i++) values[i] = _constValue[i % m] + sign*rhs._values[i];
    _mesh = rhs._mesh; _values.swap(values); _constValue.clear();
    return;
    }
  if (_mesh != rhs._mesh) throw MathException("Fields are defined on different meshes", source);
  for (std::size_t i=0; i<_values.size(); i++) _values[i] += sign*rhs._values[i];
  }

  VectorField & VectorField::operator+=(const VectorField & rhs) { combineWith(rhs, +1.0, __FUNCTION__); return *this; }
  VectorField & VectorField::operator-=(const VectorField & rhs) { combineWith(rhs, -1.0, __FUNCTION__); return *this; }

  VectorField & VectorField::operator*=(double factor)
  {
  for (auto & v : _constValue) v *= factor;
  for (auto & v : _values) v *= factor;
  return *this;
  }

  VectorField operator+(const VectorField & left, const VectorField & right) { VectorField r(left); r += right; return r; }
  VectorField operator-(const VectorField & left, const VectorField & right) { VectorField r(left); r -= right; return r; }
  VectorField operator*(const VectorField & field, double factor)          { VectorField r(field); r *= factor; return r; }

  // ---------------------------------------------------------------- binary files

  void VectorField::encodeBinary(BinaryWriter & w) const
  {
  w.writeString(title());
  w.writeVarUInt(rank());
  w.writeVarUInt(_nComponents);
  w.writeVarUInt(_view == kComponent ? 1 : 0);
  w.writeVarUInt(_viewed);
  writeDoubles(w, _constValue);             // empty for a mesh field
  _mesh.encodeBinary(w);                    // rank 0 for a constant field
  if (!isConstant()) writeDoubles(w, _values);
  _fits.encodeBinary(w);
  }

  void VectorField::decodeBinary(BinaryReader & r, const String & fieldName, unsigned int version)
  {
  (void) version;
  const char * source = "VectorField::decodeBinary()";
  String fieldTitle = r.readString();
  uint64_t rank = r.readVarUInt(), m = r.readVarUInt(), view = r.readVarUInt(), viewed = r.readVarUInt();
  if (rank == 0 || rank > 64 || m == 0 || m > 0xFFFFFFull || view > 1 || viewed >= m) throw Exception("Invalid vector field", source);
  std::vector<double> constValue = readDoubles(r);
  RegularMesh mesh;
  mesh.decodeBinary(r, source);
  if (mesh.isEmpty())
    {
    if (constValue.size() != m) throw Exception("Constant value of the wrong size", source);
    setValue(constValue);
    setRank((unsigned int) rank);
    }
  else
    {
    if (mesh.rank() != rank) throw Exception("Mesh rank differs from the rank", source);
    std::vector<double> values = readDoubles(r);
    setMesh(mesh.minima(), mesh.maxima(), mesh.nPoints(), (unsigned int) m);
    if (values.size() != _values.size()) throw Exception("Number of values differs from the number of nodes", source);
    _values = values;
    }
  setName(fieldName);
  setTitle(fieldTitle);
  setScalarView(view == 1 ? kComponent : kMagnitude, (unsigned int) viewed);
  _fits.decodeBinary(r);
  }

  void VectorField::writeBinary(std::ostream & out) const                      { writeBinaryObject(out, *this); }
  bool VectorField::readBinary(std::istream & in)                              { return readBinaryObject(in, *this); }
  void VectorField::saveBinary(const String & fileName, bool append) const     { saveBinaryObject(fileName, *this, append); }
  void VectorField::loadBinary(const String & fileName, const String & name)   { loadBinaryObject(fileName, *this, name); }

  } // namespace MATH
} // namespace Datum
