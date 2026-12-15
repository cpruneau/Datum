/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file VectorFunction.cpp
//! @brief Implementation of VectorFunction, and of the views it makes (a component, the gradient of a function).
#include <cmath>
#include <memory>
#include <string>
#include "VectorFunction.hpp"
#include "Differentiation.hpp"
#include "MathExceptions.hpp"

namespace Datum
{
  namespace MATH
  {

  namespace
  {
  //! Component k of a vector function, as a Function (shares a copy of the vector function).
  class VectorComponent : public Function
  {
  public:
    VectorComponent(std::shared_ptr<const VectorFunction> parent, unsigned int k)
    :
    Function(parent->name() + String("_") + String(std::to_string(k).c_str()), parent->title(), String("VectorComponent"), parent->rank()),
    _parent(parent), _k(k)
    { }
    double evaluateAt(const std::vector<double> & x) const override { return _parent->componentAt(_k, x); }
    using Function::evaluateAt;
    VectorND gradientAt(const std::vector<double> & x) const override
    {
      if (!_parent->hasAnalyticalJacobian()) return Function::gradientAt(x);
      Matrix j = _parent->jacobianAt(x);
      VectorND g(rank(), 0.0);
      for (unsigned int a=0; a<rank(); a++) g[a] = j(_k, a);
      return g;
    }
    using Function::gradientAt;
    double derivativeAt(double x) const override
    { checkRank(1, __FUNCTION__); return gradientAt(std::vector<double>{x})[0]; }
    bool hasAnalyticalDerivative() const override { return _parent->hasAnalyticalJacobian(); }
    Function * copyFunction() const override { return new VectorComponent(*this); }
  private:
    std::shared_ptr<const VectorFunction> _parent;
    unsigned int _k;
  };

  //! The gradient of a function (holds a copy of it).
  class GradientField : public VectorFunction
  {
  public:
    explicit GradientField(std::shared_ptr<const Function> f)
    :
    VectorFunction(String("grad_") + f->name(), String("Gradient of ") + f->title(), String("GradientField"), f->rank(), f->rank()),
    _f(f)
    { }
    void evaluateInto(const double * x, double * v) const override
    {
      VectorND g = _f->gradientAt(std::vector<double>(x, x + rank()));
      for (unsigned int k=0; k<rank(); k++) v[k] = g[k];
    }
    VectorFunction * copyVectorFunction() const override { return new GradientField(*this); }
  private:
    std::shared_ptr<const Function> _f;
  };
  }

  VectorFunction::VectorFunction(const String & name, const String & title, const String & className, unsigned int rank,
                                 unsigned int nComponents, ScalarView view, unsigned int viewed)
  :
  Function(name, title, className, rank),
  _nComponents(nComponents),
  _view(view),
  _viewed(viewed)
  {
  if (nComponents == 0) throw MathException("A vector function needs at least one component", __FUNCTION__);
  checkComponent(viewed, __FUNCTION__);
  }

  void VectorFunction::checkComponent(unsigned int k, const char * source) const
  {
  if (k < _nComponents) return;
  String message = "No component ";
  message += std::to_string(k).c_str();
  message += " (the function has ";
  message += std::to_string(_nComponents).c_str();
  message += ")";
  throw MathException(message, source);
  }

  void VectorFunction::setScalarView(ScalarView view, unsigned int viewed)
  {
  checkComponent(viewed, __FUNCTION__);
  _view = view;
  _viewed = viewed;
  }

  double VectorFunction::scalarOf(const double * v) const
  {
  if (_view == kComponent) return v[_viewed];
  double sum = 0.0;
  for (unsigned int k=0; k<_nComponents; k++) sum += v[k]*v[k];
  return std::sqrt(sum);
  }

  VectorND VectorFunction::valueAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  std::vector<double> v(_nComponents);
  evaluateInto(x.data(), v.data());
  return VectorND(v);
  }

  VectorND VectorFunction::valueAt(double x) const                          { checkRank(1, __FUNCTION__); return valueAt(std::vector<double>{x}); }
  VectorND VectorFunction::valueAt(double x1, double x2) const              { checkRank(2, __FUNCTION__); return valueAt(std::vector<double>{x1, x2}); }
  VectorND VectorFunction::valueAt(double x1, double x2, double x3) const   { checkRank(3, __FUNCTION__); return valueAt(std::vector<double>{x1, x2, x3}); }

  double VectorFunction::componentAt(unsigned int k, const std::vector<double> & x) const
  {
  checkComponent(k, __FUNCTION__);
  checkRank((unsigned int) x.size(), __FUNCTION__);
  double buffer[8];
  std::vector<double> more;
  double * v = buffer;
  if (_nComponents > 8) { more.resize(_nComponents); v = more.data(); }
  evaluateInto(x.data(), v);
  return v[k];
  }

  double VectorFunction::evaluateAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  double buffer[8];
  std::vector<double> more;
  double * v = buffer;
  if (_nComponents > 8) { more.resize(_nComponents); v = more.data(); }
  evaluateInto(x.data(), v);
  return scalarOf(v);
  }

  Function * VectorFunction::component(unsigned int k) const
  {
  checkComponent(k, __FUNCTION__);
  return new VectorComponent(std::shared_ptr<const VectorFunction>(copyVectorFunction()), k);
  }

  Matrix VectorFunction::jacobianAt(const std::vector<double> & x) const
  {
  checkRank((unsigned int) x.size(), __FUNCTION__);
  static const Differentiation differentiation(Differentiation::Polynomial, 4);
  Matrix j(_nComponents, rank(), 0.0);
  for (unsigned int i=0; i<_nComponents; i++)
    {
    VectorND g = differentiation.gradient([this, i](const std::vector<double> & y) { return componentAt(i, y); }, x);
    for (unsigned int a=0; a<rank(); a++) j(i, a) = g[a];
    }
  return j;
  }

  VectorND VectorFunction::directionalDerivativeAt(const std::vector<double> & x, const std::vector<double> & u) const
  {
  checkRank((unsigned int) u.size(), __FUNCTION__);
  Matrix j = jacobianAt(x);
  VectorND d(_nComponents, 0.0);
  for (unsigned int i=0; i<_nComponents; i++)
    for (unsigned int a=0; a<rank(); a++) d[i] += j(i, a)*u[a];
  return d;
  }

  double VectorFunction::divergenceAt(const std::vector<double> & x) const
  {
  if (_nComponents != rank()) throw MathException("The divergence needs as many components as variables", __FUNCTION__);
  Matrix j = jacobianAt(x);
  double sum = 0.0;
  for (unsigned int a=0; a<rank(); a++) sum += j(a, a);
  return sum;
  }

  VectorND VectorFunction::curlAt(const std::vector<double> & x) const
  {
  if (_nComponents != rank() || (rank() != 2 && rank() != 3))
    throw MathException("The curl is defined for 2 or 3 components of 2 or 3 variables", __FUNCTION__);
  Matrix j = jacobianAt(x);
  if (rank() == 2) return VectorND(1, j(1, 0) - j(0, 1));
  VectorND c(3, 0.0);
  c[0] = j(2, 1) - j(1, 2);
  c[1] = j(0, 2) - j(2, 0);
  c[2] = j(1, 0) - j(0, 1);
  return c;
  }

  VectorND VectorFunction::componentIntegrals(const std::vector<double> & low, const std::vector<double> & high) const
  {
  checkRank((unsigned int) low.size(), __FUNCTION__);
  checkRank((unsigned int) high.size(), __FUNCTION__);
  std::shared_ptr<const VectorFunction> copy(copyVectorFunction());
  VectorND result(_nComponents, 0.0);
  for (unsigned int k=0; k<_nComponents; k++) result[k] = VectorComponent(copy, k).integralInRange(low, high);
  return result;
  }

  VectorFunction * VectorFunction::gradientOf(const Function & f)
  {
  std::shared_ptr<const Function> copy(f.copyFunction());
  if (!copy) throw MathException("The function cannot be copied (copyFunction() returns null)", __FUNCTION__);
  return new GradientField(copy);
  }

  } // namespace MATH
} // namespace Datum
