#!/bin/bash

####################################################################################################
#
# Datum -- source this script, from the Datum folder, to define the environment variables used to
# build and run Datum:
#
#    cd Datum                         : the folder of Datum
#    source SetupDatum.sh             : the environment variables and the aliases below
#    python3 scripts/BuildDatum.py    : a window to configure and run the build (or: cmake -S src -B build; make -C build install)
#    RunDatum                         : a window to compose and run the workflows (or: bin/Datum <task> <dir>/ <file.xml> <out>/)
#    DatumParticleDb                  : the editor of the particle database (DB/ParticleData/ParticleDb.xml)
#    DatumNucleusDb                   : the editor of the nuclei of the Glauber model (DB/Glauber/NucleusDb.xml)
#    bin/DatumGui                     : the histograms, plots and figures
#    DatumBuild                        : alias of python3 scripts/BuildDatum.py (once this script is sourced)
#    DatumRun                          : alias of bin/Datum, a job: DatumRun <task> <dir>/ <file.xml> <out>/
#    DatumGui                          : alias of bin/DatumGui, e.g. DatumGui file.datum
#
# The Python scripts are in the folder scripts; the aliases pass their arguments on, e.g. RunDatum workflow.xml,
# RunDatum --check workflow.xml, DatumNucleusDb --list.
#
# Tools: cmake 3.14 or later, make, a C++17 compiler (clang or gcc). Optional packages (see BuildDatum.py): Pythia 8
# (https://pythia.org), FastJet (https://fastjet.fr), Herwig 7, ROOT (https://root.cern, for .root files only).
#
# Folders of your data, defined in your shell profile (e.g. ~/.zshrc) rather than here:
#    DATUM_USER_HISTO_IMPORT_PATH, DATUM_USER_HISTO_EXPORT_PATH : histograms read and written
#    DATUM_USER_DATA_IMPORT_PATH,  DATUM_USER_DATA_EXPORT_PATH  : data and calibrations read and written
#
####################################################################################################

export DATUM_ROOT_PATH=`pwd`
export DATUM_SCRIPTS_PATH="$DATUM_ROOT_PATH/scripts/"
export DATUM_SRC_PATH="$DATUM_ROOT_PATH/src/"
export DATUM_BIN_PATH="$DATUM_ROOT_PATH/bin/"
export DATUM_LIB_PATH="$DATUM_ROOT_PATH/lib/"
export DATUM_MACROS_PATH="$DATUM_SRC_PATH/Macros/"
export DATUM_PROJECTS_PATH="$DATUM_ROOT_PATH/projects/"
export DATUM_DATABASE_PATH="$DATUM_ROOT_PATH/DB/"
export DATUM_DATA_IMPORT_PATH="$DATUM_USER_DATA_IMPORT_PATH"
export DATUM_DATA_EXPORT_PATH="$DATUM_USER_DATA_EXPORT_PATH"
export DATUM_CALIB_IMPORT_PATH="$DATUM_USER_DATA_IMPORT_PATH"
export DATUM_CALIB_EXPORT_PATH="$DATUM_USER_DATA_EXPORT_PATH"
export DATUM_HISTOS_IMPORT_PATH="$DATUM_USER_HISTO_IMPORT_PATH"
export DATUM_HISTOS_EXPORT_PATH="$DATUM_USER_HISTO_EXPORT_PATH"
export DATUM_PYTHIA8_PATH="$PYTHIA8"
export DATUM_PYTHIA_ROOT_DIR="$DATUM_PYTHIA8_PATH"
export DATUM_PYTHIA8_INCLUDE_PATH="$DATUM_PYTHIA8_PATH/include/"
export DATUM_PYTHIA8_LIB_PATH="$DATUM_PYTHIA8_PATH/lib/"
export DATUM_FASTJET_PATH="$FASTJET"
export DATUM_FASTJET_INCLUDE_PATH="$DATUM_FASTJET_PATH/include/"
export DATUM_FASTJET_LIB_PATH="$DATUM_FASTJET_PATH/lib/"

export PATH="$DATUM_BIN_PATH:$PATH"
export DYLD_LIBRARY_PATH="$DATUM_LIB_PATH:$DYLD_LIBRARY_PATH"
export LD_LIBRARY_PATH="$DATUM_LIB_PATH:$LD_LIBRARY_PATH"

# the Python front ends, from any folder (bash and zsh)
alias RunDatum="python3 \"${DATUM_SCRIPTS_PATH}RunDatum.py\""
alias DatumParticleDb="python3 \"${DATUM_SCRIPTS_PATH}ParticleDbEditor.py\""
alias DatumNucleusDb="python3 \"${DATUM_SCRIPTS_PATH}NucleusDbEditor.py\""
# build, run a job, and open the histograms
alias DatumBuild="python3 \"${DATUM_SCRIPTS_PATH}BuildDatum.py\""
alias DatumRun="\"${DATUM_BIN_PATH}Datum\""
alias DatumGui="\"${DATUM_BIN_PATH}DatumGui\""

echo "========================================================================================"
echo " Datum 1.0: environment variables"
echo "========================================================================================"
for name in ROOT_PATH SCRIPTS_PATH SRC_PATH BIN_PATH LIB_PATH DATABASE_PATH PROJECTS_PATH MACROS_PATH \
            HISTOS_IMPORT_PATH HISTOS_EXPORT_PATH DATA_IMPORT_PATH DATA_EXPORT_PATH CALIB_IMPORT_PATH CALIB_EXPORT_PATH \
            PYTHIA8_PATH FASTJET_PATH; do
  eval "printf ' %-28s : %s\n' DATUM_$name \"\${DATUM_$name}\""
done
echo "========================================================================================"
echo " Aliases: RunDatum, DatumParticleDb, DatumNucleusDb (the scripts of ${DATUM_SCRIPTS_PATH}),"
echo "          DatumBuild (BuildDatum.py), DatumRun (bin/Datum), DatumGui (bin/DatumGui)"
echo "========================================================================================"
