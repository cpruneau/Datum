#!/usr/bin/env python3
"""Tables of the benchmarks for the paper, from the CSV files of bench/results.

    MakeTables.py resultsDirectory output.tex

Writes LaTeX tables (booktabs) that docs/paper/sections/11_validation.tex reads with \\input. A value not measured
(missing file, package or line) is printed as "--", so the paper compiles before the benchmarks have run. The table
of the machine and versions is written as the macros \\BenchMachine, \\BenchCPU, ... used in the text.
"""
import csv
import glob
import os
import sys

DASH = "--"


def load(directory):
    data = {}
    for path in sorted(glob.glob(os.path.join(directory, "*.csv"))):
        with open(path, newline="") as f:
            for row in csv.reader(f):
                if len(row) != 7:
                    continue
                section, package, case, variant, metric, value, _unit = row
                data[(section, package, case, variant, metric)] = value
    return data


def number(data, *key):
    v = data.get(tuple(key))
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def fmt(v, digits=2):
    if v is None:
        return DASH
    a = abs(v)
    if a == 0:
        return "0"
    if a >= 1000:
        return f"{v:,.0f}".replace(",", "\\,")
    if a >= 100:
        return f"{v:.0f}"
    if a >= 10:
        return f"{v:.1f}" if digits > 1 else f"{v:.0f}"
    return f"{v:.{digits}f}"


def ratio(a, b):
    return None if a is None or b is None or b == 0 else a/b


def tex(text):
    return text.replace("_", "\\_").replace("%", "\\%").replace("#", "\\#").replace("&", "\\&")


def table(lines, caption, label, columns, header, rows, wide=False, note=None):
    env = "table*" if wide else "table"
    lines += [f"\\begin{{{env}}}[t]", "  \\centering", f"  \\caption{{{caption}}}", f"  \\label{{{label}}}", "  \\small",
              f"  \\begin{{tabular}}{{@{{}}{columns}@{{}}}}", "    \\toprule",
              "    " + " & ".join(header) + " \\\\", "    \\midrule"]
    for r in rows:
        lines.append("    \\midrule" if r == "midrule" else "    " + " & ".join(r) + " \\\\")
    lines += ["    \\bottomrule", "  \\end{tabular}"]
    if note:
        lines.append(f"  \\par\\smallskip\\parbox{{\\linewidth}}{{\\footnotesize {note}}}")
    lines += [f"\\end{{{env}}}", ""]


CASES = [("h1_100", "1D, 100"), ("h1_10000", "1D, $10^4$"), ("h2_100x100", "2D, $100^2$"),
         ("h3_50x50x50", "3D, $50^3$"), ("h4_20x36x20x36", "4D, 518\\,400")]


def fill_table(d, lines):
    rows = []
    for case, label in CASES:
        dF = number(d, "fill", "Datum", case, "float_unit", "time_per_fill")
        dD = number(d, "fill", "Datum", case, "double_unit", "time_per_fill")
        dW = number(d, "fill", "Datum", case, "double_weighted", "time_per_fill")
        rF = number(d, "fill", "ROOT", case, "float_unit", "time_per_fill")
        rD = number(d, "fill", "ROOT", case, "double_unit", "time_per_fill")
        rS = number(d, "fill", "ROOT", case, "double_unit_sumw2", "time_per_fill")
        rW = number(d, "fill", "ROOT", case, "double_weighted", "time_per_fill")
        rows.append([label, fmt(dF), fmt(dD), fmt(rF), fmt(rD), fmt(rS), fmt(dW), fmt(rW)])
    sp = number(d, "fill", "ROOT", "h4_20x36x20x36", "sparse_unit", "time_per_fill")
    spw = number(d, "fill", "ROOT", "h4_20x36x20x36", "sparse_weighted", "time_per_fill")
    rows.append(["4D, sparse", DASH, DASH, DASH, fmt(sp), DASH, DASH, fmt(spw)])
    header2 = ["Bins", "F", "D", "F", "D", "D+w2", "D", "D+w2"]
    table(lines,
          "Time to fill a histogram, in nanoseconds per entry (best of three runs of $10^7$ to $2\\times10^7$ entries, "
          "coordinates drawn before the timing from Gaussian distributions spanning the range, the same for both "
          "packages). Unit weights: \\Datum{} keeps the number of entries, the average and its uncertainty of every "
          "bin, in single (F) or double (D) precision; ROOT keeps the sum of weights (\\code{TH*F}, \\code{TH*D}), and "
          "the sum of squared weights only with \\code{Sumw2()} (+w2), which weighted entries need. Rank 4: "
          "\\code{THnF}/\\code{THnD} (dense) and \\code{THnSparseD} (sparse) in ROOT, \\code{Histogram} of rank 4 in "
          "\\Datum{}.",
          "tab:bench-fill", "lrrrrrrr",
          ["", "\\multicolumn{5}{c}{Unit weights}", "\\multicolumn{2}{c}{Weights $w\\in[0.5,1.5)$}"],
          [["", "\\multicolumn{2}{c}{\\Datum{}}", "\\multicolumn{3}{c}{ROOT}", "\\Datum{}", "ROOT"],
           header2, "midrule"] + rows, wide=True)


def memory_table(d, lines):
    rows = []

    def cell(package, case, variant):
        measured = number(d, "memory", package, case, variant, "bytes_per_bin")
        arrays = number(d, "memory", package, case, variant, "bytes_per_bin_arrays")
        return fmt(measured, 1) + ("" if arrays is None else f" ({fmt(arrays, 1)})")

    for case, label in (("h2_100x100", "2D, $100^2$ (400 histograms)"), ("h4_20x36x20x36", "4D, 518\\,400 bins (8 histograms)")):
        rows.append([label, cell("Datum", case, "float"), cell("Datum", case, "double"), cell("ROOT", case, "float"),
                     cell("ROOT", case, "double"), cell("ROOT", case, "double_sumw2")])
    sp = number(d, "memory", "ROOT", "h4_20x36x20x36", "sparse_2M_fills", "bytes_per_filled_bin")
    frac = number(d, "memory", "ROOT", "h4_20x36x20x36", "sparse_2M_fills", "filled_fraction")
    note = (f"\\code{{THnSparseD}} with $2\\times10^6$ entries: {fmt(sp, 1)} bytes per filled bin, "
            f"{fmt(None if frac is None else 100*frac, 1)}\\% of the bins filled.")
    table(lines,
          "Memory taken by histograms, in bytes per bin: the growth of the resident memory of the process when the "
          "histograms are created (each case in a new process), divided by their number of bins (in range); in "
          "parentheses, the size of the bin arrays alone (for ROOT, \\code{TH1} and \\code{TH2} only). \\Datum{} stores a 32-bit number of "
          "entries, an average and its uncertainty per bin (12 bytes in single precision, 20 in double); ROOT stores "
          "the sum of weights (4 or 8 bytes), plus the sum of squared weights with \\code{Sumw2()}, and the underflow "
          "and overflow bins of each axis.",
          "tab:bench-memory", "lrrrrr",
          ["Histograms", "\\Datum{} F", "\\Datum{} D", "ROOT F", "ROOT D", "ROOT D+w2"], rows, wide=True, note=note)


FILES = [("counts_2d", "100 2D, counts", "TH2D"), ("weighted_2d", "100 2D, weighted", "TH2D"),
         ("scaled_2d", "100 2D, scaled", "TH2D"), ("counts_4d", "4 4D, counts", "THnD"),
         ("scaled_4d", "4 4D, scaled", "THnD"), ("counts_4d", "4 4D, counts, sparse", "THnSparseD")]


def file_table(d, lines):
    rows = []
    for case, label, rootClass in FILES:
        datum = rootClass != "THnSparseD"
        g = lambda pkg, var, m: number(d, "file", pkg, case, var, m)
        rows.append([label,
                     fmt(g("Datum", "default", "bytes_per_bin")) if datum else DASH,
                     fmt(g("ROOT", rootClass, "bytes_per_bin")),
                     fmt(g("Datum", "default", "write_time")) if datum else DASH,
                     fmt(g("ROOT", rootClass, "write_time")),
                     fmt(g("Datum", "default", "read_time")) if datum else DASH,
                     fmt(g("ROOT", rootClass, "read_time")),
                     fmt(g("Datum", "default", "list_time")) if datum else DASH,
                     fmt(g("ROOT", rootClass, "list_time"))])
    table(lines,
          "Files of histograms: size in bytes per bin, and times (ms, best of three) to write the file, to read all "
          "its histograms, and to open it and list its objects. 2D: $100\\times100$ bins, $10^5$ entries each; 4D: "
          "518\\,400 bins, $2\\times10^6$ entries each. Counts: unit weights; scaled: divided by 3 after filling (as "
          "a normalization does). \\Datum{} files: default settings (counts stored as counts, records of 4~kB or more "
          "compressed with zlib when that saves 10\\%); ROOT files: default compression of the installed version, "
          "\\code{TH2D} and \\code{THnD} with \\code{Sumw2()} for weighted and scaled histograms.",
          "tab:bench-file", "lrrrrrrrr",
          ["Histograms", "\\multicolumn{2}{c}{Bytes/bin}", "\\multicolumn{2}{c}{Write}", "\\multicolumn{2}{c}{Read}",
           "\\multicolumn{2}{c}{List}"],
          [["", "\\Datum{}", "ROOT", "\\Datum{}", "ROOT", "\\Datum{}", "ROOT", "\\Datum{}", "ROOT"], "midrule"] + rows,
          wide=True)


FITS_1D = [("Datum", "chi2_LM", "\\Datum{} $\\chi^2$, L--M"),
           ("Datum", "poisson_LM", "\\Datum{} Poisson, L--M"),
           ("Datum", "chi2_DE+LM", "\\Datum{} $\\chi^2$, DE + L--M"),
           ("Datum", "bayes_MCMC_4x5000", "\\Datum{} Bayesian, MCMC"),
           ("ROOT", "chi2_Minuit2_Migrad", "ROOT $\\chi^2$, Minuit2"),
           ("ROOT", "chi2_Minuit_Migrad", "ROOT $\\chi^2$, Minuit"),
           ("ROOT", "chi2_Fumili2", "ROOT $\\chi^2$, Fumili2"),
           ("ROOT", "chi2_GSL_LM", "ROOT $\\chi^2$, GSL L--M"),
           ("ROOT", "poisson_Minuit2", "ROOT Poisson, Minuit2"),
           ("ROOT", "chi2_Minuit2_Minos", "ROOT $\\chi^2$, Minuit2 + Minos"),
           ("ROOT", "chi2_Minuit2_direct", "Minuit2 alone, $\\chi^2$")]
FITS_2D = [f for f in FITS_1D if f[1] in ("chi2_LM", "poisson_LM", "chi2_Minuit2_Migrad", "chi2_Minuit_Migrad",
                                          "chi2_GSL_LM", "poisson_Minuit2")]


def fit_table(d, lines, case, fits, truth, parameters, caption, label):
    rows = []
    for package, variant, name in fits:
        g = lambda m: number(d, "fit", package, case, variant, m)
        if g("available") == 0:
            continue
        chi2, ndf = g("chi2"), g("ndf")
        cells = [name, fmt(g("time_per_fit"), 2)]
        for k in parameters:
            v, e = g(f"p{k}"), g(f"e{k}")
            cells.append(DASH if v is None else f"${fmt(v, 3)}\\pm{fmt(e, 3)}$")
        per = None if "bayes" in variant or chi2 is None or not ndf else chi2/ndf
        cells.append(fmt(per, 3))
        rows.append(cells)
    header = ["Fit", "ms"] + [f"{n} ({t})" for n, t in truth] + ["$\\chi^2/\\nu$"]
    table(lines, caption, label, "l" + "r"*(len(header)-1), header, rows, wide=True)


def fits(d, lines):
    fit_table(d, lines, "gauss_linear_1d", FITS_1D,
              [("mean", "0.3"), ("width", "0.8"), ("$c_1$", "10")], [1, 2, 4],
              "Fits of a Gaussian peak on a linear background (5 parameters) to a histogram of 100 bins with Poisson "
              "fluctuations, from the same starting values: median time per fit (ms), three of the parameters "
              "(true values in parentheses) with their uncertainties, and $\\chi^2$ per degree of freedom. L--M: "
              "Levenberg--Marquardt; DE: differential evolution; Bayesian: MCMC, 4 chains of 5000 samples, posterior "
              "means and standard deviations. ROOT: \\code{TH1::Fit} with the minimizer named (Minos: option "
              "\\code{E}; Poisson: option \\code{L}); Minuit2 alone: Migrad through \\code{ROOT::Math::Minimizer}, without \\code{TH1::Fit}, on a $\\chi^2$ "
              "written by hand. "
              "Both packages compare the function at the bin centres and leave empty bins out of the $\\chi^2$; for "
              "the Poisson fits the last column is the likelihood ratio $-2\\ln\\lambda$ per degree of freedom (empty "
              "bins included) in \\Datum{} and the value given by \\code{TFitResult::Chi2()} in ROOT.",
              "tab:bench-fit1d")
    fit_table(d, lines, "gauss_2d", FITS_2D,
              [("$\\bar x$", "0.3"), ("$\\sigma_y$", "1.2"), ("$\\rho$", "0.5")], [1, 4, 5],
              "Fits of a correlated two-dimensional Gaussian (6 parameters) to a histogram of $40\\times40$ bins, as "
              "in Table~\\ref{tab:bench-fit1d}.", "tab:bench-fit2d")


def pythia_table(d, lines):
    alone = number(d, "pythia", "PYTHIA", "alone", "marginal", "time_per_event")
    gen = number(d, "pythia", "Datum", "generator", "marginal", "time_per_event")
    ana = number(d, "pythia", "Datum", "analyzer", "marginal", "time_per_event")
    root = number(d, "pythia", "ROOT", "analyzer", "marginal", "time_per_event")
    diff = lambda a, b: None if a is None or b is None else a - b
    rows = [["PYTHIA alone", fmt(alone, 3), DASH],
            ["\\Datum{}, generator", fmt(gen, 3), fmt(diff(gen, alone), 3)],
            ["\\Datum{}, generator + analyzer", fmt(ana, 3), fmt(diff(ana, alone), 3)],
            ["ROOT, PYTHIA + analysis", fmt(root, 3), fmt(diff(root, alone), 3)]]
    mult = [number(d, "pythia", "ROOT+PYTHIA", "single_analyzer", s, "mean_multiplicity") for s in ("PiP", "PiM")]
    note = ("Analysis alone, \\Datum{}: " + fmt(diff(ana, gen), 3) + " ms per event; ROOT: " + fmt(diff(root, alone), 3)
            + " ms. Mean numbers of $\\pi^+$ and $\\pi^-$ per event: " + fmt(mult[0], 2) + ", " + fmt(mult[1], 2) + ".")
    table(lines,
          "Time per event (ms) of PYTHIA~8 pp collisions at $\\sqrt{s} = 13.7$~TeV (inelastic, QCD colour "
          "reconnection, settings of \\code{projects/Pythia/pp\\_13.7TeV/RunPythia.xml}) and of one single-particle "
          "analysis: six particle filters ($\\pi^\\pm$, K$^\\pm$, p, $\\bar{\\rm p}$), and for each the $\\pT$ "
          "spectrum, the $\\pT$-weighted spectrum, the $(y,\\varphi)$ density and $\\pT$ sum ($480\\times72$ bins) and "
          "the multiplicity and energy distributions. The time per event is the difference of the run times of two "
          "numbers of events divided by the difference of the numbers, which removes initialization and the writing "
          "of the output. Same settings and seed in all runs. Extra: time over PYTHIA alone. Generator: \\code{PythiaEventGenerator} alone; analyzer: with \\code{ParticleSingleAnalyzer}; ROOT: PYTHIA and the same analysis written by hand with ROOT histograms.",
          "tab:bench-pythia", "lrr", ["Program", "ms/event", "extra"], rows, note=note)


def objects_table(d, lines):
    rows = [["Base class of all objects", f"\\code{{Object}}: {fmt(number(d,'objects','Datum','Object','','sizeof'),0)}",
             f"\\code{{TObject}}: {fmt(number(d,'objects','ROOT','TObject','','sizeof'),0)}, \\code{{TNamed}}: {fmt(number(d,'objects','ROOT','TNamed','','sizeof'),0)}"],
            ["Histogram object (1D)", f"\\code{{Histogram}}: {fmt(number(d,'objects','Datum','Histogram','','sizeof'),0)}",
             f"\\code{{TH1D}}: {fmt(number(d,'objects','ROOT','TH1D','','sizeof'),0)}"],
            ["Histogram object (2D, 3D)", "the same class",
             f"\\code{{TH2D}}: {fmt(number(d,'objects','ROOT','TH2D','','sizeof'),0)}, \\code{{TH3D}}: {fmt(number(d,'objects','ROOT','TH3D','','sizeof'),0)}"],
            ["100-bin histogram, in memory",
             fmt(number(d, "objects", "Datum", "Histogram_1d_100_bins", "float", "bytes_each"), 0),
             fmt(number(d, "objects", "ROOT", "TH1D_1d_100_bins", "double", "bytes_each"), 0)],
            ["Libraries linked",
             fmt(number(d, "footprint", "Datum", "bench_program", "", "linked_libraries"), 0) + " ("
             + fmt(number(d, "footprint", "Datum", "bench_program", "", "library_size"), 1) + " MB)",
             fmt(number(d, "footprint", "ROOT", "bench_program", "", "linked_libraries"), 0) + " ("
             + fmt(number(d, "footprint", "ROOT", "bench_program", "", "library_size"), 1) + " MB)"]]
    table(lines,
          "Sizes of the objects (\\code{sizeof}, bytes), memory taken by a histogram of 100 bins (object, name and "
          "arrays), and the libraries (not those of the system) the benchmark programs link to, with their total size.",
          "tab:bench-objects", "p{2.5cm}p{2.0cm}p{2.4cm}", ["", "\\Datum{}", "ROOT"], rows)


def machine_macros(d, lines):
    g = lambda pkg, case: d.get(("machine", pkg, case, "", "value")) or "(not measured)"
    for macro, pkg, case in (("BenchCPU", "", "cpu"), ("BenchCores", "", "cores"), ("BenchMemory", "", "memory"),
                             ("BenchOS", "", "os"), ("BenchCompiler", "", "compiler"), ("BenchROOT", "ROOT", "version"),
                             ("BenchPYTHIA", "PYTHIA", "version"), ("BenchDate", "", "date"), ("BenchCommit", "Datum", "commit")):
        lines.append(f"\\providecommand{{\\{macro}}}{{}}\\renewcommand{{\\{macro}}}{{{tex(g(pkg, case))}}}")
    lines.append("")


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    d = load(sys.argv[1])
    lines = ["% Tables of the benchmarks: written by bench/MakeTables.py from bench/results (do not edit by hand).", ""]
    machine_macros(d, lines)
    fill_table(d, lines)
    memory_table(d, lines)
    file_table(d, lines)
    fits(d, lines)
    pythia_table(d, lines)
    objects_table(d, lines)
    with open(sys.argv[2], "w") as f:
        f.write("\n".join(lines))
    print(f"Tables written in {sys.argv[2]} ({len(d)} measurements)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
