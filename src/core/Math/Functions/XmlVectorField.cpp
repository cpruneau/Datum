/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file XmlVectorField.cpp
//! @brief Implementation of XmlVectorField.
#include "XmlVectorField.hpp"
#include "XmlScalarField.hpp"

namespace Datum
{

MATH::VectorField XmlVectorField::read(const XmlElement & element, const String & name, const std::vector<String> & components)
{
  std::vector<MATH::ScalarField> fields;
  for (const String & component : components) fields.push_back(XmlScalarField::read(element, component));
  return MATH::VectorField::fromComponents(name, fields);
}

} // namespace Datum
