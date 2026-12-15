# VectorField — design (core/Math/Functions, December 2026)

**Status (14 December 2026):** decisions taken (B, magnitude by default, components of a node together, steps 1–4
first); steps 1–4 implemented and tested (`Functions/tests/TestVectorField.cpp`). Step 5 done: ModelHydro2D and
ModelHydro3D hold the fluid velocity and the derivatives of the distance as two VectorFields (`XmlVectorField`,
`Model::readDistanceDerivatives()`); on test hypersurfaces their integrands are identical, bit for bit, to those of the
previous code, and the interpolation per sampled point is 2.3 times faster (3 cell lookups instead of 7). Next: the
paper and DatumGui (step 6).

A **vector field** maps a point of an n-dimensional space to a vector of m components,
**v**(x₁, …, xₙ) = (v₁, …, vₘ). This note proposes how to add it to Datum alongside `ScalarField`, and lists the
decisions to take before writing it.

Terms, as in `Function`: the **rank** n is the number of variables (the "spatial" position); the number of
**components** m is the size of the value. A `ScalarField` is the case m = 1.

## Why

- **Therminator3** reads the fluid velocity as separate scalar fields (`FluidUx`, `FluidUy`, `FluidRap` in
  `ModelHydro3D.cpp`) and the derivatives of the freeze-out surface as more of them (`DistanceDPhi`, `DistanceDZeta`,
  …). Held as one field, a velocity is interpolated once per point (the 2ⁿ corner weights computed once for all
  components, not once per component), and the components cannot get out of step (different meshes, a component
  forgotten).
- **Gradients**: the gradient of a `ScalarField` is a vector field; `ScalarField::derivative(axis)` today returns
  one component at a time.
- **Physics fields in general**: flow fields, displacement and deformation fields, electric and magnetic fields,
  and any map ℝⁿ → ℝᵐ given on a mesh or by formulas.

## The central decision: a vector value under a scalar `Function`

`Function` is scalar: `evaluateAt()` returns one `double`, and everything built on it (integrals, expectation values,
Fourier transforms, derivatives and gradients, fits, the plots of DatumGui) assumes so. Three ways to place a vector
field:

| | Design | For | Against |
|---|---|---|---|
| **A** | `VectorField : Function`, the scalar `evaluateAt()` returning a component chosen with a setter | Minimal | The result of a const call depends on hidden state; not thread-safe if the choice changes; surprising |
| **B** (proposed) | An abstract `VectorFunction : Function` with a vector interface, whose **scalar view** (what `evaluateAt()` returns) is fixed when the field is made: its magnitude \|**v**\| by default, or one component | A vector field *is* a `Function` (as asked): it plots, integrates and transforms through its scalar view with no new code; the vector interface sits beside it | Two meanings in one object: `gradientAt()` is the gradient of the scalar view, `jacobianAt()` that of the vector |
| **C** | A separate hierarchy, `VectorFunction : Object`, with adaptors giving each component as a `Function` | Cleanest separation | Not a `Function` (contrary to the request); every service needs an adaptor |

**Proposal: B.** The scalar view is a property set at construction, like the constants of `Logistic`, not state
changed between calls: `kMagnitude` (the default: the speed of a flow, the strength of a field) or `kComponent` with
an index. `component(k)` returns the k-th component as a `Function` of its own, so nothing ever needs the view to be
switched.

## Classes

```
Function (abstract, scalar)
├── ScalarField                 (unchanged API; mesh code moved to RegularMesh)
└── VectorFunction (abstract)   rank n, nComponents m, scalar view
    ├── VectorField             constant, or values on a regular mesh (multilinear)
    ├── FunctionVector          m Functions of the same rank (formulas)
    └── (GradientField)         the gradient of a Function, made by VectorFunction::gradientOf(f)
RegularMesh                     the mesh of ScalarField, extracted and shared
```

### `RegularMesh` (new; extracted from `ScalarField`)

The geometry `ScalarField` holds today: minima, maxima and number of nodes per axis, `spacing()`, `coordinate()`,
`volume()`, `random()`, the node index (axis 0 fastest), the bounds checks, and the multilinear cell lookup (the cell
of a point and its 2ⁿ corner weights). `ScalarField` keeps its whole public API and delegates to it; its tests must
pass unchanged. This step is worth doing on its own: it removes the duplication the vector field would otherwise copy.

`interpolateMultilinear()` (InterpolationTools) gains a version for **m interleaved values per node**: the weights
are computed once and applied to the m components.

### `VectorFunction` (abstract, derives from `Function`)

| Member | Meaning |
|---|---|
| `nComponents()` | m |
| `evaluateInto(const double * x, double * v) const = 0` | the one function a derived class must implement: the m components at x, without allocation |
| `valueAt(x)`, `valueAt(x1)`, `valueAt(x1, x2)`, `valueAt(x1, x2, x3)` | **v**(x) as a `VectorND` (rank checked, as `evaluateAt()`) |
| `componentAt(k, x)` | vₖ(x) |
| `evaluateAt(x)` (from `Function`) | the scalar view: \|**v**(x)\| or vₖ(x) |
| `scalarView()`, `viewedComponent()` | how the field is seen as a `Function` (set by the constructors) |
| `component(k)` | vₖ as a new `Function` (a `ScalarField` for a `VectorField`; a copy of the k-th function for a `FunctionVector`) |
| `jacobianAt(x)` | the m × n matrix ∂vᵢ/∂xⱼ (`Matrix`): numerical by default (`Differentiation`, as `gradientAt()`), analytical where overridden |
| `directionalDerivativeAt(x, u)` | J u |
| `divergenceAt(x)` | ∇·**v** (requires m = n) |
| `curlAt(x)` | ∇×**v**: a vector for n = m = 3, the scalar ∂v₂/∂x₁ − ∂v₁/∂x₂ for n = m = 2 |
| `componentIntegrals(low, high)` | the integral of each component over a box (`VectorND`); `integralInRange()` stays that of the scalar view |
| `lineIntegral(path, t0, t1)`, `flux(...)` | later: work along a path, flux through a surface |
| `hasAnalyticalJacobian()` | as `hasAnalyticalDerivative()` |

### `VectorField` (derives from `VectorFunction`; the counterpart of `ScalarField`)

| | `ScalarField` | `VectorField` |
|---|---|---|
| Constant | `ScalarField(name, value, rank)` | `VectorField(name, VectorND value, rank)` |
| Mesh | `ScalarField(name, minima, maxima, nPoints, initial)` | `VectorField(name, minima, maxima, nPoints, m, VectorND initial)` |
| Node values | `f(i, j)`, `valueAt(indices)` | `f(i, j)[c]` through `nodeValue(indices)` / `setNodeValue(indices, v)`, and `f(indices, c)` for one component |
| Storage | n₀ n₁ … values, axis 0 fastest | the m components of a node together, then the nodes as in `ScalarField` (one cache line per corner when interpolating) |
| Evaluation | multilinear, linear extrapolation outside | the same, for the m components at once |
| Derivatives | `derivative(axis)` → `ScalarField` | `derivative(axis)` → `VectorField` (∂**v**/∂xₐ on the same mesh); `divergence()` → `ScalarField`; `curl()` → `VectorField` (3D) or `ScalarField` (2D) |
| Arithmetic | `+=`, `-=`, `+`, `-` | the same, plus `*=` by a number, `dot(other)` → `ScalarField`, `norm()` → `ScalarField` |
| Components | — | `component(k)` → `ScalarField`; `VectorField::fromComponents({ux, uy, …})` (the fields must share one mesh) |
| Gradients | — | `VectorField::gradient(const ScalarField &)`, and `ScalarField::gradient()` returning it |
| Binary records | `"DTMF"`, version 2, fits included | `"DTMW"` (free), version 1: rank, m, scalar view, mesh, values, fits |
| Folders | `Folder::registerType<ScalarField>()` | `Folder::registerType<VectorField>()` in `FolderTypes.cpp` |
| XML | `XmlScalarField::read(element, name)` | `XmlVectorField::read(element, {"FluidUx", "FluidUy"})`: components stored as `VECTOR3D` elements, as Therminator's files are |

Rank-1 to rank-3 conveniences (`xMin()`, `derivativeX()`, …) are not repeated: `ScalarField` keeps them for
compatibility, a new class does not need them.

### `FunctionVector` (derives from `VectorFunction`)

m `Function`s of the same rank, held as copies (`copyFunction()`), giving a vector field from formulas: the
Jacobian is made of their gradients, analytical when theirs are. The gradient of a function is
`VectorFunction::gradientOf(f)`: ∇f for any function with `gradientAt()`, evaluated once per point (an internal class,
rather than n functions each computing the whole gradient). It shows that `VectorFunction` is not tied to meshes, and is short once the base
class exists.

## What does not carry over

- **Fits**: a `VectorField` is not a `ParameterizedFunction` and is not fitted (as `ScalarField`); the `FitList` it
  inherits from `Function` stays empty. A field with fitted parameters would be a later `ParameterizedVectorFunction`.
- **FunctionRegistry**: holds parameterized functions only; not involved.
- **Fourier transforms**: those of `Function` apply to the scalar view; the transform of a component is
  `component(k)->fourierTransform(...)`.
- **DatumGui**: a vector field of rank 2 would be drawn as arrows (a quiver plot) over its magnitude as a heat map —
  a separate piece of work, after the classes.

## Steps

1. `RegularMesh`, and `ScalarField` moved onto it (no change of API; its tests unchanged).
2. `interpolateMultilinear()` for m values per node, with a test against m scalar interpolations.
3. `VectorFunction` and `VectorField`: construction, nodes, evaluation, Jacobian, divergence, curl, arithmetic,
   components, binary records and folders, with a test program (fields of known divergence and curl: a uniform
   rotation, a radial field, the gradient of a quadratic).
4. `FunctionVector` and `ScalarField::gradient()`.
5. Therminator3: the fluid velocity as one `VectorField` (`XmlVectorField`); its outputs compared with those of the
   current code.
6. Paper (section *Functions*, Fig. *FunctionClasses*) and, later, the quiver plots of DatumGui.

## Decisions to take

1. **Placement**: B (proposed), or C if a vector field need not be a `Function`.
2. **Scalar view by default**: the magnitude (proposed), or the first component.
3. **Storage**: components of a node together (proposed: faster interpolation), or one block per component (each
   block then a valid `ScalarField` layout, so `component(k)` is a cheap copy).
4. **Scope of the first version**: steps 1–4 (proposed), with Therminator3 (step 5) after.
