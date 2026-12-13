# Benchmarks: Datum and ROOT

The measurements of the section *Performance* of the paper (`docs/paper/sections/11_validation.tex`).

```
bench/RunBenchmarks.py                 # everything: build, run, tables
bench/RunBenchmarks.py --no-rebuild    # keep the build of Datum as it is
bench/RunBenchmarks.py --tables-only   # only remake the tables from bench/results
```

Needs: the build of Datum (`build/`), `root-config` (ROOT, with Minuit2), `pythia8-config` (PYTHIA 8). What is missing
is skipped with a message. Without `--no-rebuild`, the script turns on the CMake options `DATUM_WITH_BENCHMARKS` and
`DATUM_WITH_PYTHIA8` in `build/`, builds and installs Datum (so `bin/Datum` runs PYTHIA). Run it on an idle computer,
on power.

| File | What it does |
|---|---|
| `BenchCommon.hpp` | shared by all programs: random numbers (the same data for Datum and ROOT), clock, resident memory, CSV output, the cases |
| `DatumBench.cpp` | Datum: filling, memory per bin, files, fits (Levenberg–Marquardt, Poisson, differential evolution, Bayesian), object sizes |
| `RootBench.cpp` | ROOT: the same, with `TH1::Fit` and each minimizer available (Minuit2, Minuit, Fumili2, GSL), Minos, and Minuit2 used directly |
| `PythiaBench.cpp` | PYTHIA 8 alone, and (with `-DWITH_ROOT`) PYTHIA 8 + ParticleSingleAnalyzer written by hand with ROOT histograms |
| `MakeDatumWorkflows.py` | the Datum workflows (generator only; generator + ParticleSingleAnalyzer) and `settings.cmnd`, from `projects/Pythia/pp_13.7TeV/RunPythia.xml` |
| `MakeTables.py` | `bench/results/*.csv` → `docs/paper/sections/11_benchmark_tables.tex` |

Results: `bench/results/*.csv`, one line per measurement: `section,package,case,variant,metric,value,unit`.
