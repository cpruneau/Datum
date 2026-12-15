/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file XmlVectorField.hpp
//! @brief Reading of vector fields (MATH::VectorField) whose components are stored in XML as scalar fields.
#ifndef DATUM__XmlVectorField
#define DATUM__XmlVectorField
#include <vector>
#include "XmlElement.hpp"
#include "VectorField.hpp"

namespace Datum
{

//!
//! @brief Reading of vector fields whose components are stored as separate VECTOR3D elements (see XmlScalarField), as
//! the fluid velocities of the hydrodynamic models of Therminator (FluidUx, FluidUy, FluidRap).
//!
//! @code
//!   MATH::VectorField u = XmlVectorField::read(root, "Fluid", {"FluidUx", "FluidUy", "FluidRap"});
//! @endcode
//!
class XmlVectorField
{
public:

  //!
  //! @brief Field whose components are the VECTOR3D elements of the given names (searched in element and its sub-tree),
  //! in that order. @param element element searched @param name name of the field @param components names of the
  //! VECTOR3D elements, one per component @return field (MATH::VectorField::fromComponents())
  //! @throws XmlException if an element is missing or invalid (see XmlScalarField); MathException if the components are
  //! not on one mesh
  //!
  static MATH::VectorField read(const XmlElement & element, const String & name, const std::vector<String> & components);
};

} // namespace Datum

#endif
