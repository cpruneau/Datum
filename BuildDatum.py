#!/usr/bin/env python3
# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""
BuildDatum.py -- graphical front end to configure and build Datum (formerly BuildCAP.py).

Usage (from anywhere; the script locates Datum from its own position):
    python3 BuildDatum.py                  # open the GUI
    python3 BuildDatum.py --print-commands # print the commands for the saved settings and exit (no GUI)
    python3 BuildDatum.py --fix-autotools <source>  # put the autotools file times of a source tree in order

The window has three parts:
  * a toolbar (top): Build, Stop, Save output, Clear, the build directory name, the build type, the number of parallel
    jobs and whether to install;
  * the options (upper half): the core modules (always built) and the install directory, and the optional modules
    (Glauber, Therminator3, Epos, PHSD, Pythia, Herwig, Sherpa, Thermal-FIST, Jets, ROOT, Latex, Graphics,
    DatumGui); a module that needs an external package has the location of that package on the line below it;
  * the output of cmake and make (lower half), which can be saved to a file.

Build steps (each command is printed in the output pane before it runs):
    FastJet, once: with Jets selected and the FastJet location empty, the FastJet distributed with Datum
    (<Datum>/fastjet-X.Y.Z) is configured, built and installed in <Datum>/external/fastjet (the first place searched)
    if it is not installed there yet; later builds of Datum use it without building it again
    cmake -S <Datum>/src -B <Datum>/<build directory> -DDATUM_WITH_<MODULE>=ON|OFF ... [-DDATUM_PYTHIA8_DIR=...]
    make -C <Datum>/<build directory> -j<N>
    make -C <Datum>/<build directory> install        (if "Install" is checked)

The build directory is created under the Datum directory; several build directories (e.g. build, build-pythia) can
coexist. The libraries are installed in the "Install libraries to" directory ($DATUM_LIB_PATH, <Datum>/lib by default) and
the Datum executable in <Datum>/bin. The environment of SetupDatum.sh is set for the commands, so the GUI does not need to be
started from a shell where SetupDatum.sh was sourced.

External packages (Pythia8, Herwig, Sherpa, Thermal-FIST, FastJet): when the location field is empty, CMake uses a
copy next to Datum (../Herwig/install, ../Sherpa/install, ../Thermal-FIST, ../Fastjet/install) or distributed with Datum
(<Datum>/pythia8*, <Datum>/Herwig*, ..., or the same names under <Datum>/external), then the environment (DATUM_PYTHIA8_PATH
or PYTHIA8, DATUM_HERWIG_PATH or HERWIG_DIR, DATUM_SHERPA_PATH or SHERPA_DIR, DATUM_THERMALFIST_PATH or THERMALFIST_DIR,
DATUM_FASTJET_PATH or FASTJET), then the package's configuration tool (pythia8-config, Herwig-config, Sherpa-config,
fastjet-config). The status line under each location shows what would be used. Sherpa and Thermal-FIST are
placeholders: CMake checks their location, but Datum has no interface to them yet. ROOT is optional (off by default): the
"ROOT" option builds the RootConvert library (.root files in DatumGui, bin/DatumRootConvert) and the readers of ROOT event trees
(Epos, the Pythia event reader); its location sits under it.

The settings are saved in <Datum>/.BuildDatum.json; Save configuration and Load configuration write and read them to and
from other files, by default in <Datum>/configurations (e.g. one per machine or per set of packages). Requires Python 3.7+ with tkinter (on macOS with Homebrew Python:
brew install python-tk).
"""

import datetime
import glob
import json
import os
import queue
import re
import shutil
import signal
import subprocess
import sys
import threading
import time

DATUM_DIR = os.path.dirname(os.path.abspath(__file__))
SRC_DIR = os.path.join(DATUM_DIR, "src")
SETTINGS_FILE = os.path.join(DATUM_DIR, ".BuildDatum.json")
LEGACY_SETTINGS_FILE = os.path.join(DATUM_DIR, ".BuildCAP.json")   # of BuildCAP.py, read if the new one does not exist
#: Default directory of the configuration files (Save configuration, Load configuration), created when needed.
CONFIGURATIONS_DIR = os.path.join(DATUM_DIR, "configurations")

#: Modules always built (see src/CMakeLists.txt); none of them uses ROOT.
CORE_MODULES = ["Base", "Math", "Particles", "Global", "ParticleSingle", "ParticlePair", "ParticlePair3D",
                "PtPt", "NuDyn", "ParticleFlow", "Spherocity", "SubSample", "Performance", "Spreadsheet",
                "BasicEventGen"]

#: Optional modules, in the order of the Optional modules pane: CMake option, label, folder in src (None for a feature
#: or a placeholder without code), description, default, external package (key of EXTERNALS, "ROOT", or None).
#: A module with an external package shows, on the line below it, the location of that package.
OPTIONAL_MODULES = [
    ("DATUM_WITH_GLAUBER",      "Glauber",         "Glauber", "Glauber Monte Carlo of nucleus-nucleus collisions", True, None),
    ("DATUM_WITH_THERMINATOR3", "Therminator3",    "Therminator3", "Thermal model event generator", True, None),
    ("DATUM_WITH_EPOS",         "Epos",            "Epos", "EPOS event reader (needs ROOT)", False, None),
    ("DATUM_WITH_PHSD",         "PHSD",            "PHSD", "PHSD event reader", True, None),
    ("DATUM_WITH_PYTHIA8",      "Pythia",          "Pythia", "Pythia8 event generator interface", False, "PYTHIA8"),
    ("DATUM_WITH_HERWIG",       "Herwig",          "Herwig", "Herwig 7 event generator interface", False, "HERWIG"),
    ("DATUM_WITH_SHERPA",       "Sherpa",          None, "Sherpa event generator (placeholder: no Datum interface yet)",
     False, "SHERPA"),
    ("DATUM_WITH_THERMALFIST",  "Thermal-FIST",    None, "Thermal-FIST hadron resonance gas model (placeholder: no Datum "
     "interface yet)", False, "THERMALFIST"),
    ("DATUM_WITH_JETS",         "Jets",            "Jets", "Jet analysis with FastJet (in progress)", False, "FASTJET"),
    ("DATUM_WITH_ROOT",         "ROOT",            "RootConvert", "ROOT files and trees: RootConvert library (.root files in DatumGui, "
     "bin/DatumRootConvert), Epos and Pythia event readers", False, "ROOT"),
    ("DATUM_WITH_LATEX",        "Latex",           "Latex", "LaTeX documents of results", True, None),
    ("DATUM_WITH_GRAPHICS",     "Graphics",        "Graphics", "2D drawing library (macOS window, bin/MacOsCanvasDemo; in progress)",
     True, None),
    ("DATUM_WITH_GUI",          "DatumGui",          None, "Graphical interface bin/DatumGui (Dear ImGui; needs Graphics)", True, None),
]

#: External packages: key, label, CMake prefix variable, file identifying a valid prefix, bundled globs (relative to
#: the Datum directory; "../X" is a sibling folder of Datum, e.g. ~/Developer/X), environment variables, configuration tool.
EXTERNALS = {
    "PYTHIA8": dict(label="Pythia8", var="DATUM_PYTHIA8_DIR", file="include/Pythia8/Pythia.h",
                    bundled=["pythia8*", "external/pythia8*"], env=["DATUM_PYTHIA8_PATH", "CAP_PYTHIA8_PATH", "PYTHIA8"],
                    tool="pythia8-config"),
    "HERWIG":  dict(label="Herwig", var="DATUM_HERWIG_DIR", file="include/Herwig/API/HerwigAPI.h",
                    bundled=["../Herwig/install", "Herwig*", "herwig*", "external/Herwig*", "external/herwig*"],
                    env=["DATUM_HERWIG_PATH", "CAP_HERWIG_PATH", "HERWIG_DIR"], tool="Herwig-config"),
    "SHERPA":  dict(label="Sherpa", var="DATUM_SHERPA_DIR", file="include/SHERPA-MC/SHERPA/Main/Sherpa.H",
                    bundled=["../Sherpa/install", "Sherpa*", "sherpa*", "external/Sherpa*", "external/sherpa*"],
                    env=["DATUM_SHERPA_PATH", "CAP_SHERPA_PATH", "SHERPA_DIR"], tool="Sherpa-config"),
    "THERMALFIST": dict(label="Thermal-FIST", var="DATUM_THERMALFIST_DIR", file="include/HRGBase.h",
                    bundled=["../Thermal-FIST", "Thermal-FIST*", "external/Thermal-FIST*"],
                    env=["DATUM_THERMALFIST_PATH", "CAP_THERMALFIST_PATH", "THERMALFIST_DIR"], tool=None),
    "FASTJET": dict(label="FastJet", var="DATUM_FASTJET_DIR", file="bin/fastjet-config",   # installed only (not in the source tree)
                    bundled=["external/fastjet", "../Fastjet/install", "fastjet*", "external/fastjet*"], env=["DATUM_FASTJET_PATH", "CAP_FASTJET_PATH", "FASTJET"],
                    tool="fastjet-config"),
}

BUILD_TYPES = ["Release", "RelWithDebInfo", "Debug", "MinSizeRel"]

#: Names that cannot be used as build directories (existing Datum folders).
RESERVED_NAMES = {"src", "lib", "bin", "DB", "doc", "projects", "publications", "Grid", "external"}

#: Extra directories searched for cmake and root-config (a GUI started from the macOS Finder has a minimal PATH).
EXTRA_PATHS = ["/opt/homebrew/bin", "/usr/local/bin", "/Applications/CMake.app/Contents/bin", "/opt/local/bin"]


# ------------------------------------------------------------------------------------------------------------------
# Settings and commands (no GUI: usable and testable without tkinter)
# ------------------------------------------------------------------------------------------------------------------

def default_settings():
    s = {
        "build_dir": "build",
        "build_type": "Release",
        "jobs": max(1, (os.cpu_count() or 2)),
        "install": True,
        "install_lib_dir": os.path.join(DATUM_DIR, "lib"),
        "reconfigure": False,
        "root_dir": "",
        "options": {m[0]: m[4] for m in OPTIONAL_MODULES},
        "prefixes": {key: "" for key in EXTERNALS},
    }
    return s


def read_settings(filename):
    """Settings of a configuration file (JSON, as written by save_settings()), completed with the defaults.
    @raise OSError, ValueError if the file cannot be read or is not a configuration"""
    s = default_settings()
    with open(filename) as f:
        saved = json.load(f)
    if not isinstance(saved, dict):
        raise ValueError("not a BuildDatum configuration")
    if isinstance(saved.get("options"), dict):           # CAP_WITH_...: the names of the options before Datum 1.0
        saved["options"] = {("DATUM_" + k[len("CAP_"):] if k.startswith("CAP_") else k): v
                            for k, v in saved["options"].items()}
    for k, v in saved.items():
        if isinstance(v, dict) and isinstance(s.get(k), dict):
            s[k].update(v)
        else:
            s[k] = v
    return s


def load_settings():
    try:
        return read_settings(SETTINGS_FILE if os.path.exists(SETTINGS_FILE) or not os.path.exists(LEGACY_SETTINGS_FILE)
                             else LEGACY_SETTINGS_FILE)
    except (OSError, ValueError):
        return default_settings()


def write_settings(s, filename):
    """Write settings to a configuration file (JSON). @raise OSError"""
    with open(filename, "w") as f:
        json.dump(s, f, indent=2)


def save_settings(s):
    try:
        write_settings(s, SETTINGS_FILE)
    except OSError:
        pass


def module_dir(folder):
    """Directory of a module: src/<folder>, or src/<group>/<folder> for the module groups (core, models, analysis, tools)."""
    for group in ("", "core", "models", "analysis", "tools"):
        path = os.path.join(SRC_DIR, group, folder)
        if os.path.isdir(path):
            return path
    return None


def search_path():
    return os.environ.get("PATH", "").split(os.pathsep) + EXTRA_PATHS


def which(program, extra_dirs=()):
    """Path of a program in PATH, the given directories or the usual install directories, or None."""
    return shutil.which(program, path=os.pathsep.join(list(extra_dirs) + search_path()))


def run_quiet(cmd):
    try:
        return subprocess.run(cmd, capture_output=True, text=True, timeout=20).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def detect_root(root_dir=""):
    """ROOT installation prefix: the given one, $ROOTSYS, or root-config --prefix. Returns (prefix, how)."""
    if root_dir:
        return root_dir, "set"
    if os.environ.get("ROOTSYS"):
        return os.environ["ROOTSYS"], "$ROOTSYS"
    tool = which("root-config")
    if tool:
        prefix = run_quiet([tool, "--prefix"])
        if prefix:
            return prefix, "root-config"
    return "", "not found"


def detect_external(key, prefix=""):
    """Prefix that CMake would use for an external package (same order as datum_resolve_prefix in src/CMakeLists.txt).

    Returns (prefix, message); prefix is "" if not found.
    """
    ext = EXTERNALS[key]
    if prefix:
        if os.path.exists(os.path.join(prefix, ext["file"])):
            return prefix, "location field"
        return "", "%s does not contain %s" % (prefix, ext["file"])
    candidates = []
    for pattern in ext["bundled"]:
        where = "next to Datum" if pattern.startswith("../") else "distributed with Datum"
        candidates += [(os.path.normpath(p), where) for p in sorted(glob.glob(os.path.join(DATUM_DIR, pattern)))
                       if os.path.isdir(p)]
    for env in ext["env"]:
        if os.environ.get(env):
            candidates.append((os.environ[env], "$" + env))
    tool = which(ext["tool"]) if ext["tool"] else None
    if tool:
        p = run_quiet([tool, "--prefix"])
        if p:
            candidates.append((p, ext["tool"]))
    unbuilt = []
    for path, how in candidates:
        path = path.rstrip("/")
        if os.path.exists(os.path.join(path, ext["file"])):
            return path, how
        unbuilt.append(path)
    if unbuilt:
        return "", "not usable (not built or installed?): " + ", ".join(unbuilt)
    return "", "not found"


#: Prefix of the FastJet built and installed by BuildDatum (from the source tree distributed with Datum).
FASTJET_PREFIX = os.path.join(DATUM_DIR, "external", "fastjet")


def fastjet_source():
    """Source tree of FastJet distributed with Datum (<Datum>/fastjet-X.Y.Z or <Datum>/external/fastjet-X.Y.Z), or None."""
    for pattern in ("fastjet-[0-9]*", os.path.join("external", "fastjet-[0-9]*")):
        for path in sorted(glob.glob(os.path.join(DATUM_DIR, pattern)), reverse=True):
            if os.path.isfile(os.path.join(path, "configure")):
                return path
    return None


def fastjet_build_needed(s):
    """True if the build must first build and install the distributed FastJet in external/fastjet: Jets is selected,
    the FastJet location field is empty, FastJet is not installed there yet and its source tree is present. Once it is
    installed, the builds of Datum use it without building it again."""
    return (bool(s["options"].get("DATUM_WITH_JETS")) and not s["prefixes"].get("FASTJET", "").strip()
            and not fastjet_installed() and fastjet_source() is not None)


def fastjet_installed():
    """True if FastJet is installed in external/fastjet and usable there. On macOS, the libraries must also name
    themselves in external/fastjet/lib (otool -D): libraries linked for another prefix keep that prefix as their install
    name, and Datum, linked to them, would then look for them in the other place."""
    if not os.path.isfile(os.path.join(FASTJET_PREFIX, "bin", "fastjet-config")):
        return False
    if sys.platform != "darwin":
        return True
    otool = which("otool")
    library = os.path.join(FASTJET_PREFIX, "lib", "libfastjet.dylib")
    if not otool or not os.path.exists(library):
        return os.path.exists(library) or not otool
    lines = (run_quiet([otool, "-D", library]) or "").splitlines()
    return len(lines) >= 2 and os.path.realpath(os.path.dirname(lines[-1].strip())) == os.path.realpath(os.path.join(FASTJET_PREFIX, "lib"))


def fix_autotools_times(source):
    """Give the autotools files of a source tree (and of its sub-packages, e.g. SISCone) the order of times make
    expects: configure.ac, Makefile.am and m4/* < aclocal.m4 < configure < Makefile.in, *.h.in. A git checkout gives them arbitrary
    times, and make then reruns aclocal/automake, which are usually not installed ("aclocal-1.16 is missing")."""
    base = time.time() - 600
    fixed = []
    for directory, dirs, files in os.walk(source):
        dirs[:] = [d for d in dirs if not d.startswith(".")]
        if "configure.ac" not in files:
            continue
        def touch(path, offset):
            if os.path.isfile(path):
                os.utime(path, (base + offset, base + offset))
        touch(os.path.join(directory, "configure.ac"), 0)
        touch(os.path.join(directory, "acinclude.m4"), 0)
        for m4 in glob.glob(os.path.join(directory, "m4", "*")):
            touch(m4, 0)
        for sub, subdirs, subfiles in os.walk(directory):
            for name in subfiles:
                if name.endswith(".am"):
                    touch(os.path.join(sub, name), 0)
        touch(os.path.join(directory, "aclocal.m4"), 10)
        touch(os.path.join(directory, "configure"), 20)
        for sub, subdirs, subfiles in os.walk(directory):
            for name in subfiles:
                if name == "Makefile.in" or name.endswith(".h.in"):
                    touch(os.path.join(sub, name), 30)
        fixed.append(directory)
    return fixed


def fastjet_commands(s):
    """Commands building the distributed FastJet and installing it in external/fastjet (see fastjet_build_needed())."""
    source = fastjet_source()
    make = which("make") or "make"
    quote = lambda t: "'" + t.replace("'", "'\\''") + "'"
    return [("FastJet: fixing the autotools file times", [sys.executable, os.path.abspath(__file__), "--fix-autotools", source]),
            ("FastJet: configuring", ["/bin/sh", "-c", "cd %s && ./configure --prefix=%s" % (quote(source), quote(FASTJET_PREFIX))]),
            ("FastJet: removing the previous build (libraries linked for another prefix)", [make, "-C", source, "clean"]),
            ("FastJet: building", [make, "-C", source, "-j%d" % int(s["jobs"])]),
            ("FastJet: installing in external/fastjet", [make, "-C", source, "install"])]


def valid_build_dir_name(name):
    """Error message for an invalid build directory name, or None."""
    if not name:
        return "Enter a build directory name."
    if not re.fullmatch(r"[A-Za-z0-9._+-]+", name) or name in (".", ".."):
        return "Use letters, digits, '.', '_', '+' or '-' only (one directory directly under Datum)."
    if name in RESERVED_NAMES:
        return "'%s' is a Datum folder; choose another name." % name
    path = os.path.join(DATUM_DIR, name)
    if os.path.exists(path) and not os.path.isdir(path):
        return "'%s' exists and is not a directory." % name
    if os.path.isdir(path) and os.listdir(path) and not os.path.exists(os.path.join(path, "CMakeCache.txt")):
        return "'%s' exists, is not empty, and is not a CMake build directory." % name
    return None


def existing_build_dirs():
    return sorted(d for d in os.listdir(DATUM_DIR)
                  if os.path.isfile(os.path.join(DATUM_DIR, d, "CMakeCache.txt")))


def read_cmake_cache(build_dir):
    """Datum options and prefixes stored in the CMake cache of a build directory: {name: value}."""
    values = {}
    try:
        with open(os.path.join(DATUM_DIR, build_dir, "CMakeCache.txt")) as f:
            for line in f:
                m = re.match(r"(DATUM_WITH_\w+|DATUM_\w+_DIR|CMAKE_BUILD_TYPE):\w+=(.*)$", line.strip())
                if m:
                    values[m.group(1)] = m.group(2)
    except OSError:
        pass
    return values


def library_path_environment(env, lib):
    """Library search path of the commands (env changed in place): the Datum libraries first.

    On macOS, DYLD_LIBRARY_PATH is set to the Datum libraries only, the value inherited from the shell being dropped:
    dyld looks for every library by file name in its directories first, even for a library linked with a full path, so
    another installation listed there (e.g. an older Pythia or FastJet) replaced the one Datum was built with and
    bin/Datum stopped at startup ("Symbol not found"). The Datum programs and libraries name their dependencies themselves
    (rpath, full install names), so nothing else is needed. On Linux, LD_LIBRARY_PATH keeps the inherited value after the
    Datum libraries (the external packages may rely on it)."""
    if sys.platform == "darwin":
        env["DYLD_LIBRARY_PATH"] = lib
    else:
        env["LD_LIBRARY_PATH"] = lib + (os.pathsep + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    return env


def build_environment(s):
    """Environment of the build commands: that of SetupDatum.sh, ROOT, and the install directories."""
    env = dict(os.environ)
    lib = s["install_lib_dir"].rstrip("/") + "/"
    env.update({
        "DATUM_ROOT_PATH": DATUM_DIR,
        "DATUM_SRC_PATH": SRC_DIR + "/",
        "DATUM_BIN_PATH": os.path.join(DATUM_DIR, "bin") + "/",
        "DATUM_LIB_PATH": lib,
        "DATUM_MACROS_PATH": os.path.join(SRC_DIR, "Macros") + "/",
        "DATUM_PROJECTS_PATH": os.path.join(DATUM_DIR, "projects") + "/",
        "DATUM_DATABASE_PATH": os.path.join(DATUM_DIR, "DB") + "/",
    })
    path = env.get("PATH", "").split(os.pathsep)
    root, _ = detect_root(s.get("root_dir", ""))
    if root:
        env["ROOTSYS"] = root
        path.insert(0, os.path.join(root, "bin"))
        prefix_path = env.get("CMAKE_PREFIX_PATH", "")
        env["CMAKE_PREFIX_PATH"] = root + (os.pathsep + prefix_path if prefix_path else "")
    path += [p for p in EXTRA_PATHS if p not in path]
    env["PATH"] = os.pathsep.join(path)
    library_path_environment(env, lib)
    for var in [v for v in env if v.startswith("DATUM_")]:   # their former names (CAP_...), for the scripts of CAP
        env["CAP_" + var[len("DATUM_"):]] = env[var]
    return env


def build_commands(s):
    """List of (description, command) of a build with settings s (see the module documentation)."""
    build_dir = os.path.join(DATUM_DIR, s["build_dir"])
    cmake = which("cmake") or "cmake"
    make = which("make") or "make"
    configure = [cmake, "-S", SRC_DIR, "-B", build_dir]
    if not os.path.exists(os.path.join(build_dir, "CMakeCache.txt")) or s.get("reconfigure"):
        configure += ["-G", "Unix Makefiles"]          # the generator can only be chosen for a new cache
    configure.append("-DCMAKE_BUILD_TYPE=%s" % s["build_type"])
    known = {m[0] for m in OPTIONAL_MODULES}   # options of older settings files (e.g. DATUM_WITH_ROOT_FILES) are dropped
    for opt, value in sorted(s["options"].items()):
        if opt in known:
            configure.append("-D%s=%s" % (opt, "ON" if value else "OFF"))
    for key, ext in EXTERNALS.items():
        # an empty value lets CMake search again (distributed copy, environment, configuration tool)
        configure.append("-D%s=%s" % (ext["var"], s["prefixes"].get(key, "")))
    commands = fastjet_commands(s) if fastjet_build_needed(s) else []
    commands += [("Configuring with CMake", configure),
                ("Building", [make, "-C", build_dir, "-j%d" % int(s["jobs"])])]
    if s.get("install"):
        commands.append(("Installing", [make, "-C", build_dir, "install"]))
    return commands


def shell_text(cmd):
    return " ".join(c if re.fullmatch(r"[\w@%+=:,./-]+", c) else "'" + c.replace("'", "'\\''") + "'" for c in cmd)


# ------------------------------------------------------------------------------------------------------------------
# GUI
# ------------------------------------------------------------------------------------------------------------------

def run_gui():
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from tkinter.scrolledtext import ScrolledText
    from DatumToolTip import ToolTip        # hints of the widgets (dark text on pale yellow, any theme)

    class BuildDatumApp:
        def __init__(self, root):
            self.root = root
            self.settings = load_settings()
            self.process = None
            self.worker = None
            self.stop_requested = False
            self.queue = queue.Queue()
            self.start_time = None
            root.title("Datum Build")
            root.geometry("1180x960")
            root.minsize(900, 600)
            style = ttk.Style()
            if "clam" in style.theme_names() and sys.platform != "darwin":
                style.theme_use("clam")
            style.configure("Build.TButton", font=("TkDefaultFont", 12, "bold"))
            self._make_toolbar()
            panes = ttk.PanedWindow(root, orient=tk.VERTICAL)
            panes.pack(fill=tk.BOTH, expand=True, padx=6, pady=(0, 6))
            options = ttk.Frame(panes)
            output = ttk.Frame(panes)
            panes.add(options, weight=3)
            panes.add(output, weight=2)
            self._make_options(options)
            self._make_output(output)
            self.status = tk.StringVar(value="Ready")
            ttk.Label(root, textvariable=self.status, anchor="w", relief=tk.SUNKEN).pack(fill=tk.X, side=tk.BOTTOM)
            self._on_build_dir_changed()
            self._detect_all()
            root.protocol("WM_DELETE_WINDOW", self._on_close)
            root.after(50, self._poll_queue)

        # ---------------------------------------------------------------------------------------------- toolbar
        def _make_toolbar(self):
            s = self.settings
            bar = ttk.Frame(self.root, padding=(6, 6, 6, 2))
            bar.pack(fill=tk.X)
            self.build_button = ttk.Button(bar, text="\u25B6 Build", style="Build.TButton", command=self.start_build)
            self.build_button.pack(side=tk.LEFT)
            ToolTip(self.build_button, "Configure with CMake, build with make, and install if Install is checked; "
                                       "each command is printed in the output before it runs")
            self.stop_button = ttk.Button(bar, text="\u25A0 Stop", command=self.stop_build, state=tk.DISABLED)
            self.stop_button.pack(side=tk.LEFT, padx=(4, 0))
            ToolTip(self.stop_button, "Stop the build that is running")
            ToolTip(ttk.Button(bar, text="Load configuration\u2026", command=self.load_configuration),
                    "Read the settings of the window from a configuration file (e.g. one per computer or per set of "
                    "packages)").widget.pack(side=tk.LEFT, padx=(12, 0))
            ToolTip(ttk.Button(bar, text="Save configuration\u2026", command=self.save_configuration),
                    "Write the settings of the window to a configuration file, to load them again later"
                    ).widget.pack(side=tk.LEFT, padx=(4, 12))
            ToolTip(ttk.Button(bar, text="Save output\u2026", command=self.save_output),
                    "Save the output of CMake and make below to a text file").widget.pack(side=tk.LEFT, padx=(4, 0))
            ToolTip(ttk.Button(bar, text="Clear", command=self.clear_output),
                    "Clear the output below").widget.pack(side=tk.LEFT, padx=(4, 12))
            ttk.Label(bar, text="Datum: " + DATUM_DIR, foreground="gray40").pack(side=tk.RIGHT)
            bar = ttk.Frame(self.root, padding=(6, 2, 6, 4))     # second row: build settings
            bar.pack(fill=tk.X)
            ttk.Label(bar, text="Build directory:").pack(side=tk.LEFT)
            self.build_dir = tk.StringVar(value=s["build_dir"])
            self.build_dir_box = ttk.Combobox(bar, textvariable=self.build_dir, width=16,
                                              values=existing_build_dirs(), postcommand=self._refresh_build_dirs)
            self.build_dir_box.pack(side=tk.LEFT, padx=(4, 0))
            self.build_dir_box.bind("<<ComboboxSelected>>", lambda e: self._on_build_dir_changed())
            self.build_dir_box.bind("<FocusOut>", lambda e: self._on_build_dir_changed())
            self.build_dir_box.bind("<Return>", lambda e: self._on_build_dir_changed())
            self.build_dir_note = ttk.Label(bar, text="", foreground="gray40")
            self.build_dir_note.pack(side=tk.LEFT, padx=(4, 12))
            ttk.Label(bar, text="Type:").pack(side=tk.LEFT)
            self.build_type = tk.StringVar(value=s["build_type"])
            ttk.Combobox(bar, textvariable=self.build_type, values=BUILD_TYPES, width=13,
                         state="readonly").pack(side=tk.LEFT, padx=(4, 12))
            ttk.Label(bar, text="Jobs:").pack(side=tk.LEFT)
            self.jobs = tk.IntVar(value=int(s["jobs"]))
            ttk.Spinbox(bar, from_=1, to=128, textvariable=self.jobs, width=4).pack(side=tk.LEFT, padx=(4, 12))
            self.install = tk.BooleanVar(value=s["install"])
            ToolTip(ttk.Checkbutton(bar, text="Install", variable=self.install),
                    "After the build, install the libraries and programs (make install): Datum's lib and bin"
                    ).widget.pack(side=tk.LEFT)
            self.reconfigure = tk.BooleanVar(value=False)
            ToolTip(ttk.Checkbutton(bar, text="Fresh configure", variable=self.reconfigure),
                    "Configure as for a new build folder (the generator, Unix Makefiles, is given to CMake again) "
                    "even if the build folder was configured before").widget.pack(side=tk.LEFT, padx=(8, 0))

        # ---------------------------------------------------------------------------------------------- options
        def _make_options(self, parent):
            s = self.settings
            parent.columnconfigure(0, weight=0)
            parent.columnconfigure(1, weight=1)
            parent.rowconfigure(0, weight=1)

            # left column: core modules, install directory, Detect
            left = ttk.Frame(parent)
            left.grid(row=0, column=0, sticky="nsew", padx=(0, 6), pady=6)
            core = ttk.LabelFrame(left, text="Core modules (always built)", padding=8)
            core.pack(fill=tk.X)
            self.core_vars = []
            rows = (len(CORE_MODULES) + 1) // 2
            for i, name in enumerate(CORE_MODULES):
                var = tk.BooleanVar(value=True)
                self.core_vars.append(var)
                ToolTip(ttk.Checkbutton(core, text=name, variable=var, state=tk.DISABLED),
                        "Core module: always built").widget.grid(row=i % rows, column=i // rows, sticky="w", padx=(0, 10))
            inst = ttk.LabelFrame(left, text="Install libraries to", padding=8)
            inst.pack(fill=tk.X, pady=(8, 0))
            inst.columnconfigure(0, weight=1)
            self.install_lib_dir = tk.StringVar(value=s["install_lib_dir"])
            ttk.Entry(inst, textvariable=self.install_lib_dir, width=34).grid(row=0, column=0, sticky="ew", padx=(0, 4))
            ToolTip(ttk.Button(inst, text="Browse\u2026", width=8, command=lambda: self._browse(self.install_lib_dir)),
                    "Choose the folder where the libraries are installed").widget.grid(row=0, column=1)
            ToolTip(ttk.Button(left, text="Detect packages again", command=self._detect_all),
                    "Search again for the external packages (Pythia, Herwig, FastJet, ROOT, ...) and show which "
                    "installation CMake will use").widget.pack(anchor="e", pady=(8, 0))

            # right column: optional modules, each package location indented under its module (scrollable)
            outer = ttk.LabelFrame(parent, text="Optional modules", padding=(8, 4))
            outer.grid(row=0, column=1, sticky="nsew", padx=(6, 0), pady=6)
            canvas = tk.Canvas(outer, highlightthickness=0, borderwidth=0)
            scroll = ttk.Scrollbar(outer, orient=tk.VERTICAL, command=canvas.yview)
            canvas.configure(yscrollcommand=scroll.set)
            scroll.pack(side=tk.RIGHT, fill=tk.Y)
            canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
            pane = ttk.Frame(canvas)
            window = canvas.create_window((0, 0), window=pane, anchor="nw")
            self.wrap_labels = []          # descriptions and status lines: wrapped to the width of the pane
            def on_pane_configure(event):
                canvas.configure(scrollregion=canvas.bbox("all"))
                for label in self.wrap_labels:
                    width = max(150, event.width - label.winfo_x() - 8)
                    if int(str(label.cget("wraplength")) or 0) != width:
                        label.configure(wraplength=width)
            pane.bind("<Configure>", on_pane_configure)
            canvas.bind("<Configure>", lambda e: canvas.itemconfigure(window, width=e.width))
            def wheel(event):
                if sys.platform == "darwin":
                    canvas.yview_scroll(-event.delta, "units")
                elif event.num in (4, 5):
                    canvas.yview_scroll(-1 if event.num == 4 else 1, "units")
                else:
                    canvas.yview_scroll(-event.delta // 120, "units")
            def bind_wheel(_):
                for seq in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
                    canvas.bind_all(seq, wheel)
            def unbind_wheel(_):
                for seq in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
                    canvas.unbind_all(seq)
            pane.bind("<Enter>", bind_wheel)
            pane.bind("<Leave>", unbind_wheel)

            pane.columnconfigure(2, weight=1)
            self.option_vars = {}
            self.prefix_vars = {}
            self.detect_labels = {}
            self.prefix_widgets = {}
            self.module_external = {}
            row = 0
            for opt, label, folder, desc, _, ext_key in OPTIONAL_MODULES:
                var = tk.BooleanVar(value=bool(s["options"].get(opt)))
                self.option_vars[opt] = var
                ToolTip(ttk.Checkbutton(pane, text=label, variable=var, command=self._update_dependent_rows),
                        "Build the module %s (CMake option %s): %s" % (label, opt, desc)).widget.grid(
                    row=row, column=0, columnspan=2, sticky="w", pady=(4, 0))
                text = desc
                if folder and not module_dir(folder):
                    text += "  (Datum interface not written yet)"
                description = ttk.Label(pane, text=text, foreground="gray35", justify=tk.LEFT)
                description.grid(row=row, column=2, columnspan=3, sticky="w", padx=(6, 0), pady=(4, 0))
                self.wrap_labels.append(description)
                row += 1
                if ext_key:
                    self.module_external[opt] = ext_key
                    if ext_key == "ROOT":
                        self.root_dir = tk.StringVar(value=s.get("root_dir", ""))
                        var_loc = self.root_dir
                    else:
                        var_loc = tk.StringVar(value=s["prefixes"].get(ext_key, ""))
                        self.prefix_vars[ext_key] = var_loc
                    name = "ROOT" if ext_key == "ROOT" else EXTERNALS[ext_key]["label"]
                    ttk.Label(pane, text=name + " location:").grid(row=row, column=1, sticky="e", padx=(24, 4))
                    entry = ttk.Entry(pane, textvariable=var_loc)
                    entry.grid(row=row, column=2, sticky="ew", padx=(6, 4))
                    button = ttk.Button(pane, text="Browse\u2026", width=8, command=lambda v=var_loc: self._browse(v))
                    ToolTip(button, "Choose the installation of %s (the folder holding its include and lib folders); "
                                    "empty: CMake searches for it" % name)
                    button.grid(row=row, column=3)
                    detected = ttk.Label(pane, text="", foreground="gray35", justify=tk.LEFT)
                    self.wrap_labels.append(detected)
                    detected.grid(row=row + 1, column=2, columnspan=3, sticky="w", padx=(6, 0))
                    self.detect_labels[ext_key] = detected
                    self.prefix_widgets[ext_key] = (entry, button)
                    var_loc.trace_add("write", lambda *a, k=ext_key: self._detect(k))
                    row += 2
            self._update_dependent_rows()

        def _update_dependent_rows(self):
            """A package location can be edited when its module is checked."""
            for opt, key in self.module_external.items():
                needed = self.option_vars[opt].get()
                entry, button = self.prefix_widgets[key]
                state = tk.NORMAL if needed else tk.DISABLED
                entry.configure(state=state)
                button.configure(state=state)

        def _browse(self, var):
            path = filedialog.askdirectory(initialdir=var.get() or DATUM_DIR, mustexist=True)
            if path:
                var.set(path)

        def _detect(self, key):
            if key == "ROOT":
                prefix, how = detect_root(self.root_dir.get().strip())
                note = ""
                if not prefix:
                    how = "not found: enter the ROOT installation directory (needed only with the ROOT option)"
            else:
                prefix, how = detect_external(key, self.prefix_vars[key].get().strip())
                note = ""
                if key == "FASTJET" and not self.prefix_vars[key].get().strip() \
                        and fastjet_source() and not fastjet_installed():
                    prefix, how = FASTJET_PREFIX, "will be built from %s with Jets" % os.path.basename(fastjet_source())
            if prefix:
                text, color = "\u2714 %s (%s)%s" % (prefix, how, note), "dark green"
            else:
                text, color = "\u2716 %s" % how, "firebrick"
            self.detect_labels[key].configure(text=text, foreground=color)

        def _detect_all(self):
            for key in self.detect_labels:
                self._detect(key)

        def _refresh_build_dirs(self):
            self.build_dir_box.configure(values=existing_build_dirs())

        def _on_build_dir_changed(self):
            name = self.build_dir.get().strip()
            error = valid_build_dir_name(name)
            if error:
                self.build_dir_note.configure(text="\u2716 invalid", foreground="firebrick")
                return
            cache = read_cmake_cache(name)
            if cache:
                self.build_dir_note.configure(text="existing (options loaded)", foreground="gray40")
                for opt, var in self.option_vars.items():
                    if opt in cache:
                        var.set(cache[opt].upper() in ("ON", "1", "TRUE", "YES"))
                for key, ext in EXTERNALS.items():
                    if cache.get(ext["var"]) is not None and key in self.prefix_vars:
                        self.prefix_vars[key].set(cache[ext["var"]])
                if cache.get("CMAKE_BUILD_TYPE") in BUILD_TYPES:
                    self.build_type.set(cache["CMAKE_BUILD_TYPE"])
                self._update_dependent_rows()
            else:
                self.build_dir_note.configure(text="new", foreground="gray40")

        # ---------------------------------------------------------------------------------------------- output
        def _make_output(self, parent):
            header = ttk.Frame(parent)
            header.pack(fill=tk.X)
            ttk.Label(header, text="Output of cmake and make").pack(side=tk.LEFT)
            self.autoscroll = tk.BooleanVar(value=True)
            ToolTip(ttk.Checkbutton(header, text="Follow output", variable=self.autoscroll),
                    "Keep the last line of the output in view during the build").widget.pack(side=tk.RIGHT)
            font = ("Menlo", 11) if sys.platform == "darwin" else ("DejaVu Sans Mono", 10)
            self.output = ScrolledText(parent, wrap=tk.NONE, font=font, height=15, background="#1e1e1e",
                                       foreground="#d4d4d4", insertbackground="#d4d4d4")
            self.output.pack(fill=tk.BOTH, expand=True)
            hbar = ttk.Scrollbar(parent, orient=tk.HORIZONTAL, command=self.output.xview)
            hbar.pack(fill=tk.X)
            self.output.configure(xscrollcommand=hbar.set)
            self.output.tag_configure("command", foreground="#4fc1ff", font=font + ("bold",))
            self.output.tag_configure("error", foreground="#f48771")
            self.output.tag_configure("warning", foreground="#dcdcaa")
            self.output.tag_configure("success", foreground="#89d185", font=font + ("bold",))
            self.output.tag_configure("failure", foreground="#f48771", font=font + ("bold",))
            self.output.configure(state=tk.DISABLED)

        def append(self, text, tag=None):
            self.output.configure(state=tk.NORMAL)
            self.output.insert(tk.END, text, tag)
            self.output.configure(state=tk.DISABLED)
            if self.autoscroll.get():
                self.output.see(tk.END)

        @staticmethod
        def line_tag(line):
            low = line.lower()
            if "error" in low or "fatal" in low or "undefined reference" in low or "undefined symbol" in low:
                return "error"
            if "warning" in low:
                return "warning"
            return None

        def clear_output(self):
            self.output.configure(state=tk.NORMAL)
            self.output.delete("1.0", tk.END)
            self.output.configure(state=tk.DISABLED)

        def save_output(self):
            name = self.build_dir.get().strip() or "build"
            directory = os.path.join(DATUM_DIR, name) if os.path.isdir(os.path.join(DATUM_DIR, name)) else DATUM_DIR
            filename = filedialog.asksaveasfilename(
                title="Save the build output", initialdir=directory,
                initialfile="%s_%s.log" % (name, datetime.datetime.now().strftime("%Y%m%d_%H%M%S")),
                defaultextension=".log", filetypes=[("Log files", "*.log"), ("Text files", "*.txt"), ("All files", "*")])
            if not filename:
                return
            try:
                with open(filename, "w") as f:
                    f.write(self.output.get("1.0", "end-1c"))
                self.status.set("Output saved to %s" % filename)
            except OSError as e:
                messagebox.showerror("Save output", "Cannot write %s:\n%s" % (filename, e))

        # ---------------------------------------------------------------------------------------------- configurations
        def load_configuration(self):
            """Read a configuration file (written by Save configuration, or .BuildDatum.json) into the window."""
            filename = filedialog.askopenfilename(
                title="Load a build configuration", initialdir=self._configurations_dir(),
                filetypes=[("BuildDatum configurations", "*.json"), ("All files", "*")])
            if not filename:
                return
            try:
                s = read_settings(filename)
            except (OSError, ValueError) as e:
                messagebox.showerror("Load configuration", "Cannot read %s:\n%s" % (filename, e))
                return
            self.apply_settings(s)
            self.status.set("Configuration loaded from %s" % filename)

        @staticmethod
        def _configurations_dir():
            """<Datum>/configurations, created if needed (Datum itself if it cannot be created)."""
            try:
                os.makedirs(CONFIGURATIONS_DIR, exist_ok=True)
                return CONFIGURATIONS_DIR
            except OSError:
                return DATUM_DIR

        def save_configuration(self):
            """Write the settings of the window to a configuration file."""
            filename = filedialog.asksaveasfilename(
                title="Save the build configuration", initialdir=self._configurations_dir(),
                initialfile="BuildDatum_%s.json" % (self.build_dir.get().strip() or "build"),
                defaultextension=".json", filetypes=[("BuildDatum configurations", "*.json"), ("All files", "*")])
            if not filename:
                return
            s = dict(self.current_settings())
            s["reconfigure"] = False
            try:
                write_settings(s, filename)
                self.status.set("Configuration saved to %s" % filename)
            except OSError as e:
                messagebox.showerror("Save configuration", "Cannot write %s:\n%s" % (filename, e))

        def apply_settings(self, s):
            """Show settings s in the window (the options of the configuration win over those of an existing build
            directory) and keep them."""
            self.settings = s
            self.build_dir.set(s.get("build_dir", "build"))
            if s.get("build_type") in BUILD_TYPES:
                self.build_type.set(s["build_type"])
            try:
                self.jobs.set(max(1, int(s.get("jobs", 1))))
            except (ValueError, TypeError):
                self.jobs.set(1)
            self.install.set(bool(s.get("install", True)))
            self.reconfigure.set(bool(s.get("reconfigure", False)))
            self.install_lib_dir.set(s.get("install_lib_dir", "") or os.path.join(DATUM_DIR, "lib"))
            self.root_dir.set(s.get("root_dir", ""))
            for opt, var in self.option_vars.items():
                if opt in s.get("options", {}):
                    var.set(bool(s["options"][opt]))
            for key, var in self.prefix_vars.items():
                var.set(s.get("prefixes", {}).get(key, ""))
            name = self.build_dir.get().strip()
            if valid_build_dir_name(name):
                self.build_dir_note.configure(text="\u2716 invalid", foreground="firebrick")
            else:
                self.build_dir_note.configure(text="existing" if read_cmake_cache(name) else "new", foreground="gray40")
            self._update_dependent_rows()
            self._detect_all()
            save_settings(self.current_settings())

        # ---------------------------------------------------------------------------------------------- build
        def current_settings(self):
            s = self.settings
            s["build_dir"] = self.build_dir.get().strip()
            s["build_type"] = self.build_type.get()
            try:
                s["jobs"] = max(1, int(self.jobs.get()))
            except (ValueError, tk.TclError):
                s["jobs"] = 1
            s["install"] = bool(self.install.get())
            s["reconfigure"] = bool(self.reconfigure.get())
            s["install_lib_dir"] = self.install_lib_dir.get().strip() or os.path.join(DATUM_DIR, "lib")
            s["root_dir"] = self.root_dir.get().strip()
            s["options"] = {opt: bool(var.get()) for opt, var in self.option_vars.items()}
            s["prefixes"] = {key: var.get().strip() for key, var in self.prefix_vars.items()}
            return s

        def check(self, s):
            error = valid_build_dir_name(s["build_dir"])
            if error:
                return error
            if not which("cmake"):
                return "cmake was not found (looked in PATH and %s)." % ", ".join(EXTRA_PATHS)
            if not which("make"):
                return "make was not found."
            if s["options"].get("DATUM_WITH_ROOT") and not detect_root(s["root_dir"])[0]:
                return "ROOT was not found: enter its installation directory (the one containing bin/root-config), or uncheck ROOT."
            missing = []
            for opt, _, _, _, _, key in OPTIONAL_MODULES:
                if key == "FASTJET" and fastjet_build_needed(s):
                    continue                             # built and installed in external/fastjet before Datum
                if key in EXTERNALS and s["options"].get(opt) and not detect_external(key, s["prefixes"].get(key, ""))[0]:
                    missing.append(EXTERNALS[key]["label"])
            if missing:
                return ("%s selected but not found. Enter the installation directory, or uncheck the option."
                        % " and ".join(missing))
            return None

        def start_build(self):
            if self.worker and self.worker.is_alive():
                return
            s = self.current_settings()
            error = self.check(s)
            if error:
                messagebox.showerror("Cannot build", error)
                return
            save_settings({k: v for k, v in s.items() if k != "reconfigure"})
            build_dir = os.path.join(DATUM_DIR, s["build_dir"])
            try:
                os.makedirs(build_dir, exist_ok=True)
                os.makedirs(s["install_lib_dir"], exist_ok=True)
                os.makedirs(os.path.join(DATUM_DIR, "bin"), exist_ok=True)
                if s["reconfigure"] and os.path.exists(os.path.join(build_dir, "CMakeCache.txt")):
                    os.remove(os.path.join(build_dir, "CMakeCache.txt"))
            except OSError as e:
                messagebox.showerror("Cannot build", str(e))
                return
            commands = build_commands(s)
            env = build_environment(s)
            self.stop_requested = False
            self.start_time = time.time()
            self.build_button.configure(state=tk.DISABLED)
            self.stop_button.configure(state=tk.NORMAL)
            stamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            self.append("\n=== Datum build in %s (%s, %s) ===\n" % (build_dir, s["build_type"], stamp), "command")
            self.worker = threading.Thread(target=self._run_commands, args=(commands, env), daemon=True)
            self.worker.start()

        def _run_commands(self, commands, env):
            for description, cmd in commands:
                self.queue.put(("status", description + "\u2026"))
                self.queue.put(("text", "\n$ %s\n" % shell_text(cmd), "command"))
                try:
                    self.process = subprocess.Popen(cmd, cwd=DATUM_DIR, env=env, stdout=subprocess.PIPE,
                                                    stderr=subprocess.STDOUT, text=True, bufsize=1,
                                                    errors="replace", start_new_session=True)
                except OSError as e:
                    self.queue.put(("done", False, "cannot run %s: %s" % (cmd[0], e)))
                    return
                for line in self.process.stdout:
                    self.queue.put(("line", line))
                code = self.process.wait()
                self.process = None
                if self.stop_requested:
                    self.queue.put(("done", False, "stopped by the user"))
                    return
                if code != 0:
                    self.queue.put(("done", False, "%s failed (exit code %d)" % (description.lower(), code)))
                    return
            self.queue.put(("done", True, "build succeeded"))

        def stop_build(self):
            if self.process and self.process.poll() is None:
                self.stop_requested = True
                try:
                    os.killpg(self.process.pid, signal.SIGTERM)
                except (OSError, AttributeError):
                    self.process.terminate()
                self.status.set("Stopping\u2026")

        def _poll_queue(self):
            lines = []
            try:
                while True:
                    item = self.queue.get_nowait()
                    if item[0] == "line":
                        lines.append(item[1])
                        if len(lines) >= 500:
                            break
                        continue
                    self._flush(lines)
                    lines = []
                    if item[0] == "text":
                        self.append(item[1], item[2])
                    elif item[0] == "status":
                        self.status.set(item[1])
                    elif item[0] == "done":
                        self._finished(item[1], item[2])
            except queue.Empty:
                pass
            self._flush(lines)
            self.root.after(50, self._poll_queue)

        def _flush(self, lines):
            if not lines:
                return
            self.output.configure(state=tk.NORMAL)
            for line in lines:
                self.output.insert(tk.END, line, self.line_tag(line))
            self.output.configure(state=tk.DISABLED)
            if self.autoscroll.get():
                self.output.see(tk.END)

        def _finished(self, ok, message):
            elapsed = time.time() - (self.start_time or time.time())
            text = "%s (%dm%02ds)" % (message[0].upper() + message[1:], elapsed // 60, elapsed % 60)
            self.append("\n=== %s ===\n" % text, "success" if ok else "failure")
            self.status.set(text)
            self.build_button.configure(state=tk.NORMAL)
            self.stop_button.configure(state=tk.DISABLED)
            self.reconfigure.set(False)
            self._refresh_build_dirs()
            self._on_build_dir_changed()

        def _on_close(self):
            if self.worker and self.worker.is_alive():
                if not messagebox.askyesno("Quit", "A build is running. Stop it and quit?"):
                    return
                self.stop_build()
            self.current_settings()
            save_settings({k: v for k, v in self.settings.items() if k != "reconfigure"})
            self.root.destroy()

    root = tk.Tk()
    BuildDatumApp(root)
    root.mainloop()


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--fix-autotools":
        for directory in fix_autotools_times(sys.argv[2]):
            print("Autotools file times set in order: %s" % directory)
        return 0
    if "--print-commands" in sys.argv:
        s = load_settings()
        for description, cmd in build_commands(s):
            print("# " + description)
            print(shell_text(cmd))
        return 0
    if "-h" in sys.argv or "--help" in sys.argv:
        print(__doc__)
        return 0
    try:
        import tkinter  # noqa: F401
    except ImportError:
        print("BuildDatum.py needs tkinter (macOS with Homebrew Python: brew install python-tk; "
              "Debian/Ubuntu: apt install python3-tk).", file=sys.stderr)
        return 1
    run_gui()
    return 0


if __name__ == "__main__":
    sys.exit(main())
