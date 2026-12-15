/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file RegularMesh.hpp
//! @brief A regular mesh of any rank: the geometry shared by ScalarField and VectorField.
#ifndef DATUM_MATH_RegularMesh
#define DATUM_MATH_RegularMesh
#include <vector>
#include "String.hpp"

namespace Datum
{
  class BinaryWriter;
  class BinaryReader;

  namespace MATH
  {

  //!
  //! @brief Regular mesh of rank n: along axis k, nPoints(k) nodes equally spaced from minimum(k) to maximum(k), both
  //! included (a single node, at minimum(k), if nPoints(k) is 1). The nodes are numbered with axis 0 varying fastest.
  //!
  //! The mesh holds the geometry only; the fields defined on it (ScalarField, one value per node; VectorField, m values
  //! per node) hold their values, and interpolate them with interpolate(). An empty mesh (rank 0) is that of a constant
  //! field.
  //!
  //! @code
  //!   Datum::MATH::RegularMesh mesh({0.0, 0.0}, {1.0, 2.0}, {11, 21});    // 231 nodes
  //!   double x = mesh.coordinate(1, 4);                                  // 0.4
  //!   unsigned int node = mesh.nodeIndex({3, 4});                        // 3 + 11*4
  //! @endcode
  //!
  class RegularMesh
  {
  public:

  //! @brief Empty mesh (rank 0).
  RegularMesh() {}
  //! @brief Mesh of the rank of the vectors. @param minima lower boundary of each axis @param maxima upper boundary of
  //! each axis @param nPoints number of nodes along each axis (>= 1)
  //! @throws MathException if the vectors are empty or differ in size, an nPoints is 0, or there are too many nodes;
  //! InvalidBoundsException if a boundary is not finite, or maximum <= minimum on an axis with more than one node
  RegularMesh(const std::vector<double> & minima, const std::vector<double> & maxima, const std::vector<unsigned int> & nPoints);

  //! @brief Set the mesh (see the constructor); unchanged if it throws. @param minima lower boundaries @param maxima upper
  //! boundaries @param nPoints numbers of nodes
  void set(const std::vector<double> & minima, const std::vector<double> & maxima, const std::vector<unsigned int> & nPoints);
  //! @brief Make the mesh empty.
  void clear() { _minima.clear(); _maxima.clear(); _nPoints.clear(); }

  //! @brief Number of axes (0 for an empty mesh). @return rank
  unsigned int rank() const { return (unsigned int) _nPoints.size(); }
  //! @brief Whether the mesh is empty. @return true if it has no axis
  bool isEmpty() const { return _nPoints.empty(); }
  //! @brief Total number of nodes (0 for an empty mesh). @return number of nodes
  unsigned int nNodes() const;

  //! @brief Lower boundaries. @return minima
  const std::vector<double> & minima() const { return _minima; }
  //! @brief Upper boundaries. @return maxima
  const std::vector<double> & maxima() const { return _maxima; }
  //! @brief Numbers of nodes. @return numbers of nodes
  const std::vector<unsigned int> & nPoints() const { return _nPoints; }
  //! @brief Lower boundary of an axis. @param axis axis @return minimum @throws MathException if axis >= rank()
  double minimum(unsigned int axis) const;
  //! @brief Upper boundary of an axis. @param axis axis @return maximum @throws MathException if axis >= rank()
  double maximum(unsigned int axis) const;
  //! @brief Number of nodes of an axis. @param axis axis @return number of nodes @throws MathException if axis >= rank()
  unsigned int nPoints(unsigned int axis) const;
  //! @brief Distance between consecutive nodes (0 for an axis of one node). @param axis axis @return spacing
  //! @throws MathException if axis >= rank()
  double spacing(unsigned int axis) const;
  //! @brief Coordinate of a node along an axis. @param axis axis @param index node index @return coordinate
  //! @throws MathException if axis >= rank(); IndexOutOfBoundException if index >= nPoints(axis)
  double coordinate(unsigned int axis, unsigned int index) const;
  //! @brief Coordinates of a node. @param indices node index along each axis @return coordinates
  //! @throws MathException if the size differs from the rank; IndexOutOfBoundException if an index is out of range
  std::vector<double> position(const std::vector<unsigned int> & indices) const;
  //! @brief Indices along each axis of the node of a number. @param node node number (< nNodes()) @return indices
  //! @throws IndexOutOfBoundException if node >= nNodes()
  std::vector<unsigned int> indices(unsigned int node) const;
  //! @brief Product of the ranges (maximum - minimum) of the axes (1 for an empty mesh). @return volume
  double volume() const;
  //! @brief Coordinate uniformly distributed along an axis. @param axis axis @param r number in [0, 1]
  //! @return minimum + (maximum - minimum) r @throws MathException if axis >= rank()
  double random(unsigned int axis, double r) const;

  //! @brief Set the lower boundaries. @param minima new minima @throws MathException if the mesh is empty or the size
  //! differs from the rank; InvalidBoundsException as set() (unchanged)
  void setMinima(const std::vector<double> & minima);
  //! @brief Set the upper boundaries. @param maxima new maxima @throws as setMinima()
  void setMaxima(const std::vector<double> & maxima);
  //! @brief Set the lower boundary of an axis. @param axis axis @param minimum new minimum @throws as setMinima()
  void setMinimum(unsigned int axis, double minimum);
  //! @brief Set the upper boundary of an axis. @param axis axis @param maximum new maximum @throws as setMinima()
  void setMaximum(unsigned int axis, double maximum);

  //!
  //! @brief Number of a node (axis 0 varying fastest). @param indices node index along each axis
  //! @param source name of the calling function (for the exceptions) @return node number
  //! @throws MathException if the size differs from the rank; IndexOutOfBoundException if an index is out of range
  //!
  unsigned int nodeIndex(const std::vector<unsigned int> & indices, const char * source="RegularMesh::nodeIndex") const;
  //! @brief Throw if axis is not an axis of the mesh. @param axis axis @param source name of the calling function
  //! @param emptyMessage message when the mesh is empty (e.g. that of a constant field)
  void checkAxis(unsigned int axis, const char * source, const char * emptyMessage="An empty mesh has no axis ") const;

  //!
  //! @brief Multilinear interpolation of m values per node at a point (linear extrapolation outside the mesh; an axis of
  //! one node is constant). @param values the m values of each node together, nodes numbered as nodeIndex()
  //! @param nValues m @param x point (rank() coordinates) @param result the m values (written)
  //! @param source name of the calling function @throws MathException if a coordinate is not finite
  //!
  void interpolate(const double * values, unsigned int nValues, const double * x, double * result, const char * source) const;
  //! @brief Multilinear interpolation of one value per node. @param values values @param x point @param source name of
  //! the calling function @return interpolated value
  double interpolate(const double * values, const double * x, const char * source) const;

  //! @brief Write rank, then minimum, maximum and number of nodes of each axis (the layout of ScalarField records).
  //! @param w writer
  void encodeBinary(BinaryWriter & w) const;
  //! @brief Read what encodeBinary() wrote (the mesh is validated). @param r reader @param source name for the exceptions
  //! @throws Exception if the data is invalid
  void decodeBinary(BinaryReader & r, const char * source);

  //! @brief Same rank, boundaries and numbers of nodes. @param other mesh @return true if equal
  bool operator==(const RegularMesh & other) const
  { return _minima == other._minima && _maxima == other._maxima && _nPoints == other._nPoints; }
  //! @brief Not equal. @param other mesh @return true if they differ
  bool operator!=(const RegularMesh & other) const { return !(*this == other); }

  //! @brief Throw if boundaries are not valid for the numbers of nodes of the mesh. @param minima lower boundaries
  //! @param maxima upper boundaries @param nPoints numbers of nodes @param source name of the calling function
  static void checkBounds(const std::vector<double> & minima, const std::vector<double> & maxima,
                          const std::vector<unsigned int> & nPoints, const char * source);

  private:

  std::vector<double> _minima;         //!< lower boundary of each axis
  std::vector<double> _maxima;         //!< upper boundary of each axis
  std::vector<unsigned int> _nPoints;  //!< number of nodes along each axis
  };

  } // namespace MATH
} // namespace Datum

#endif
