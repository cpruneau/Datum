/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file VectorField.hpp
//! @brief Vector field of rank n and m components, constant or defined on a regular mesh: the counterpart of ScalarField.
#ifndef DATUM_MATH_VectorField
#define DATUM_MATH_VectorField
#include <iosfwd>
#include <vector>
#include "BinaryIO.hpp"
#include "RegularMesh.hpp"
#include "ScalarField.hpp"
#include "VectorFunction.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Vector field of rank n with m components (see VectorFunction), either constant or defined on a mesh: the
  //! counterpart of ScalarField for vector values (docs/VectorField.md).
  //!
  //! <b>Constant field.</b> The same vector everywhere (VectorField(name, value, rank), setValue(value)).
  //!
  //! <b>Mesh field.</b> The m components are given at the nodes of a regular mesh of rank n (RegularMesh: along axis k,
  //! nPoints(k) nodes equally spaced from minimum(k) to maximum(k)). They are stored node by node, the m components of a
  //! node together, nodes numbered with axis 0 varying fastest. Nodes are set with operator()(indices, c) or
  //! setNodeValue(indices, v), read with valueAt(indices, c) or nodeValue(indices).
  //!
  //! <b>Evaluation.</b> valueAt(x) (and evaluateInto()) interpolate the m components multilinearly, with the weights of
  //! the cell computed once for all of them; outside the mesh they are extrapolated linearly from the nearest cell, as
  //! in ScalarField. evaluateAt() returns the scalar view (the magnitude by default, see VectorFunction).
  //!
  //! <b>Derivatives.</b> derivative(axis) is the field of dv/dx_axis on the same mesh (second-order finite differences,
  //! as ScalarField::derivative()); divergence() (m = n) and curl() (n = m = 3) or scalarCurl() (n = m = 2) are fields
  //! made from it. jacobianAt() at a point is that of the interpolation (VectorFunction's numerical default).
  //!
  //! <b>Components and fields.</b> componentField(k) is a ScalarField; fromComponents() builds a field from scalar fields
  //! on one mesh (e.g. the components of a fluid velocity read separately); gradient(f) is the gradient of a ScalarField
  //! (also ScalarField::gradient()); norm() and dot() give scalar fields.
  //!
  //! @code
  //!   using namespace Datum::MATH;
  //!   VectorField u("u", {-1.0, -1.0}, {1.0, 1.0}, {21, 21}, 2);    // rank 2, 2 components, 21 x 21 nodes
  //!   for (unsigned int i=0; i<21; i++)
  //!     for (unsigned int j=0; j<21; j++)
  //!       {
  //!       std::vector<double> x = u.mesh().position({i, j});
  //!       u.setNodeValue({i, j}, {-x[1], x[0]});                        // a rotation
  //!       }
  //!   Datum::VectorND v = u.valueAt(0.3, 0.2);                          // (-0.2, 0.3)
  //!   ScalarField w = u.scalarCurl("w");                                // 2 everywhere
  //! @endcode
  //!
  class VectorField : public VectorFunction
  {
  public:

  //! @name Construction and assignment
  //! @{
  //! @brief Default constructor: constant field of rank 1 and one component, of value 0, named "Null".
  VectorField();
  //! @brief Constant field. @param name name @param value the m components (m >= 1) @param rank number of variables (>= 1)
  //! @throws MathException if value is empty or rank is 0
  VectorField(const String & name, const std::vector<double> & value, unsigned int rank=1);
  //!
  //! @brief Mesh field. @param name name @param minima lower boundary of each axis @param maxima upper boundary of each
  //! axis @param nPoints number of nodes along each axis (>= 1) @param nComponents m (>= 1) @param initialValue value of
  //! every node (m components; empty: zeros)
  //! @throws MathException as RegularMesh, if m is 0, or if initialValue is neither empty nor of size m
  //!
  VectorField(const String & name, const std::vector<double> & minima, const std::vector<double> & maxima,
              const std::vector<unsigned int> & nPoints, unsigned int nComponents,
              const std::vector<double> & initialValue=std::vector<double>());
  //! @brief Copy constructor. @param source field to copy
  VectorField(const VectorField & source) = default;
  //! @brief Assignment operator. @param rhs field to copy @return this field
  VectorField & operator=(const VectorField & rhs) = default;
  //! @brief Destructor.
  virtual ~VectorField() {}
  //! @brief Copy of the field (owned by the caller). @return copy
  VectorFunction * copyVectorFunction() const override { return new VectorField(*this); }
  //! @}

  //! @name Setting the field
  //! @{
  //! @brief Make this a constant field (the mesh is removed; the number of components becomes the size of value).
  //! @param value the components @throws MathException if value is empty
  void setValue(const std::vector<double> & value);
  //!
  //! @brief Make this a mesh field (its rank becomes the size of the vectors). @param minima lower boundaries
  //! @param maxima upper boundaries @param nPoints numbers of nodes @param nComponents m @param initialValue value of every
  //! node (empty: zeros) @throws as the constructor (unchanged)
  //!
  void setMesh(const std::vector<double> & minima, const std::vector<double> & maxima,
               const std::vector<unsigned int> & nPoints, unsigned int nComponents,
               const std::vector<double> & initialValue=std::vector<double>());
  //! @brief Set the rank of a constant field. @param rank rank (>= 1) @throws MathException if this is a mesh field and
  //! rank differs from the mesh rank
  void setRank(unsigned int rank) override;
  //! @brief Set all components of all nodes (or of the constant value) to zero.
  void reset() override;
  //! @}

  //! @name Mesh and nodes
  //! @{
  //! @brief Whether the field is constant (no mesh). @return true if constant
  bool isConstant() const { return _values.empty(); }
  //! @brief The mesh (empty for a constant field). @return mesh
  const RegularMesh & mesh() const { return _mesh; }
  //! @brief Value of a constant field. @return the m components @throws MathException if this is a mesh field
  VectorND value() const;
  //! @brief Component c of a node (of the constant value for a constant field). @param indices node index along each axis
  //! @param c component @return reference to the value @throws MathException if c >= m or the indices do not match the
  //! mesh; IndexOutOfBoundException if an index is out of range
  double & operator()(const std::vector<unsigned int> & indices, unsigned int c);
  //! @brief Component c of a node. @param indices node indices @param c component @return value
  double valueAt(const std::vector<unsigned int> & indices, unsigned int c) const;
  //! @brief The m components of a node. @param indices node indices @return components
  VectorND nodeValue(const std::vector<unsigned int> & indices) const;
  //! @brief Set the m components of a node. @param indices node indices @param value m components
  //! @throws MathException if the size of value is not m, or as operator()
  void setNodeValue(const std::vector<unsigned int> & indices, const std::vector<double> & value);
  //! @brief The values, node by node (m per node; empty for a constant field). @return values
  const std::vector<double> & values() const { return _values; }
  //! @}

  //! @name Evaluation
  //! @{
  void evaluateInto(const double * x, double * v) const override;
  using VectorFunction::valueAt;
  //! @}

  //! @name Fields derived from this one
  //! @{
  //! @brief Derivative along an axis, dv/dx_axis, on the same mesh. @param axis axis @param name name of the result
  //! @return field @throws MathException if this is a constant field or axis >= rank; DivByZeroException if the axis has
  //! a single node
  VectorField derivative(unsigned int axis, const String & name) const;
  //! @brief Divergence, sum_i dv_i/dx_i, on the same mesh. @param name name of the result @return field
  //! @throws MathException if m differs from the rank, or as derivative()
  ScalarField divergence(const String & name) const;
  //! @brief Curl, for n = m = 3, on the same mesh. @param name name of the result @return field of 3 components
  //! @throws MathException if n = m is not 3, or as derivative()
  VectorField curl(const String & name) const;
  //! @brief Curl dv2/dx1 - dv1/dx2, for n = m = 2, on the same mesh. @param name name of the result @return field
  //! @throws MathException if n = m is not 2, or as derivative()
  ScalarField scalarCurl(const String & name) const;
  //! @brief Magnitude |v| at each node. @param name name of the result @return field
  ScalarField norm(const String & name) const;
  //! @brief Scalar product with another field, node by node (same rules as operator+=). @param other field of m components
  //! @param name name of the result @return field @throws MathException if the ranks, the numbers of components or the meshes differ
  ScalarField dot(const VectorField & other, const String & name) const;
  //! @brief Component k as a ScalarField. @param k component @param name name (empty: name_k) @return field
  //! @throws MathException if k >= m
  ScalarField componentField(unsigned int k, const String & name=String()) const;
  //! @brief Component k as a Function (a ScalarField, owned by the caller). @param k component @return field
  Function * component(unsigned int k) const override;
  //!
  //! @brief Field made of scalar fields, one per component, all of the same rank. Mesh fields must share one mesh;
  //! constant ones are spread over it (all constant: a constant field). @param name name @param components the m fields
  //! @return field @throws MathException if there is no field, the ranks differ, or the meshes differ
  //!
  static VectorField fromComponents(const String & name, const std::vector<ScalarField> & components);
  //! @brief Gradient of a scalar field on its mesh (its derivatives along each axis). @param f field (a mesh field)
  //! @param name name of the result @return field of rank() components @throws MathException if f is constant, or as
  //! ScalarField::derivative()
  static VectorField gradient(const ScalarField & f, const String & name);
  //! @}

  //! @name Arithmetic
  //! As ScalarField: two constant fields give a constant field; two mesh fields must share a mesh; a constant field is
  //! spread over the mesh of the other. Ranks and numbers of components must agree. The left operand keeps its name.
  //! @{
  //! @brief Add rhs. @param rhs field @return this field @throws MathException if the fields do not match (unchanged)
  VectorField & operator+=(const VectorField & rhs);
  //! @brief Subtract rhs. @param rhs field @return this field @throws MathException if the fields do not match (unchanged)
  VectorField & operator-=(const VectorField & rhs);
  //! @brief Multiply every component by a number. @param factor factor @return this field
  VectorField & operator*=(double factor);
  //! @}

  //! @name Binary files
  //! Saved as "DTMW" records of the Datum binary format (see BinaryIO.hpp); in folders like the other classes of Math.
  //! @{
  //! @brief Tag of VectorField records. @return "DTMW"
  static const char * binaryTag() { return "DTMW"; }
  //! @brief Format version written (and highest version read). @return version
  static unsigned int binaryVersion() { return 1; }
  //! @brief Name stored in binary records. @return name()
  String binaryName() const { return name(); }
  //! @brief Write the payload after the name: title, rank, m, scalar view, constant value, mesh, node values, fits.
  //! @param w writer
  void encodeBinary(BinaryWriter & w) const;
  //! @brief Rebuild this field from a payload. @param r reader @param name stored name @param version format version
  //! @throws Exception if the data is invalid
  void decodeBinary(BinaryReader & r, const String & name, unsigned int version);
  //! @brief Write this field as one record. @param out stream (binary mode) @throws FileException if writing fails
  void writeBinary(std::ostream & out) const;
  //! @brief Read the next VectorField record of a stream (others are skipped). @param in stream @return false at the end
  bool readBinary(std::istream & in);
  //! @brief Save to a binary file. @param fileName file @param append add at the end instead of replacing it
  void saveBinary(const String & fileName, bool append=false) const;
  //! @brief Load the first field of a binary file, or the first of a name. @param fileName file @param name name (empty: first)
  void loadBinary(const String & fileName, const String & name="");
  //! @}

  protected:

  //! @brief Add sign*rhs. @param rhs field @param sign +1 or -1 @param source name of the calling function
  void combineWith(const VectorField & rhs, double sign, const char * source);
  //! @brief The values of component k at the nodes. @param k component @return n0 n1 ... values
  std::vector<double> componentValues(unsigned int k) const;
  //! @brief Set the values of component k at the nodes. @param k component @param values n0 n1 ... values
  void setComponentValues(unsigned int k, const std::vector<double> & values);

  std::vector<double> _constValue;   //!< value of a constant field (m components)
  RegularMesh _mesh;                 //!< the mesh (empty for a constant field)
  std::vector<double> _values;       //!< node values, m per node, nodes with axis 0 varying fastest (empty if constant)
  };

  //! @relates VectorField
  //! @brief Sum of two fields. @param left first field @param right second field @return left + right
  VectorField operator+(const VectorField & left, const VectorField & right);
  //! @relates VectorField
  //! @brief Difference of two fields. @param left first field @param right second field @return left - right
  VectorField operator-(const VectorField & left, const VectorField & right);
  //! @relates VectorField
  //! @brief Field times a number. @param field field @param factor factor @return field*factor
  VectorField operator*(const VectorField & field, double factor);

  } // namespace MATH
} // namespace Datum

#endif
