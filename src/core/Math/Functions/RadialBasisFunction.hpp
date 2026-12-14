/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file RadialBasisFunction.hpp
//! @brief Radial basis functions f(x) = phi(eps |x - c|) of any rank, as a Function.
#ifndef DATUM_MATH_RadialBasisFunction
#define DATUM_MATH_RadialBasisFunction
#include <vector>
#include "Function.hpp"

namespace Datum
{
  namespace MATH
  {

  //!
  //! @brief Radial basis function f(x) = phi(t), t = eps |x - c|: a function of the distance of x to a center c, of
  //! any rank (the dimension of c), with a shape parameter eps > 0 and a profile phi:
  //!  - kGaussian:             phi(t) = exp(-t^2) (the default);
  //!  - kMultiquadric:         phi(t) = sqrt(1 + t^2);
  //!  - kInverseMultiquadric:  phi(t) = 1/sqrt(1 + t^2);
  //!  - kInverseQuadratic:     phi(t) = 1/(1 + t^2);
  //!  - kThinPlateSpline:      phi(t) = t^2 ln t (0 at t = 0).
  //! The center and the shape are set at construction (or with the setters): they are not fit parameters.
  //!
  //! Analytical:
  //!  - the gradient, phi'(t) eps (x - c)/|x - c|, and for rank 1 the first and second derivatives;
  //!  - for rank 1, the antiderivative F (with F(c) = 0) and the integral over a range, for every profile;
  //!  - for the Gaussian, the integral over a box (a product of error functions), and the Fourier transforms on the
  //!    whole space, (sqrt(pi)/eps)^n exp(-|k|^2/(4 eps^2)) exp(-i k.c), and, for rank 1, on a domain.
  //! The other cases use the numerical defaults of Function.
  //!
  //! @code
  //!   Datum::MATH::RadialBasisFunction g;                                    // exp(-x^2)
  //!   double a = g.integralInRange(-INFINITY, INFINITY);                     // sqrt(pi)
  //!   Datum::MATH::RadialBasisFunction m(Datum::MATH::RadialBasisFunction::kMultiquadric, 0.5, {1.0, 2.0});
  //!   double z = m.evaluateAt(4.0, 6.0);                                     // sqrt(1 + 0.25*25) (rank 2)
  //! @endcode
  //!
  class RadialBasisFunction : public Function
  {
  public:

  //! @brief Profiles phi(t).
  enum Kind { kGaussian, kMultiquadric, kInverseMultiquadric, kInverseQuadratic, kThinPlateSpline };

  //! @brief Radial basis function of rank 1. @param kind profile @param shape eps (> 0) @param center c
  //! @throws MathException if the shape is not positive
  RadialBasisFunction(Kind kind=kGaussian, double shape=1.0, double center=0.0);
  //! @brief Radial basis function of the rank of its center. @param kind profile @param shape eps (> 0)
  //! @param center c (its size is the rank, >= 1) @throws MathException if the shape is not positive or c is empty
  RadialBasisFunction(Kind kind, double shape, const std::vector<double> & center);
  //! @brief Copy constructor. @param source function to copy
  RadialBasisFunction(const RadialBasisFunction & source) = default;
  //! @brief Assignment operator. @param rhs function to copy @return reference to this function
  RadialBasisFunction & operator=(const RadialBasisFunction & rhs) = default;
  //! @brief Destructor.
  virtual ~RadialBasisFunction() {}
  //! @brief Copy of the function (owned by the caller). @return copy
  Function * copyFunction() const override { return new RadialBasisFunction(*this); }

  //! @brief Value at x (rank 1). @param x variable @return phi(eps |x - c|) @throws MathException if the rank is not 1
  double evaluateAt(double x) const override;
  //! @brief Value at x. @param x rank() values @return phi(eps |x - c|) @throws MathException if the size differs from the rank
  double evaluateAt(const std::vector<double> & x) const override;
  using Function::evaluateAt;

  //! @brief Analytical derivative (rank 1). @param x variable @return f'(x) @throws MathException if the rank is not 1
  double derivativeAt(double x) const override;
  //! @brief Analytical second derivative (rank 1). @param x variable @return f''(x) @throws MathException if the rank is not 1
  double secondDerivativeAt(double x) const;
  //! @brief Analytical gradient. @param x rank() values @return gradient (0 at the center)
  VectorND gradientAt(const std::vector<double> & x) const override;
  using Function::gradientAt;
  //! @brief The derivatives are analytical. @return true
  bool hasAnalyticalDerivative() const override { return true; }

  //! @brief Antiderivative F with F(c) = 0 (rank 1). @param x variable @return F(x)
  //! @throws MathException if the rank is not 1
  double antiderivativeAt(double x) const;
  //!
  //! @brief Analytical integral from low to high (rank 1; negative if low > high). Infinite bounds are allowed where it
  //! converges (Gaussian, inverse quadratic). @param low lower bound @param high upper bound @return integral
  //! @throws MathException if the rank is not 1 or the integral diverges
  //!
  double integralInRange(double low, double high) const override;
  //!
  //! @brief Integral over a box: analytical for the Gaussian (a product of error functions; infinite bounds allowed),
  //! the version with two bounds for rank 1, numerical (Function) otherwise. @param low lower bounds @param high upper
  //! bounds @return integral @throws MathException if the sizes differ from the rank
  //!
  double integralInRange(const std::vector<double> & low, const std::vector<double> & high) const override;
  using Function::integralInRange;

  //! @brief The Fourier transform on the whole space is known for the Gaussian. @return true for the Gaussian
  bool hasAnalyticalFourierTransform() const override { return _kind == kGaussian; }
  //! @brief The transform on a domain is exact for the Gaussian of rank 1. @return true if so
  bool hasAnalyticalFourierTransformOnDomain() const override { return _kind == kGaussian && rank() == 1; }

  //! @brief The profile. @param kind profile @param t argument (>= 0) @return phi(t)
  static double profile(Kind kind, double t);
  //! @brief Derivative of the profile. @param kind profile @param t argument (>= 0) @return phi'(t)
  static double profileDerivative(Kind kind, double t);
  //! @brief Second derivative of the profile. @param kind profile @param t argument (> 0 for the thin-plate spline)
  //! @return phi''(t)
  static double profileSecondDerivative(Kind kind, double t);
  //! @brief Name of a profile. @param kind profile @return name ("Gaussian", "Multiquadric", ...)
  static const char * kindName(Kind kind);

  //! @brief Profile. @return kind
  Kind kind() const { return _kind; }
  //! @brief Shape parameter. @return eps
  double shape() const { return _shape; }
  //! @brief Center. @return c
  const std::vector<double> & center() const { return _center; }
  //! @brief Distance to the center. @param x rank() values @return |x - c|
  double distance(const std::vector<double> & x) const;
  //! @brief Set the profile. @param kind profile
  void setKind(Kind kind) { _kind = kind; }
  //! @brief Set the shape. @param shape eps (> 0) @throws MathException if it is not positive
  void setShape(double shape);
  //! @brief Set the center (and the rank to its size). @param center c @throws MathException if it is empty
  void setCenter(const std::vector<double> & center);
  //! @brief Set the rank: the center is resized (new coordinates 0). @param rank rank (>= 1)
  void setRank(unsigned int rank) override;

  protected:

  std::complex<double> lineTransformND(const std::vector<double> & k) const override;
  std::complex<double> domainTransform(double k, double low, double high) const override;

  Kind _kind;                    //!< profile
  double _shape;                 //!< eps
  std::vector<double> _center;   //!< c
  };

  } // namespace MATH
} // namespace Datum

#endif
