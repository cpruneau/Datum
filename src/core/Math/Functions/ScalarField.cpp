#include "ScalarField.hpp"
#include <cmath>
#include <string>
#include "MathExceptions.hpp"
#include "InterpolationTools.hpp"
#include "FiniteDifference.hpp"
#include "VectorField.hpp"


namespace Datum
{
  namespace MATH
  {

  ScalarField::ScalarField()
  :
  Function("Null","Null","ScalarField",1),
  _constValue(0.0),
  _mesh(), _values()
  { }

  ScalarField::ScalarField(const String & name, double value, unsigned int rank)
  :
  Function(name,name,"ScalarField",rank),
  _constValue(value),
  _mesh(), _values()
  { }

  ScalarField::ScalarField(const String & name,
                           const std::vector<double> & minima,
                           const std::vector<double> & maxima,
                           const std::vector<unsigned int> & nPoints,
                           double initialValue)
  :
  Function(name,name,"ScalarField",1),
  _constValue(0.0),
  _mesh(), _values()
  {
  setMesh(minima,maxima,nPoints,initialValue);
  }

  ScalarField::ScalarField(const String & name,
                           double xMin, double xMax, unsigned int xNPts,
                           double yMin, double yMax, unsigned int yNPts,
                           double zMin, double zMax, unsigned int zNPts,
                           double initialValue)
  :
  Function(name,name,"ScalarField",3),
  _constValue(0.0),
  _mesh(), _values()
  {
  setValue(name,xMin,xMax,xNPts,yMin,yMax,yNPts,zMin,zMax,zNPts,initialValue);
  }

  ScalarField::ScalarField(const ScalarField & source)
  :
  Function(source),
  _constValue(source._constValue),
  _mesh(source._mesh),
  _values(source._values)
  { }

  ScalarField & ScalarField::operator=(const ScalarField & rhs)
  {
  if (this!=&rhs)
    {
    Function::operator=(rhs);
    _constValue = rhs._constValue;
    _mesh       = rhs._mesh;
    _values     = rhs._values;
    }
  return *this;
  }

  // ---------------------------------------------------------------- setting the field

  void ScalarField::setValue(double value)
  {
  _mesh.clear();
  _values.clear();
  _constValue = value;
  }

  void ScalarField::setValue(const ScalarField & source)
  {
  if (this==&source) return;
  Function::operator=(source);
  _constValue = source._constValue;
  _mesh       = source._mesh;
  _values     = source._values;
  }

  void ScalarField::setValue(const String & name,
                             double xMin, double xMax, unsigned int xNPts,
                             double initialValue)
  {
  if (xMax<=xMin) throw InvalidBoundsException(xMin,xMax,"Invalid input: xMin>=xMax",__FUNCTION__);
  setMesh({xMin},{xMax},{xNPts<1 ? 1u : xNPts},initialValue);
  setName(name);
  setTitle(name);
  }

  void ScalarField::setValue(const String & name,
                             double xMin, double xMax, unsigned int xNPts,
                             double yMin, double yMax, unsigned int yNPts,
                             double initialValue)
  {
  if (xMax<=xMin) throw InvalidBoundsException(xMin,xMax,"Invalid input: xMin>=xMax",__FUNCTION__);
  if (yMax<=yMin) throw InvalidBoundsException(yMin,yMax,"Invalid input: yMin>=yMax",__FUNCTION__);
  setMesh({xMin,yMin},{xMax,yMax},{xNPts<1 ? 1u : xNPts, yNPts<1 ? 1u : yNPts},initialValue);
  setName(name);
  setTitle(name);
  }

  void ScalarField::setValue(const String & name,
                             double xMin, double xMax, unsigned int xNPts,
                             double yMin, double yMax, unsigned int yNPts,
                             double zMin, double zMax, unsigned int zNPts,
                             double initialValue)
  {
  if (xMax<=xMin) throw InvalidBoundsException(xMin,xMax,"Invalid input: xMin>=xMax",__FUNCTION__);
  if (yMax<=yMin) throw InvalidBoundsException(yMin,yMax,"Invalid input: yMin>=yMax",__FUNCTION__);
  if (zMax<=zMin) throw InvalidBoundsException(zMin,zMax,"Invalid input: zMin>=zMax",__FUNCTION__);
  setMesh({xMin,yMin,zMin},{xMax,yMax,zMax},
          {xNPts<1 ? 1u : xNPts, yNPts<1 ? 1u : yNPts, zNPts<1 ? 1u : zNPts},
          initialValue);
  setName(name);
  setTitle(name);
  }

  void ScalarField::setMesh(const std::vector<double> & minima,
                            const std::vector<double> & maxima,
                            const std::vector<unsigned int> & nPoints,
                            double initialValue)
  {
  RegularMesh mesh(minima,maxima,nPoints);             // validates; this field is unchanged if it throws
  Function::setRank(mesh.rank());
  _mesh = mesh;
  _values.assign(mesh.nNodes(),initialValue);
  _constValue = 0.0;
  }

  void ScalarField::setRank(unsigned int rank)
  {
  if (!isConstant() && rank!=_mesh.rank())
    throw MathException("Cannot change the rank of a mesh field: use setMesh()",__FUNCTION__);
  Function::setRank(rank);
  }

  void ScalarField::reset()
  {
  _constValue = 0.0;
  for (auto & v : _values) v = 0.0;
  }

  // ---------------------------------------------------------------- mesh boundaries and nodes

  void ScalarField::checkAxis(unsigned int axis, const char * source) const
  {
  _mesh.checkAxis(axis,source,"A constant field has no mesh axis ");
  }

  void ScalarField::checkBounds(const std::vector<double> & minima, const std::vector<double> & maxima, const char * source) const
  {
  RegularMesh::checkBounds(minima,maxima,_mesh.nPoints(),source);
  }

  double ScalarField::minimum(unsigned int axis) const       { checkAxis(axis,__FUNCTION__); return _mesh.minimum(axis); }
  double ScalarField::maximum(unsigned int axis) const       { checkAxis(axis,__FUNCTION__); return _mesh.maximum(axis); }
  unsigned int ScalarField::nPoints(unsigned int axis) const { checkAxis(axis,__FUNCTION__); return _mesh.nPoints(axis); }
  double ScalarField::spacing(unsigned int axis) const       { checkAxis(axis,__FUNCTION__); return _mesh.spacing(axis); }

  double ScalarField::coordinate(unsigned int axis, unsigned int index) const
  {
  checkAxis(axis,__FUNCTION__);
  return _mesh.coordinate(axis,index);
  }

  void ScalarField::setMinima(const std::vector<double> & minima)         { _mesh.setMinima(minima); }
  void ScalarField::setMaxima(const std::vector<double> & maxima)         { _mesh.setMaxima(maxima); }
  void ScalarField::setMinimum(unsigned int axis, double minimum)         { _mesh.setMinimum(axis,minimum); }
  void ScalarField::setMaximum(unsigned int axis, double maximum)         { _mesh.setMaximum(axis,maximum); }
  double ScalarField::volume() const                                      { return _mesh.volume(); }

  double ScalarField::random(unsigned int axis, double r) const
  {
  checkAxis(axis,__FUNCTION__);
  return _mesh.random(axis,r);
  }

  // ---------------------------------------------------------------- node values

  unsigned int ScalarField::nodeIndex(const std::vector<unsigned int> & indices, const char * source) const
  {
  return _mesh.nodeIndex(indices,source);
  }

  double & ScalarField::operator()(unsigned int i)
  {
  if (isConstant()) return _constValue;
  return _values[nodeIndex({i},__FUNCTION__)];
  }

  double & ScalarField::operator()(unsigned int i, unsigned int j)
  {
  if (isConstant()) return _constValue;
  return _values[nodeIndex({i,j},__FUNCTION__)];
  }

  double & ScalarField::operator()(unsigned int i, unsigned int j, unsigned int k)
  {
  if (isConstant()) return _constValue;
  return _values[nodeIndex({i,j,k},__FUNCTION__)];
  }

  double & ScalarField::operator()(const std::vector<unsigned int> & indices)
  {
  if (isConstant()) return _constValue;
  return _values[nodeIndex(indices,__FUNCTION__)];
  }

  double ScalarField::valueAt(const std::vector<unsigned int> & indices) const
  {
  if (isConstant()) return _constValue;
  return _values[nodeIndex(indices,__FUNCTION__)];
  }

  double ScalarField::valueAt(unsigned int i, unsigned int j, unsigned int k) const
  {
  return valueAt(std::vector<unsigned int>{i,j,k});
  }

  double ScalarField::valueAt(double x, double y, double z) const
  {
  return interpolate(x,y,z);
  }

  double ScalarField::value() const
  {
  if (!isConstant()) throw MathException("Not a constant field: specify a position or node indices",__FUNCTION__);
  return _constValue;
  }

  // ---------------------------------------------------------------- evaluation and interpolation

  double ScalarField::interpolateMesh(const double * x, const char * source) const
  {
  // multilinear interpolation (InterpolationTools.hpp); linear extrapolation beyond the edges
  return _mesh.interpolate(_values.data(),x,source);
  }

  double ScalarField::interpolate(double x) const
  {
  checkRank(1,__FUNCTION__);
  return isConstant() ? _constValue : interpolateMesh(&x,__FUNCTION__);
  }

  double ScalarField::interpolate(double x1, double x2) const
  {
  checkRank(2,__FUNCTION__);
  double x[2] = {x1,x2};
  return isConstant() ? _constValue : interpolateMesh(x,__FUNCTION__);
  }

  double ScalarField::interpolate(double x1, double x2, double x3) const
  {
  checkRank(3,__FUNCTION__);
  double x[3] = {x1,x2,x3};
  return isConstant() ? _constValue : interpolateMesh(x,__FUNCTION__);
  }

  double ScalarField::interpolate(const std::vector<double> & x) const
  {
  checkRank(x.size(),__FUNCTION__);
  return isConstant() ? _constValue : interpolateMesh(x.data(),__FUNCTION__);
  }

  double ScalarField::evaluateAt(double x) const                          { return interpolate(x); }
  double ScalarField::evaluateAt(double x1, double x2) const              { return interpolate(x1,x2); }
  double ScalarField::evaluateAt(double x1, double x2, double x3) const   { return interpolate(x1,x2,x3); }
  double ScalarField::evaluateAt(const std::vector<double> & x) const     { return interpolate(x); }

  // ---------------------------------------------------------------- derivatives

  VectorField ScalarField::gradient(const String & name) const
  {
  return VectorField::gradient(*this,name);
  }

  ScalarField ScalarField::derivative(unsigned int axis, const String & name) const
  {
  checkAxis(axis,__FUNCTION__);
  const unsigned int n = _mesh.nPoints(axis);
  if (n<=1) throw DivByZeroException("nPoints<=1","Too few points along the axis",__FUNCTION__);
  ScalarField result(*this);
  result.setName(name);
  result.setTitle(name);
  // at each node, the derivative of the parabola through it and its neighbors along the axis (one-sided at the ends;
  // linear with two nodes): FiniteDifference.hpp
  result._values = derivativeOnGrid(_values,_mesh.nPoints(),axis,spacing(axis),1,2);
  return result;
  }
  void ScalarField::encodeBinary(BinaryWriter & w) const
  {
  w.writeString(title());
  w.writeVarUInt(rank());
  w.writeFloat64(_constValue);
  _mesh.encodeBinary(w);                   // mesh rank (0 for a constant field), then each axis
  if (!isConstant()) writeDoubles(w,_values);
  _fits.encodeBinary(w);   // format version 2: fits attached
  }

  void ScalarField::decodeBinary(BinaryReader & r, const String & fieldName, unsigned int version)
  {
  setName(fieldName);
  setTitle(r.readString());
  uint64_t rank = r.readVarUInt();
  double constValue = r.readFloat64();
  uint64_t meshRank = r.readVarUInt();
  if (rank==0 || rank > 64 || meshRank > 64) throw Exception("Invalid rank","ScalarField::decodeBinary()");
  if (meshRank==0)
    {
    setValue(constValue);
    setRank((unsigned int)rank);
    if (version>=2) _fits.decodeBinary(r);
    return;
    }
  if (meshRank!=rank) throw Exception("Mesh rank differs from the rank","ScalarField::decodeBinary()");
  std::vector<double> minima(meshRank), maxima(meshRank);
  std::vector<unsigned int> nPoints(meshRank);
  for (uint64_t k=0; k<meshRank; k++)
    {
    minima[k] = r.readFloat64();
    maxima[k] = r.readFloat64();
    uint64_t n = r.readVarUInt();
    if (n==0 || n > 0xFFFFFFFFull) throw Exception("Invalid number of points","ScalarField::decodeBinary()");
    nPoints[k] = (unsigned int) n;
    }
  std::vector<double> values = readDoubles(r);
  setMesh(minima,maxima,nPoints);                    // validates the mesh
  if (values.size()!=_values.size()) throw Exception("Number of values differs from the number of nodes","ScalarField::decodeBinary()");
  _values = values;
  _constValue = constValue;
  if (version>=2) _fits.decodeBinary(r);
  }

  void ScalarField::writeBinary(std::ostream & out) const                     { writeBinaryObject(out,*this); }
  bool ScalarField::readBinary(std::istream & in)                             { return readBinaryObject(in,*this); }
  void ScalarField::saveBinary(const String & fileName, bool append) const    { saveBinaryObject(fileName,*this,append); }
  void ScalarField::loadBinary(const String & fileName, const String & name)   { loadBinaryObject(fileName,*this,name); }
  void ScalarField::saveBinary(const String & fileName, const std::vector<ScalarField> & objects) { saveBinaryObjects(fileName,objects); }
  std::vector<ScalarField> ScalarField::loadAllBinary(const String & fileName)       { return loadAllBinaryObjects<ScalarField>(fileName); }


  void ScalarField::combineWith(const ScalarField & rhs, double sign, const char * source)
  {
  if (rank()!=rhs.rank()) throw MathException("Fields have different ranks",source);
  if (rhs.isConstant())
    {
    if (isConstant()) _constValue += sign*rhs._constValue;
    else for (auto & v : _values) v += sign*rhs._constValue;
    return;
    }
  if (isConstant())
    {
    // constant +- mesh: the result is defined on the mesh of rhs
    std::vector<double> values(rhs._values.size());
    for (std::size_t k=0; k<values.size(); k++) values[k] = _constValue + sign*rhs._values[k];
    _mesh = rhs._mesh; _values.swap(values); _constValue = 0.0;
    return;
    }
  if (_mesh!=rhs._mesh)
    throw MathException("Fields are defined on different meshes",source);
  for (std::size_t k=0; k<_values.size(); k++) _values[k] += sign*rhs._values[k];
  }

  ScalarField & ScalarField::operator+=(const ScalarField & rhs) { combineWith(rhs,+1.0,__FUNCTION__); return *this; }
  ScalarField & ScalarField::operator-=(const ScalarField & rhs) { combineWith(rhs,-1.0,__FUNCTION__); return *this; }

  ScalarField operator+(const ScalarField & left, const ScalarField & right) { ScalarField r(left); r += right; return r; }
  ScalarField operator-(const ScalarField & left, const ScalarField & right) { ScalarField r(left); r -= right; return r; }

  } // namespace MATH
} // namespace Datum
