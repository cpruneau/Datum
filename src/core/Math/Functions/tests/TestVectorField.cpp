/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestVectorField.cpp
//! @brief Test program of RegularMesh, VectorFunction, VectorField and FunctionVector (run by ctest).
//
// The mesh shared by ScalarField and VectorField; the interpolation of m values per node against m scalar
// interpolations; ScalarField after it moved onto RegularMesh; vector fields of known divergence and curl (a rotation,
// a radial field, the gradient of a quadratic); arithmetic, components, binary records and folders; FunctionVector and
// the gradient of a function, against numerical Jacobians. Prints each failed check and exits with the number of
// failures (0: all passed).
//
#include <cmath>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "Folder.hpp"
#include "FunctionVector.hpp"
#include "InterpolationTools.hpp"
#include "MathExceptions.hpp"
#include "RadialBasisFunction.hpp"
#include "RegularMesh.hpp"
#include "ScalarField.hpp"
#include "VectorField.hpp"

using namespace Datum;
using namespace Datum::MATH;

namespace
{
int nChecks = 0, nFailures = 0;

void check(bool ok, const std::string & what, int line)
{
  nChecks++;
  if (ok) return;
  nFailures++;
  std::printf("FAILED (line %d): %s\n", line, what.c_str());
}

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance*std::max(1.0, std::fabs(b)); }

template <typename F> bool throwsAny(F f) { try { f(); } catch (const std::exception &) { return true; } return false; }

//! The field (-y, x), a rotation, on [-1, 1] x [-1, 2].
VectorField rotation()
{
  VectorField u("rotation", {-1.0, -1.0}, {1.0, 2.0}, {11, 16}, 2);
  for (unsigned int node=0; node<u.mesh().nNodes(); node++)
    {
    std::vector<unsigned int> i = u.mesh().indices(node);
    std::vector<double> x = u.mesh().position(i);
    u.setNodeValue(i, {-x[1], x[0]});
    }
  return u;
}

//! A user's vector function, as in the documentation of VectorFunction.
class Rotation : public VectorFunction
{
public:
  Rotation() : VectorFunction("rotation", "Rotation", "Rotation", 2, 2) {}
  void evaluateInto(const double * x, double * v) const override { v[0] = -x[1]; v[1] = x[0]; }
  VectorFunction * copyVectorFunction() const override { return new Rotation(*this); }
};
} // namespace

#define CHECK(condition) check((condition), #condition, __LINE__)

int main()
{
  // ---- RegularMesh
  {
    RegularMesh mesh({0.0, 0.0}, {1.0, 2.0}, {11, 21});
    CHECK(mesh.rank() == 2 && mesh.nNodes() == 231 && near(mesh.coordinate(1, 4), 0.4, 1E-15) && near(mesh.spacing(0), 0.1, 1E-15));
    CHECK(mesh.nodeIndex({3, 4}) == 3 + 11*4 && mesh.indices(3 + 11*4) == std::vector<unsigned int>({3, 4}));
    std::vector<double> p = mesh.position({10, 20});
    CHECK(near(p[0], 1.0, 1E-15) && near(p[1], 2.0, 1E-15) && near(mesh.volume(), 2.0, 1E-15));
    CHECK(throwsAny([] { RegularMesh({0.0}, {0.0}, {3}); }) && throwsAny([] { RegularMesh({0.0}, {1.0}, {0}); }));
    CHECK(throwsAny([&] { mesh.nodeIndex({11, 0}); }) && throwsAny([&] { mesh.nodeIndex({1}); }) && throwsAny([&] { mesh.indices(231); }));
    RegularMesh empty;
    CHECK(empty.isEmpty() && empty.nNodes() == 0 && empty != mesh && RegularMesh(mesh) == mesh);
  }

  // ---- the interpolation of m values per node is that of each value
  {
    RegularMesh mesh({-1.0, 0.0, 2.0}, {1.0, 3.0, 2.5}, {5, 4, 3});
    const unsigned int m = 3;
    std::vector<double> values(mesh.nNodes()*m);
    for (std::size_t i=0; i<values.size(); i++) values[i] = std::sin(0.37*double(i)) + 0.1*double(i % 7);
    bool same = true;
    for (const std::vector<double> & x : std::vector<std::vector<double>>{{0.13, 1.7, 2.2}, {-1.0, 0.0, 2.0}, {1.6, -0.4, 3.1}, {0.5, 3.0, 2.25}})
      {
      double v[3];
      mesh.interpolate(values.data(), m, x.data(), v, "test");
      for (unsigned int c=0; c<m; c++)
        {
        std::vector<double> component(mesh.nNodes());
        for (unsigned int node=0; node<mesh.nNodes(); node++) component[node] = values[node*m + c];
        same = same && v[c] == mesh.interpolate(component.data(), x.data(), "test");
        }
      }
    CHECK(same);                                                          // bit for bit, inside and outside the mesh
  }

  // ---- ScalarField, now on RegularMesh
  {
    ScalarField f("f", {0.0, 0.0}, {1.0, 2.0}, {11, 21});
    for (unsigned int i=0; i<11; i++)
      for (unsigned int j=0; j<21; j++) f(i, j) = f.coordinate(0, i) + f.coordinate(1, j);
    CHECK(near(f.evaluateAt(0.55, 1.25), 1.8, 1E-14) && f.nPointsTotal() == 231 && f.mesh().nNodes() == 231);
    CHECK(f.minima() == std::vector<double>({0.0, 0.0}) && f.nPoints(1) == 21 && near(f.spacing(1), 0.1, 1E-15));
    ScalarField c("c", 2.5, 3);
    CHECK(c.isConstant() && c.evaluateAt(1.0, 2.0, 3.0) == 2.5 && throwsAny([&] { c.minimum(0); }));
    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    f.writeBinary(stream);
    stream.seekg(0);
    ScalarField g;
    CHECK(g.readBinary(stream) && g.mesh() == f.mesh() && g.evaluateAt(0.55, 1.25) == f.evaluateAt(0.55, 1.25));
    ScalarField d = f.derivative(1, "df/dy");
    CHECK(near(d.evaluateAt(0.3, 0.7), 1.0, 1E-12));
    f.setMaximum(0, 2.0);
    CHECK(near(f.spacing(0), 0.2, 1E-15) && throwsAny([&] { f.setMinimum(0, 3.0); }));
  }

  // ---- a rotation: divergence 0, curl 2
  {
    VectorField u = rotation();
    CHECK(u.rank() == 2 && u.nComponents() == 2 && !u.isConstant());
    VectorND v = u.valueAt(0.33, 0.21);
    CHECK(near(v[0], -0.21, 1E-14) && near(v[1], 0.33, 1E-14));                         // linear: interpolated exactly
    CHECK(near(u.evaluateAt(0.33, 0.21), std::hypot(0.21, 0.33), 1E-14));                // the scalar view: |v|
    u.setScalarView(VectorFunction::kComponent, 1);
    CHECK(near(u.evaluateAt(0.33, 0.21), 0.33, 1E-14));
    u.setScalarView(VectorFunction::kMagnitude);
    Matrix j = u.jacobianAt({0.33, 0.21});
    CHECK(near(j(0, 0), 0.0, 1E-8) && near(j(0, 1), -1.0, 1E-8) && near(j(1, 0), 1.0, 1E-8) && near(j(1, 1), 0.0, 1E-8));
    CHECK(near(u.divergenceAt({0.33, 0.21}), 0.0, 1E-8) && near(u.curlAt({0.33, 0.21})[0], 2.0, 1E-8));
    ScalarField div = u.divergence("div"), w = u.scalarCurl("w");
    bool exact = true;
    for (unsigned int node=0; node<u.mesh().nNodes(); node++)
      {
      std::vector<unsigned int> i = u.mesh().indices(node);
      exact = exact && near(div.valueAt(i), 0.0, 1E-12) && near(w.valueAt(i), 2.0, 1E-12);
      }
    CHECK(exact);
    VectorND integrals = u.componentIntegrals({0.0, 0.0}, {1.0, 2.0});                  // of -y and of x
    CHECK(near(integrals[0], -2.0, 1E-8) && near(integrals[1], 1.0, 1E-8));
    VectorND d = u.directionalDerivativeAt({0.1, 0.2}, {1.0, 0.0});
    CHECK(near(d[0], 0.0, 1E-8) && near(d[1], 1.0, 1E-8));
    CHECK(throwsAny([&] { u.curl("c"); }) && throwsAny([&] { u.valueAt(1.0); }) && throwsAny([&] { u.componentAt(2, {0.0, 0.0}); }));

    // components and fields of components
    ScalarField ux = u.componentField(0), uy = u.componentField(1, "uy");
    CHECK(ux.name() == String("rotation_0") && near(ux.evaluateAt(0.33, 0.21), -0.21, 1E-14) && near(uy.evaluateAt(0.33, 0.21), 0.33, 1E-14));
    std::unique_ptr<Function> c1(u.component(1));
    CHECK(dynamic_cast<ScalarField*>(c1.get()) && near(c1->evaluateAt(0.5, 0.5), 0.5, 1E-14));
    VectorField back = VectorField::fromComponents("back", {ux, uy});
    CHECK(back.mesh() == u.mesh() && back.values() == u.values());
    VectorField mixed = VectorField::fromComponents("mixed", {ux, ScalarField("one", 1.0, 2)});
    CHECK(near(mixed.valueAt(0.3, 0.4)[0], -0.4, 1E-14) && mixed.valueAt(0.3, 0.4)[1] == 1.0);
    ScalarField other("other", {0.0, 0.0}, {1.0, 1.0}, {3, 3});
    CHECK(throwsAny([&] { VectorField::fromComponents("bad", {ux, other}); }));

    // arithmetic, dot, norm
    VectorField twice = u + u, zero = u - u, scaled = u*3.0;
    CHECK(near(twice.valueAt(0.4, 0.6)[1], 0.8, 1E-14) && near(zero.valueAt(0.4, 0.6)[0], 0.0, 1E-15) && near(scaled.valueAt(0.4, 0.6)[0], -1.8, 1E-14));
    VectorField shifted = u + VectorField("shift", {1.0, 2.0}, 2);
    CHECK(near(shifted.valueAt(0.4, 0.6)[0], 0.4, 1E-14) && near(shifted.valueAt(0.4, 0.6)[1], 2.4, 1E-14));
    CHECK(throwsAny([&] { u += VectorField("three", {1.0, 2.0, 3.0}, 2); }));
    ScalarField r2 = u.dot(u, "r2"), r = u.norm("r");
    CHECK(near(r2.valueAt({10, 15}), 1.0 + 4.0, 1E-12) && near(r.valueAt({10, 15}), std::sqrt(5.0), 1E-12));

    // binary records and folders
    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    u.setScalarView(VectorFunction::kComponent, 1);
    u.writeBinary(stream);
    stream.seekg(0);
    VectorField read;
    CHECK(read.readBinary(stream) && read.name() == String("rotation") && read.mesh() == u.mesh() && read.values() == u.values()
          && read.scalarView() == VectorFunction::kComponent && read.viewedComponent() == 1);
    Folder folder("fields");
    folder.add(new VectorField(u), "u");
    folder.add(new VectorField("constant", {1.0, 2.0, 3.0}, 3), "c");
    folder.saveBinary("TestVectorField.datum");
    Folder loaded;
    loaded.loadBinary("TestVectorField.datum");
    VectorField * lu = loaded.get<VectorField>("u");
    VectorField * lc = loaded.get<VectorField>("c");
    CHECK(lu && lu->values() == u.values() && lc && lc->isConstant() && lc->rank() == 3 && lc->value()[2] == 3.0);
    std::remove("TestVectorField.datum");
  }

  // ---- a radial field: divergence 3, curl 0
  {
    VectorField r("r", {-1.0, -1.0, -1.0}, {1.0, 1.0, 1.0}, {5, 6, 7}, 3);
    for (unsigned int node=0; node<r.mesh().nNodes(); node++)
      {
      std::vector<unsigned int> i = r.mesh().indices(node);
      r.setNodeValue(i, r.mesh().position(i));
      }
    ScalarField div = r.divergence("div");
    VectorField curl = r.curl("curl");
    bool exact = true;
    for (unsigned int node=0; node<r.mesh().nNodes(); node++)
      {
      std::vector<unsigned int> i = r.mesh().indices(node);
      VectorND c = curl.nodeValue(i);
      exact = exact && near(div.valueAt(i), 3.0, 1E-12) && near(c[0], 0.0, 1E-12) && near(c[1], 0.0, 1E-12) && near(c[2], 0.0, 1E-12);
      }
    CHECK(exact);
    CHECK(near(r.divergenceAt({0.1, -0.2, 0.3}), 3.0, 1E-8));
    VectorND c = r.curlAt({0.1, -0.2, 0.3});
    CHECK(near(c[0], 0.0, 1E-8) && near(c[1], 0.0, 1E-8) && near(c[2], 0.0, 1E-8));
  }

  // ---- the gradient of a quadratic, exact with second-order differences
  {
    ScalarField f("f", {-1.0, 0.0}, {2.0, 1.0}, {13, 9});
    for (unsigned int node=0; node<f.mesh().nNodes(); node++)
      {
      std::vector<unsigned int> i = f.mesh().indices(node);
      std::vector<double> x = f.mesh().position(i);
      f(i) = x[0]*x[0] + 2.0*x[1]*x[1] + x[0]*x[1];
      }
    VectorField g = f.gradient("grad f");
    bool exact = true;
    for (unsigned int node=0; node<f.mesh().nNodes(); node++)
      {
      std::vector<unsigned int> i = f.mesh().indices(node);
      std::vector<double> x = f.mesh().position(i);
      VectorND v = g.nodeValue(i);
      exact = exact && near(v[0], 2.0*x[0] + x[1], 1E-12) && near(v[1], 4.0*x[1] + x[0], 1E-12);
      }
    CHECK(exact && g.nComponents() == 2);
    CHECK(throwsAny([] { ScalarField("c", 1.0, 2).gradient("g"); }));
  }

  // ---- constant fields
  {
    VectorField c("c", {1.0, -2.0, 2.0}, 2);
    CHECK(c.isConstant() && c.nComponents() == 3 && c.valueAt(5.0, -3.0)[1] == -2.0 && near(c.evaluateAt(0.0, 0.0), 3.0, 1E-15));
    CHECK(c.norm("n").value() == 3.0 && throwsAny([&] { c.valueAt(1.0, NAN); }) && throwsAny([&] { c.derivative(0, "d"); }));
    VectorField u = rotation();
    VectorField sum = VectorField("c2", {1.0, 1.0}, 2) + u;                              // constant + mesh: on the mesh
    CHECK(!sum.isConstant() && near(sum.valueAt(0.5, 0.5)[0], 0.5, 1E-14));
  }

  // ---- FunctionVector and the gradient of a function
  {
    using RBF = RadialBasisFunction;
    RBF a(RBF::kGaussian, 1.2, {0.0, 0.5}), b(RBF::kMultiquadric, 0.7, {1.0, 0.0});
    FunctionVector v("v", {&a, &b});
    CHECK(v.rank() == 2 && v.nComponents() == 2 && v.hasAnalyticalJacobian());
    VectorND value = v.valueAt(0.3, 0.4);
    CHECK(near(value[0], a.evaluateAt(0.3, 0.4), 1E-15) && near(value[1], b.evaluateAt(0.3, 0.4), 1E-15));
    Matrix analytical = v.jacobianAt({0.3, 0.4}), numerical = v.VectorFunction::jacobianAt({0.3, 0.4});
    bool same = true;
    for (unsigned int i=0; i<2; i++) for (unsigned int k=0; k<2; k++) same = same && near(analytical(i, k), numerical(i, k), 1E-7);
    CHECK(same);
    VectorND integrals = v.componentIntegrals({-1.0, -1.0}, {1.0, 1.0});
    CHECK(near(integrals[0], a.integralInRange(std::vector<double>{-1.0, -1.0}, std::vector<double>{1.0, 1.0}), 1E-14));
    std::unique_ptr<Function> f0(v.component(0));
    CHECK(f0 && near(f0->evaluateAt(0.3, 0.4), value[0], 1E-15) && throwsAny([&] { FunctionVector("bad", {&a, nullptr}); }));
    RBF line(RBF::kGaussian, 1.0, 0.0);
    CHECK(throwsAny([&] { FunctionVector("ranks", {&a, &line}); }));

    // the divergence of the gradient of exp(-e^2 r^2) is its Laplacian, (4 e^4 r^2 - 4 e^2) exp(-e^2 r^2) in 2D
    std::unique_ptr<VectorFunction> grad(VectorFunction::gradientOf(a));
    VectorND g = grad->valueAt(0.3, 0.4), ga = a.gradientAt(0.3, 0.4);
    CHECK(near(g[0], ga[0], 1E-15) && near(g[1], ga[1], 1E-15));
    double e = 1.2, r2 = 0.3*0.3 + (0.4 - 0.5)*(0.4 - 0.5);
    CHECK(near(grad->divergenceAt({0.3, 0.4}), (4*e*e*e*e*r2 - 4*e*e)*std::exp(-e*e*r2), 1E-6));
    CHECK(near(grad->curlAt({0.3, 0.4})[0], 0.0, 1E-6));                               // a gradient has no curl
  }

  // ---- a user's vector function
  {
    Rotation r;
    VectorND v = r.valueAt(1.0, 2.0);
    CHECK(v[0] == -2.0 && v[1] == 1.0 && near(r.evaluateAt(1.0, 2.0), std::sqrt(5.0), 1E-15));
    CHECK(near(r.curlAt({1.0, 2.0})[0], 2.0, 1E-8) && !r.hasAnalyticalJacobian());
    std::unique_ptr<Function> copy(r.copyFunction());
    std::unique_ptr<Function> c0(r.component(0));
    CHECK(copy && near(copy->evaluateAt(1.0, 2.0), std::sqrt(5.0), 1E-15) && near(c0->evaluateAt(1.0, 2.0), -2.0, 1E-15));
  }

  std::printf("TestVectorField: %d checks, %d failed\n", nChecks, nFailures);
  return nFailures;
}
