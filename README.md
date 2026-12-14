# Datum
Datum 1.0, formerly CAP (the Correlation Analysis Package).

The programs, scripts, environment variables (`DATUM_...`), CMake options (`DATUM_WITH_...`) and the C++ namespace
(`Datum`) were renamed with Datum 1.0; the former names of CAP are no longer recognized.

Files written by CAP are not read: `.cap` data files (records `CAPH`, `CAPO`, ...), workflows with a `<CAP>` root,
`CAP::` class names or a `RUNCAP` element, selection files `<CapSelections>`, `~/.CapGui.xml` and `.RunCAP.json`.
Datum reads and writes `.datum` files (records `DTMH`, `DTMO`, ...), workflows `<Datum>` with classes `Datum::...` and
a `RUNDATUM` element, and `~/.DatumGui.xml`.

# Prerequisites
- `cmake` (3.14 or later), `make` and a C++17 compiler. Datum does not need ROOT.
- Optional: `PYTHIA8` (Pythia event generator, `-DDATUM_WITH_PYTHIA8=ON`), with its location in
 ```
 export PYTHIA8=<your_pythia8_directory>
 ```
- Optional: `FastJet` (jet analysis, `-DDATUM_WITH_JETS=ON`), with its location in
 ```
 export FASTJET=<your_fastjet_directory>
 ```
- Optional: `root` (`-DDATUM_WITH_ROOT=ON`: `.root` histogram files in DatumGui and `bin/DatumRootConvert`, the Epos
  and Pythia readers of ROOT event trees), activated with
 ```
 source <your_root_install_path>/bin/thisroot.sh
 ```
- Folders of your histograms and data, in your shell profile:
 ```
 export DATUM_USER_HISTO_IMPORT_PATH=<folder>   DATUM_USER_HISTO_EXPORT_PATH=<folder>
 export DATUM_USER_DATA_IMPORT_PATH=<folder>    DATUM_USER_DATA_EXPORT_PATH=<folder>
 ```

# Build Datum
With the build GUI (Python 3 with tkinter):
```
cd <your_datum_directory>
python3 BuildDatum.py
```
Choose the optional modules (Therminator3, Latex, Jets, Epos, PHSD) and the event generators (Pythia8, Herwig), enter
a build directory name (it is created in `<your_datum_directory>`; several build directories can coexist) and click
Build. The output of cmake and make is shown in the lower half of the window and can be saved to a file.

From a shell:
```
cd <your_datum_directory>
source SetupDatum.sh
cmake -S src -B build
make -C build -j8 install
```
The core modules (Base, Math, Particles, Global, ParticleSingle, ParticlePair, ParticlePair3D, PtPt, NuDyn,
Spherocity, SubSample, Performance, BasicEventGen, Glauber) are always built. Pythia8, Herwig and FastJet are found
from `DATUM_PYTHIA8_DIR`, `DATUM_HERWIG_DIR`, `DATUM_FASTJET_DIR` if set, else from a copy in
`<your_datum_directory>` (`pythia8*`, `Herwig*`, or under `external/`), the environment, or
`pythia8-config`, `Herwig-config`, `fastjet-config`. FastJet is distributed with Datum: its source is in
`external/fastjet/fastjet-X.Y.Z`, and `BuildDatum.py` builds and installs it in `external/fastjet` the first time the
Jets module is built.

# Run
```
python3 RunDatum.py [workflow.xml]     # compose, check and run workflows
bin/DatumGui [file.datum ...]            # histograms, plots and figures
```

# HEPData YAML
Datum reads and writes [HEPData](https://www.hepdata.net) submissions: histograms (with asymmetric systematic
uncertainties, `HistogramSyst`), data points, fits and functions, to and from the YAML tables of hepdata.net.
- In DatumGui: **File > Import > HEPData YAML** and **File > Export > HEPData YAML**, with a preview of what will be
  read or written before OK (Help > HEPData Import and Export).
- In a workflow: the task `Datum::HEPDataExporter` (template `DB/Templates/HEPDataExporter.xml`, example
  `src/core/HEPData/examples/HEPDataExport.xml`).
- In C++: `HEPDataSubmission`, `HEPDataConverter` and `HEPDataPlan` in `src/core/HEPData`.

Built with `-DDATUM_WITH_YAML=ON` (the default; yaml-cpp is distributed in `external/yaml-cpp`). The guide:
[docs/HEPData.md](docs/HEPData.md).
