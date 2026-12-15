/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//!
//! Registers the Math classes with binary support in the type registry of Datum::Folder (Base), so that folders
//! saved with these objects can be loaded. Runs when the Math library is loaded.
//!
#include "Folder.hpp"
#include "Histogram.hpp"
#include "Profile.hpp"
#include "MomentsProfile.hpp"
#include "HistogramSyst.hpp"
#include "DataPoint2D.hpp"
#include "DataPointsVector.hpp"
#include "DataPointColumns.hpp"
#include "ScalarField.hpp"
#include "VectorField.hpp"
#include "Matrix.hpp"
#include "VectorND.hpp"
#include "Vector2D.hpp"
#include "Vector3D.hpp"
#include "VectorLorentz.hpp"
#include "Parameter.hpp"
#include "Table2D.hpp"
#include "ParameterizedFunction.hpp"

namespace Datum
{
  namespace MATH
  {

  //! @brief Register the Math classes in the Folder type registry (called automatically when the library is loaded;
  //! calling it again is harmless). @return true
  bool registerFolderTypes()
  {
  Folder::registerType<Histogram>();
  Folder::registerType<Profile>();
  Folder::registerType<MomentsProfile>();
  Folder::registerType<HistogramSyst>();
  Folder::registerType<DataPointsVector>();
  Folder::registerType<DataPointColumns>();
  Folder::registerType<DataPoint2D>();
  Folder::registerType<ScalarField>();
  Folder::registerType<VectorField>();
  Folder::registerType<Matrix>();
  Folder::registerType<VectorND>();
  Folder::registerType<Vector2D>();
  Folder::registerType<Vector3D>();
  Folder::registerType<VectorLorentz>();
  Folder::registerType<Parameter>();
  Folder::registerType<Table2D>();
  Folder::registerPolymorphicType<ParameterizedFunction>();   // every registered class of function, composites too
  return true;
  }

  namespace
  {
  [[maybe_unused]] const bool folderTypesRegistered = registerFolderTypes();
  }

  } // namespace MATH
} // namespace Datum
