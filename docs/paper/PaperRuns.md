# Datum paper: runs to make

The runs that complete the remaining `\todo`s of the paper (`docs/paper`): 5 in §10 (examples) and 6 in §11
(validation). When a run is done, tell Claude where its output is: Claude writes the text, the tables and the figures.

## Before you start (home computer)

- **The changes made today are not committed.** They include `PaperPairs.xml`, the fixes to ParticlePair, PtPt, NuDyn
  and Jets, and the move of the Python scripts to `scripts/`. Commit and push them from this computer, then pull at
  home, or the runs below will not find what they need.
- Build Datum with Pythia8 and Jets: `python3 scripts/BuildDatum.py`, or `DatumBuild` once `SetupDatum.sh` is sourced.
- `source SetupDatum.sh` from the Datum folder. It defines `RunDatum`, `DatumBuild`, `DatumRun` and `DatumGui`.
- After the build, refresh the task templates: the Refresh button in RunDatum, or
  `bin/Datum --xml-templates DB/Templates/`.

## 1. §10.1 Pythia: R2, P2 and balance functions

Workflow: `projects/Pythia/pp_13.7TeV/PaperPairs.xml`. It is a copy of `RunPythiaSubSinglePairs.xml` with P2 switched
on. It has 1M events in 10 sub-samples, the particle filters PiP, PiM, KP, KM, PP and PM, and three stages.

```
RunDatum projects/Pythia/pp_13.7TeV/PaperPairs.xml
```

In the window, click **Run all stages**. This runs the sub-samples, combines them, and runs the Derived and BF stages.

Output: `PaperPairs.datum`, `PaperPairsDerived.datum` and `PaperPairsBF.datum`, plus the sub-sample folder, in the
output directory of RunDatum.

Without the window:
```
RunDatum --subsamples projects/Pythia/pp_13.7TeV/PaperPairs.xml <output dir>   # prints the commands to run
RunDatum --combine    projects/Pythia/pp_13.7TeV/PaperPairs.xml <output dir>
```

## 2. §10.3 Performance study (efficiencies and smearers)

Workflow: `projects/Pythia/pp_13.7TeV/RunPythiaWithPerformance.xml`.

1. In DatumGui, under Detector Maps, make or open a maps file with the particle efficiencies and smearers of the
   study. This is your physics choice.
2. In RunDatum, open the workflow and choose that maps file (Filters pane, Detector maps).
3. Save the workflow. This keeps the three derived calculators that RunDatum adds: GlobalAnalyzerDerived,
   ParticleSingleAnalyzer_2Derived and PerformanceAnalyzerDerived.
4. `RunDatum --check projects/Pythia/pp_13.7TeV/RunPythiaWithPerformance.xml` should report 0 errors.
5. Run all stages. Output: `RunAna.datum` and `RunAnaDerived.datum`.

## 3. §11 Benchmarks (Datum against ROOT)

Needs ROOT with Minuit2 (`root-config`) and PYTHIA 8 (`pythia8-config`). Run it on an idle computer, on power, with
nothing else running.

```
cd <Datum folder>
python3 bench/RunBenchmarks.py
```

The script rebuilds Datum with `DATUM_WITH_BENCHMARKS` and `DATUM_WITH_PYTHIA8`. Use `--no-rebuild` to keep the
current build, and `--tables-only` to remake only the tables.

Output: `bench/results/*.csv` and `docs/paper/sections/11_benchmark_tables.tex`. The tables show the computer, the
compiler, ROOT, PYTHIA and the commit, so run it on the computer you want the paper to quote.

## 4. §10.2 Therminator3 against THERMINATOR 2.0.3

**a) Hydro rows of the table.** Run the test with the THERMINATOR 2 folder, the one holding `fomodel/lhyquid2dbi/`:

```
cd <build directory>
THERMINATOR2_DIR=<THERMINATOR 2 folder> ctest -R Therminator3Models --output-on-failure
```

Copy its output for the section "Hydro2D on the Therminator 2 RHIC hypersurface". The THERMINATOR 2 reference values
are already in the test.

**b) Values after decays, and the figure.** These need THERMINATOR 2 events read by Datum, and there is no reader yet.
Tell Claude where THERMINATOR 2 is installed, and give it access to that folder. Claude will check the event file
format, write the reader, and set up the workflow for both programs.

## Status of the `\todo`s

| Section | Item | Needs |
|---|---|---|
| §10.1 | Pythia R2, P2, BF: workflow and figures | run 1 |
| §10.2 | workflow of the comparison; figure; hydro rows and values after decays | run 4 (a, b) |
| §10.3 | smearers and efficiencies | run 2 |
| §11 | object sizes; fill times; memory; files; fits; Pythia per-event cost | run 3 |

Done today: §7 D2(Δη,Δφ) (bug fixed), §11 comparisons with known results, and §10.2 blast-wave rows.
