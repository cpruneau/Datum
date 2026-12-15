/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file VectorFunction.hpp
//! @brief Abstract base of the vector-valued functions v(x1, ..., xn) = (v1, ..., vm) (see docs/VectorField.md).
#ifndef DATUM_MATH_VectorFunction
#define DATUM_MATH_VectorFunction
#include <vector>
#include "Function.hpp"
#include "Matrix.hpp"
#include "VectorND.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Abstract base of the functions of n real variables (the rank, as for Function) to m real values (the
  //! components): v(x) = (v_1(x), ..., v_m(x)), e.g. a velocity field, a displacement, an electric field, a gradient.
  //!
  //! <b>A Function through its scalar view.</b> A VectorFunction is a Function: evaluateAt() returns its scalar view,
  //! the magnitude |v(x)| by default (kMagnitude) or one component (kComponent), chosen when it is made (or with
  //! setScalarView()). Everything built on Function (integrals, expectation values, gradientAt(), Fourier transforms,
  //! plots) then applies to that view. The vector itself is reached through the members below; component(k) gives any
  //! component as a Function of its own.
  //!
  //! <b>Derived classes</b> implement evaluateInto(x, v), which writes the m components at x, and copyVectorFunction().
  //! They may override jacobianAt() with an analytical expression (and hasAnalyticalJacobian()), and component().
  //!
  //! <b>Vector calculus.</b> jacobianAt() is the m x n matrix dv_i/dx_j, numerical by default (the polynomial stencil of
  //! Function::gradientAt(), on each component); directionalDerivativeAt() is J u; divergenceAt() (m = n) the trace of J;
  //! curlAt() (n = m = 3: a vector; n = m = 2: the scalar dv2/dx1 - dv1/dx2, as a vector of one component).
  //! componentIntegrals() integrates each component over a box (integralInRange() integrates the scalar view).
  //!
  //! @code
  //!   class Rotation : public Datum::MATH::VectorFunction       // v(x, y) = (-y, x)
  //!   {
  //!   public:
  //!     Rotation() : VectorFunction("rotation", "Rotation", "Rotation", 2, 2) {}
  //!     void evaluateInto(const double * x, double * v) const override { v[0] = -x[1]; v[1] = x[0]; }
  //!     VectorFunction * copyVectorFunction() const override { return new Rotation(*this); }
  //!   };
  //!   Rotation r;
  //!   Datum::VectorND v = r.valueAt(1.0, 2.0);     // (-2, 1)
  //!   double speed = r.evaluateAt(1.0, 2.0);       // |v| = sqrt(5): the scalar view
  //!   double curl  = r.curlAt({1.0, 2.0})[0];      // 2
  //! @endcode
  //!
  class VectorFunction : public Function
  {
  public:

  //! @brief How the function is seen as a scalar Function (evaluateAt()).
  enum ScalarView
  {
  kMagnitude,   //!< |v(x)| (Euclidean norm)
  kComponent    //!< one component v_k(x)
  };

  //!
  //! @brief Constructor. @param name name @param title title @param className name of the class @param rank number of
  //! variables n (>= 1) @param nComponents number of components m (>= 1) @param view scalar view @param viewed component
  //! seen by the view kComponent @throws MathException if n or m is 0, or viewed >= m
  //!
  VectorFunction(const String & name, const String & title, const String & className, unsigned int rank,
                 unsigned int nComponents, ScalarView view=kMagnitude, unsigned int viewed=0);
  //! @brief Copy constructor. @param source function to copy
  VectorFunction(const VectorFunction & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  VectorFunction & operator=(const VectorFunction & rhs) = default;
  //! @brief Destructor.
  virtual ~VectorFunction() {}

  //! @brief Number of components. @return m
  unsigned int nComponents() const { return _nComponents; }

  //! @name Values
  //! @{
  //!
  //! @brief The m components at x. Implemented by derived classes; the rank is checked by the callers.
  //! @param x rank() coordinates @param v the m components (written)
  //!
  virtual void evaluateInto(const double * x, double * v) const = 0;
  //! @brief v(x). @param x rank() coordinates @return the m components @throws MathException if the size differs from the rank
  VectorND valueAt(const std::vector<double> & x) const;
  //! @brief v(x), rank 1. @param x coordinate @return components @throws MathException if the rank is not 1
  VectorND valueAt(double x) const;
  //! @brief v(x1, x2), rank 2. @param x1 first coordinate @param x2 second coordinate @return components
  //! @throws MathException if the rank is not 2
  VectorND valueAt(double x1, double x2) const;
  //! @brief v(x1, x2, x3), rank 3. @param x1 first coordinate @param x2 second coordinate @param x3 third coordinate
  //! @return components @throws MathException if the rank is not 3
  VectorND valueAt(double x1, double x2, double x3) const;
  //! @brief One component at x. @param k component (< m) @param x rank() coordinates @return v_k(x)
  //! @throws MathException if k >= m or the size differs from the rank
  double componentAt(unsigned int k, const std::vector<double> & x) const;
  //! @brief The scalar view at x: |v(x)| or v_k(x). @param x rank() coordinates @return value
  //! @throws MathException if the size differs from the rank
  double evaluateAt(const std::vector<double> & x) const override;
  using Function::evaluateAt;
  //!
  //! @brief Component k as a Function of its own (owned by the caller): by default a view of a copy of this function;
  //! derived classes may return a class of their own (VectorField: a ScalarField). @param k component (< m)
  //! @return function @throws MathException if k >= m
  //!
  virtual Function * component(unsigned int k) const;
  //! @}

  //! @name Scalar view
  //! @{
  //! @brief The scalar view. @return kMagnitude or kComponent
  ScalarView scalarView() const { return _view; }
  //! @brief Component seen by the view kComponent. @return k
  unsigned int viewedComponent() const { return _viewed; }
  //! @brief Set the scalar view. @param view kMagnitude or kComponent @param viewed component seen by kComponent
  //! @throws MathException if viewed >= m
  void setScalarView(ScalarView view, unsigned int viewed=0);
  //! @}

  //! @name Vector calculus
  //! @{
  //! @brief Jacobian matrix: numerical by default (each component as Function::gradientAt()). @param x rank() coordinates
  //! @return m x n matrix dv_i/dx_j @throws MathException if the size differs from the rank
  virtual Matrix jacobianAt(const std::vector<double> & x) const;
  //! @brief Whether jacobianAt() is analytical (false by default). @return true if so
  virtual bool hasAnalyticalJacobian() const { return false; }
  //! @brief Derivative along a direction, J u (u is not normalized). @param x rank() coordinates @param u direction
  //! (rank() values) @return m values @throws MathException if a size differs from the rank
  VectorND directionalDerivativeAt(const std::vector<double> & x, const std::vector<double> & u) const;
  //! @brief Divergence, the trace of the Jacobian. @param x rank() coordinates @return sum_i dv_i/dx_i
  //! @throws MathException if m differs from the rank
  double divergenceAt(const std::vector<double> & x) const;
  //!
  //! @brief Curl: for n = m = 3, the vector (dv3/dx2 - dv2/dx3, dv1/dx3 - dv3/dx1, dv2/dx1 - dv1/dx2); for n = m = 2,
  //! the scalar dv2/dx1 - dv1/dx2, as a vector of one component. @param x rank() coordinates @return curl
  //! @throws MathException if n = m is not 2 or 3
  //!
  VectorND curlAt(const std::vector<double> & x) const;
  //! @brief Integral of each component over a box (by default, Function::integralInRange() of each component).
  //! @param low lower bounds @param high upper bounds @return m integrals @throws MathException if the sizes differ from the rank
  virtual VectorND componentIntegrals(const std::vector<double> & low, const std::vector<double> & high) const;
  //! @}

  //! @name Copies
  //! @{
  //! @brief Copy of the function, of its own class (owned by the caller). @return copy
  virtual VectorFunction * copyVectorFunction() const = 0;
  //! @brief Copy of the function (copyVectorFunction()). @return copy (owned by the caller)
  Function * copyFunction() const override { return copyVectorFunction(); }
  //! @}

  //! @brief The gradient of a function as a vector function (owned by the caller): v(x) = f.gradientAt(x), analytical
  //! where f's is; it holds a copy of f. @param f function (copyFunction() must not return null)
  //! @return gradient field (m = n = f.rank()) @throws MathException if f cannot be copied
  static VectorFunction * gradientOf(const Function & f);

  protected:

  //! @brief The scalar view of m components. @param v components @return |v| or v_k
  double scalarOf(const double * v) const;
  //! @brief Throw if k is not a component. @param k component @param source name of the calling function
  void checkComponent(unsigned int k, const char * source) const;

  unsigned int _nComponents;   //!< m
  ScalarView _view;            //!< scalar view
  unsigned int _viewed;        //!< component seen by kComponent
  };

  } // namespace MATH
} // namespace Datum

#endif
