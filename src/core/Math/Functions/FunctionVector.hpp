/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file FunctionVector.hpp
//! @brief A vector function made of m Functions of the same rank (formulas): v(x) = (f_1(x), ..., f_m(x)).
#ifndef DATUM_MATH_FunctionVector
#define DATUM_MATH_FunctionVector
#include <memory>
#include <vector>
#include "VectorFunction.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Vector function whose components are m Functions of the same rank, v(x) = (f_1(x), ..., f_m(x)): a vector
  //! field given by formulas rather than on a mesh (VectorField). It holds copies of the functions (copyFunction()).
  //!
  //! Its Jacobian is made of the gradients of the functions, analytical when all of theirs are; its component integrals
  //! are the integrals of the functions, analytical where theirs are.
  //!
  //! @code
  //!   using namespace Datum::MATH;
  //!   Normal2D gx(1.0, 0.0, 0.0, 1.0, 1.0, 0.0);                 // two functions of (x, y)
  //!   Polynomial2D py(1);
  //!   FunctionVector v("v", {&gx, &py});                         // rank 2, 2 components
  //!   Datum::VectorND value = v.valueAt(0.5, 0.2);
  //! @endcode
  //!
  class FunctionVector : public VectorFunction
  {
  public:

  //! @brief Vector of functions (copied). @param name name @param functions the m functions (m >= 1), of the same rank,
  //! that can be copied @throws MathException if there is none, a rank differs, or one cannot be copied
  FunctionVector(const String & name, const std::vector<const Function *> & functions);
  //! @brief Copy constructor (the functions are shared, they are not modified). @param source function to copy
  FunctionVector(const FunctionVector & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return this function
  FunctionVector & operator=(const FunctionVector & rhs) = default;
  //! @brief Destructor.
  virtual ~FunctionVector() {}
  //! @brief Copy (owned by the caller). @return copy
  VectorFunction * copyVectorFunction() const override { return new FunctionVector(*this); }

  //! @brief The m values f_k(x). @param x rank() coordinates @param v values (written)
  void evaluateInto(const double * x, double * v) const override;
  //! @brief Jacobian: row k is the gradient of f_k. @param x rank() coordinates @return m x n matrix
  Matrix jacobianAt(const std::vector<double> & x) const override;
  //! @brief Analytical if every function has an analytical derivative. @return true if so
  bool hasAnalyticalJacobian() const override;
  //! @brief Integrals of the functions over a box. @param low lower bounds @param high upper bounds @return m integrals
  VectorND componentIntegrals(const std::vector<double> & low, const std::vector<double> & high) const override;
  //! @brief Copy of function k (owned by the caller). @param k component @return function
  Function * component(unsigned int k) const override;
  //! @brief Function k. @param k component @return function @throws MathException if k >= m
  const Function & function(unsigned int k) const;

  private:

  std::vector<std::shared_ptr<const Function>> _functions;   //!< the m functions (copies, shared by the copies of this one)
  };

  } // namespace MATH
} // namespace Datum

#endif
