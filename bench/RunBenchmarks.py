#!/usr/bin/env python3
"""Run the benchmarks of Datum and ROOT and make the tables of the paper.

    bench/RunBenchmarks.py [--sections fill,memory,file,fit,objects,pythia,footprint]
                           [--events 1000,11000] [--no-rebuild] [--tables-only]

Steps (each skipped with a message when what it needs is missing):
  1. machine and versions                    -> bench/results/machine.csv
  2. build DatumBench (and bin/Datum with PYTHIA 8, installed: CMake options DATUM_WITH_BENCHMARKS=ON and
     DATUM_WITH_PYTHIA8=ON in build/; --no-rebuild leaves the build as it is)
  3. build RootBench and PythiaBench with root-config and pythia8-config (in build/bench-root/)
  4. run DatumBench and RootBench            -> bench/results/datum.csv, root.csv
  5. PYTHIA with one ParticleSingleAnalyzer:  PYTHIA alone, Datum (generator only, generator + analyzer) and ROOT
     (generator + the same analysis written by hand), each for two numbers of events: the time per event is the
     difference of the times divided by the difference of the numbers of events, which removes initialization and
     writing                                 -> bench/results/pythia.csv
  6. footprint: libraries linked, their sizes, lines of code -> bench/results/footprint.csv
  7. tables: docs/paper/sections/11_benchmark_tables.tex (bench/MakeTables.py)

Run it on an otherwise idle computer, on power (not on battery).
"""
import argparse
import csv
import datetime
import glob
import os
import platform
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

BENCH = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(BENCH)
RESULTS = os.path.join(BENCH, "results")
BUILD = os.path.join(TOP, "build")
BUILD_ROOT = os.path.join(TOP, "build", "bench-root")
WORKFLOW_SOURCE = os.path.join(TOP, "projects", "Pythia", "pp_13.7TeV", "RunPythia.xml")


def say(text):
    print(f"[bench] {text}", flush=True)


def run(command, cwd=None, env=None, capture=False, check=True):
    say("$ " + (command if isinstance(command, str) else " ".join(shlex.quote(c) for c in command)))
    r = subprocess.run(command, cwd=cwd, env=env, shell=isinstance(command, str), text=True,
                       stdout=subprocess.PIPE if capture else None)
    if check and r.returncode != 0:
        raise RuntimeError(f"command failed ({r.returncode})")
    return r.stdout if capture else r.returncode


def output(command):
    try:
        return subprocess.run(command, shell=True, text=True, capture_output=True).stdout.strip()
    except OSError:
        return ""


def have(tool):
    return shutil.which(tool) is not None


def write_csv(name, rows):
    os.makedirs(RESULTS, exist_ok=True)
    with open(os.path.join(RESULTS, name), "w", newline="") as f:
        w = csv.writer(f)
        for row in rows:
            w.writerow(row)
    say(f"written bench/results/{name}")


# ---------------------------------------------------------------------------------------------------------------------
def machine():
    rows = [("machine", "", "date", "", "value", datetime.datetime.now().isoformat(timespec="minutes"), "")]
    cpu = output("sysctl -n machdep.cpu.brand_string") or platform.processor()
    rows.append(("machine", "", "cpu", "", "value", cpu, ""))
    rows.append(("machine", "", "cores", "", "value", output("sysctl -n hw.ncpu") or str(os.cpu_count()), ""))
    memory = output("sysctl -n hw.memsize")
    if memory:
        rows.append(("machine", "", "memory", "", "value", f"{int(memory)/2**30:.0f} GB", ""))
    rows.append(("machine", "", "os", "", "value", output("sw_vers -productVersion") or platform.platform(), ""))
    rows.append(("machine", "", "compiler", "", "value", output("c++ --version").splitlines()[0] if have("c++") else "", ""))
    rows.append(("machine", "ROOT", "version", "", "value", output("root-config --version") if have("root-config") else "not found", ""))
    rows.append(("machine", "PYTHIA", "version", "", "value", pythia_version(), ""))
    rows.append(("machine", "Datum", "commit", "", "value", output(f"git -C {shlex.quote(TOP)} describe --always --dirty"), ""))
    write_csv("machine.csv", rows)


def pythia_version():
    if not have("pythia8-config"):
        return "not found"
    prefix = output("pythia8-config --prefix")
    for header in glob.glob(os.path.join(prefix, "include", "Pythia8", "Pythia.h")):
        with open(header) as f:
            for line in f:
                if "PYTHIA_VERSION " in line and "#define" in line:
                    return line.split()[-1]
    return output("pythia8-config --version") or prefix


# ---------------------------------------------------------------------------------------------------------------------
def build_datum(rebuild, with_pythia):
    if not os.path.isdir(BUILD):
        raise RuntimeError("no build/ directory: build Datum first (BuildDatum.py)")
    if rebuild:
        options = ["-DDATUM_WITH_BENCHMARKS=ON"]
        if with_pythia:
            options.append("-DDATUM_WITH_PYTHIA8=ON")
        env = datum_env()   # as BuildDatum.py: the locations of the external packages (PYTHIA8, ...)
        run(["cmake", "-S", os.path.join(TOP, "src"), "-B", BUILD, "-DCMAKE_BUILD_TYPE=Release"] + options, env=env)
        jobs = str(os.cpu_count() or 4)
        if with_pythia:
            run(["cmake", "--build", BUILD, "-j", jobs], env=env)
            run(["cmake", "--install", BUILD], env=env)
        else:
            run(["cmake", "--build", BUILD, "--target", "DatumBench", "-j", jobs], env=env)
    exe = os.path.join(BUILD, "bench", "DatumBench")
    if not os.path.exists(exe):
        raise RuntimeError("build/bench/DatumBench not built (run without --no-rebuild)")
    return exe


def build_root_programs():
    """RootBench (ROOT), PythiaBench (PYTHIA alone) and PythiaBenchRoot (PYTHIA + ROOT histograms)."""
    os.makedirs(BUILD_ROOT, exist_ok=True)
    built = {}
    flags = "-O3 -DNDEBUG -I" + shlex.quote(BENCH)
    if have("root-config"):
        root = output("root-config --cflags --libs")
        run(f"c++ {flags} {shlex.quote(os.path.join(BENCH, 'RootBench.cpp'))} {root} -lMinuit2 "
            f"-o {shlex.quote(os.path.join(BUILD_ROOT, 'RootBench'))}")
        built["RootBench"] = os.path.join(BUILD_ROOT, "RootBench")
    else:
        say("root-config not found: the ROOT benchmarks are skipped")
    if have("pythia8-config"):
        pythia = output("pythia8-config --cxxflags --libs")
        source = shlex.quote(os.path.join(BENCH, "PythiaBench.cpp"))
        run(f"c++ {flags} -std=c++17 {source} {pythia} -o {shlex.quote(os.path.join(BUILD_ROOT, 'PythiaBench'))}")
        built["PythiaBench"] = os.path.join(BUILD_ROOT, "PythiaBench")
        if have("root-config"):
            run(f"c++ {flags} -DWITH_ROOT {source} {output('root-config --cflags --libs')} {pythia} "
                f"-o {shlex.quote(os.path.join(BUILD_ROOT, 'PythiaBenchRoot'))}")
            built["PythiaBenchRoot"] = os.path.join(BUILD_ROOT, "PythiaBenchRoot")
    else:
        say("pythia8-config not found: the PYTHIA benchmarks are skipped")
    return built


def parse(text):
    return [row for row in csv.reader(text.splitlines()) if len(row) == 7]


def run_bench(exe, sections, name):
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, BENCH_TMP=tmp)
        text = run([exe] + sections, env=env, capture=True)
    write_csv(name, parse(text))


# ---------------------------------------------------------------------------------------------------------------------
def datum_env():
    """The environment of SetupDatum.sh (run in the top directory)."""
    text = subprocess.run(["bash", "-c", "source ./SetupDatum.sh > /dev/null 2>&1; env -0"], cwd=TOP,
                          capture_output=True).stdout.decode()
    env = dict(item.split("=", 1) for item in text.split("\0") if "=" in item)
    return env or dict(os.environ)


def timed(command, cwd=None, env=None, log=None):
    t0 = time.perf_counter()
    r = subprocess.run(command, cwd=cwd, env=env, stdout=log or subprocess.DEVNULL, stderr=subprocess.STDOUT)
    t = time.perf_counter() - t0
    if r.returncode != 0:
        raise RuntimeError(f"{command[0]} failed ({r.returncode})")
    return t


def bench_pythia(built, counts):
    rows = []
    work = os.path.join(BUILD_ROOT, "pythia")
    os.makedirs(work, exist_ok=True)
    run([sys.executable, os.path.join(BENCH, "MakeDatumWorkflows.py"), WORKFLOW_SOURCE, work] + [str(n) for n in counts])
    settings = os.path.join(work, "settings.cmnd")
    datum = os.path.join(TOP, "bin", "Datum")
    has_datum_pythia = os.path.exists(datum) and bool(glob.glob(os.path.join(TOP, "lib", "libPythia*")))
    env = datum_env()
    log = open(os.path.join(work, "runs.log"), "w")
    configurations = []
    if "PythiaBench" in built:
        configurations.append(("PYTHIA", "alone", lambda n: [built["PythiaBench"], settings, str(n)]))
    if has_datum_pythia:
        for kind in ("generator", "analyzer"):
            configurations.append(("Datum", kind, lambda n, k=kind: [datum, "Workflow", work + "/", f"{k}_{n}.xml", work + "/"]))
    else:
        say("bin/Datum without PYTHIA 8 (lib/libPythia*): the Datum part of the PYTHIA benchmark is skipped")
    if "PythiaBenchRoot" in built:
        configurations.append(("ROOT", "analyzer", lambda n: [built["PythiaBenchRoot"], settings, str(n), os.path.join(work, f"root_{n}.root")]))
    for package, kind, command in configurations:
        times = []
        for n in counts:
            t = timed(command(n), cwd=work, env=env, log=log)
            say(f"{package} {kind} {n} events: {t:.2f} s")
            rows.append(("pythia", package, kind, str(n), "wall_time", f"{t:.6g}", "s"))
            times.append(t)
        if len(counts) >= 2:
            per_event = (times[-1] - times[0])/(counts[-1] - counts[0])
            rows.append(("pythia", package, kind, "marginal", "time_per_event", f"{1e3*per_event:.6g}", "ms"))
        # the programs of reference also print their own loop times and multiplicities
        if package in ("PYTHIA", "ROOT"):
            text = run(command(counts[-1]), cwd=work, env=env, capture=True)
            rows += [tuple(r) for r in parse(text)]
    log.close()
    write_csv("pythia.csv", rows)


# ---------------------------------------------------------------------------------------------------------------------
def linked_libraries(exe):
    if not os.path.exists(exe):
        return []
    tool = "otool -L" if platform.system() == "Darwin" else "ldd"
    lines = output(f"{tool} {shlex.quote(exe)}").splitlines()[1:]
    return [line.split()[0] for line in lines if line.strip()]


def footprint(datum_exe, built):
    rows = []
    for package, exe in (("Datum", datum_exe), ("ROOT", built.get("RootBench", ""))):
        libs = linked_libraries(exe)
        system = [l for l in libs if l.startswith("/usr/lib") or l.startswith("/System")]
        own = [l for l in libs if l not in system]
        rows.append(("footprint", package, "bench_program", "", "linked_libraries", str(len(own)), ""))
        size = 0
        for l in own:
            path = l.replace("@rpath/", "")
            candidates = [path] + glob.glob(os.path.join(TOP, "lib", os.path.basename(path))) + \
                glob.glob(os.path.join(output("root-config --libdir") if have("root-config") else "", os.path.basename(path)))
            for c in candidates:
                if os.path.isfile(c):
                    size += os.path.getsize(os.path.realpath(c))
                    break
        rows.append(("footprint", package, "bench_program", "", "library_size", f"{size/1e6:.4g}", "MB"))
    # lines of code of the core of Datum (Base and Math)
    n = 0
    for folder in ("core/Base", "core/Math"):
        for path in glob.glob(os.path.join(TOP, "src", folder, "**", "*.[ch]pp"), recursive=True):
            if "/tests/" in path:
                continue
            with open(path, errors="ignore") as f:
                n += sum(1 for _ in f)
    rows.append(("footprint", "Datum", "core_Base_Math", "", "lines", str(n), ""))
    write_csv("footprint.csv", rows)


# ---------------------------------------------------------------------------------------------------------------------
def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--sections", default="fill,memory,file,fit,objects,pythia,footprint")
    p.add_argument("--events", default="1000,11000", help="two numbers of PYTHIA events")
    p.add_argument("--no-rebuild", action="store_true", help="use the existing build of Datum")
    p.add_argument("--tables-only", action="store_true", help="only make the tables from bench/results")
    a = p.parse_args()
    sections = a.sections.split(",")
    if not a.tables_only:
        machine()
        datum_exe = build_datum(not a.no_rebuild, "pythia" in sections)
        built = build_root_programs()
        bench_sections = [s for s in sections if s in ("fill", "memory", "file", "fit", "objects")]
        if bench_sections:
            run_bench(datum_exe, bench_sections, "datum.csv")
            if "RootBench" in built:
                run_bench(built["RootBench"], bench_sections, "root.csv")
        if "pythia" in sections:
            bench_pythia(built, [int(n) for n in a.events.split(",")])
        if "footprint" in sections:
            footprint(datum_exe, built)
    run([sys.executable, os.path.join(BENCH, "MakeTables.py"), RESULTS,
         os.path.join(TOP, "docs", "paper", "sections", "11_benchmark_tables.tex")])
    return 0


if __name__ == "__main__":
    sys.exit(main())
