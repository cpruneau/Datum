/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file FunctionVector.cpp
//! @brief Implementation of FunctionVector.
#include "FunctionVector.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  namespace
  {
  unsigned int rankOf(const std::vector<const Function *> & functions)
  {
  if (functions.empty() || !functions[0]) throw MathException("A vector of functions needs at least one function", "FunctionVector");
  return functions[0]->rank();
  }
  }

  FunctionVector::FunctionVector(const String & name, const std::vector<const Function *> & functions)
  :
  VectorFunction(name, name, String("FunctionVector"), rankOf(functions), (unsigned int) functions.size())
  {
  for (const Function * f : functions)
    {
    if (!f) throw MathException("A vector of functions cannot hold a null function", __FUNCTION__);
    if (f->rank() != rank()) throw MathException("The functions of a vector must have the same rank", __FUNCTION__);
    std::shared_ptr<const Function> copy(f->copyFunction());
    if (!copy) throw MathException(String("The function ") + f->name() + " cannot be copied (copyFunction() returns null)", __FUNCTION__);
    _functions.push_back(copy);
    }
  }

  void FunctionVector::evaluateInto(const double * x, double * v) const
  {
  std::vector<double> point(x, x + rank());
  for (unsigned int k=0; k<_functions.size(); k++) v[k] = _functions[k]->evaluateAt(point);
  }

  Matrix FunctionVector::jacobianAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  Matrix j(nComponents(), rank(), 0.0);
  for (unsigned int k=0; k<_functions.size(); k++)
    {
    VectorND g = _functions[k]->gradientAt(x);
    for (unsigned int a=0; a<rank(); a++) j(k, a) = g[a];
    }
  return j;
  }

  bool FunctionVector::hasAnalyticalJacobian() const
  {
  for (const auto & f : _functions) if (!f->hasAnalyticalDerivative()) return false;
  return true;
  }

  VectorND FunctionVector::componentIntegrals(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  VectorND result(nComponents(), 0.0);
  for (unsigned int k=0; k<_functions.size(); k++) result[k] = _functions[k]->integralInRange(low, high);
  return result;
  }

  Function * FunctionVector::component(unsigned int k) const
  {
  checkComponent(k, __FUNCTION__);
  return _functions[k]->copyFunction();
  }

  const Function & FunctionVector::function(unsigned int k) const
  {
  checkComponent(k, __FUNCTION__);
  return *_functions[k];
  }

  } // namespace MATH
} // namespace Datum
