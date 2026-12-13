# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""Tests of the sub-samples of RunDatum.py (RunDatumSubSamples.py): settings saved in the workflow file, seeds of the
sub-samples, stages run and combined in each mode, the files of a production (workflow files, combination, sbatch
script), the parallel runner and, when bin/Datum is built, a production run and combined for real.

Run from the Datum directory:  python3 -m pytest tests/python
"""

import io
import os
import queue
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from contextlib import redirect_stdout

DATUM_DIR = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, DATUM_DIR)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import RunDatum                                   # noqa: E402
import RunDatumFilters as F                       # noqa: E402
import RunDatumSubSamples as S                    # noqa: E402
from test_rundatum_stages import TEMPLATES, events_stage, library      # noqa: E402

#: bin/Datum used by the real run (DATUM_TEST_EXE, or that of this Datum directory).
DATUM_TEST_EXE = os.environ.get("DATUM_TEST_EXE") or RunDatum.DATUM_EXE


def workflow(n_events=100):
    """Event processing (generator and analyzers) and its derived histograms, with the files of their jobs."""
    lib = library()
    events = events_stage(lib)
    events[0].param("EVENT:REQUESTED:N").value = str(n_events)
    derived = F.derived_workflow(events, TEMPLATES, RunDatum.TaskConfig)
    stages = {RunDatum.EVENTS: events, RunDatum.DERIVED: derived, RunDatum.BF: []}
    jobs = {RunDatum.EVENTS: {"OUTPUT_FILE": "fill.cap", "INPUT_FILE": ""},
            RunDatum.DERIVED: {"OUTPUT_FILE": "fillDerived.cap", "INPUT_FILE": "fill.cap"}, RunDatum.BF: {}}
    return stages, lib, jobs


def parameters(path):
    """{key: value} of the parameters of the first TASK element of a Datum file."""
    def visit(element, prefix, out):
        for child in element:
            if child.tag == "GROUP":
                visit(child, prefix + child.get("name") + ":", out)
            elif child.tag == "PARAMETER":
                out[prefix + child.get("name")] = (child.text or "").strip()
        return out
    return visit(ET.parse(path).getroot().find("TASK"), "", {})


class TestSettings(unittest.TestCase):

    def test_saved_in_the_workflow(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        s.enabled, s.count, s.parallel, s.mode, s.stage, s.where = True, 25, 3, S.JACKKNIFE_STAGES, RunDatum.DERIVED, S.SLURM
        s.slurm.host, s.slurm.cap, s.slurm.directory = "me@grid.wayne.edu", "/wsu/CAP8.0", "/wsu/prod/run1"
        s.slurm.setup = "module load root\nmodule load pythia"
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_stages(path, stages, lib, TEMPLATES, jobs, [s.to_element()])
            r = S.read_settings(path)
            self.assertEqual((r.enabled, r.count, r.parallel, r.mode, r.stage, r.where),
                             (True, 25, 3, S.JACKKNIFE_STAGES, RunDatum.DERIVED, S.SLURM))
            self.assertEqual(vars(r.slurm), vars(s.slurm))
            # the workflow reads as before (bin/Datum and RunDatum ignore the element)
            loaded, lib2, jobs2, warnings = RunDatum.load_stages_with_filters(path, TEMPLATES)
            self.assertEqual([w for w in warnings if not w.startswith((RunDatum.SYNC_NOTE, RunDatum.CHAIN_NOTE))], [])     # (the later stages are set up)
            self.assertEqual(RunDatum.runnable(loaded)[:2], [RunDatum.EVENTS, RunDatum.DERIVED])
            # a file without the element: the defaults
            plain = os.path.join(d, "p.xml")
            RunDatum.write_stages(plain, stages, lib, TEMPLATES, jobs)
            self.assertFalse(S.read_settings(plain).enabled)

    def test_checks(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        self.assertEqual(S.check_settings(s, RunDatum, stages), [])
        s.count = 1
        self.assertTrue(any("2 sub-samples" in e for e in S.check_settings(s, RunDatum, stages)))
        s.count, s.prefix = 4, "a b"
        self.assertTrue(any("prefix" in e for e in S.check_settings(s, RunDatum, stages)))
        s.prefix, s.mode, s.stage = "sub_", S.JACKKNIFE_STAGES, RunDatum.EVENTS
        self.assertTrue(any("later stage" in e for e in S.check_settings(s, RunDatum, stages)))
        s.mode, s.stage, s.where = S.SUBSAMPLE, RunDatum.BF, S.SLURM
        errors = S.check_settings(s, RunDatum, stages)
        self.assertTrue(any("no task" in e for e in errors))
        self.assertEqual(len([e for e in errors if e.startswith("Slurm")]), 3)


class TestSeedsAndStages(unittest.TestCase):

    def test_seeds(self):
        stages, lib, jobs = workflow()
        events = stages[RunDatum.EVENTS]
        gen = next(t for t in RunDatum.all_tasks(events) if t.name == "Gen")
        gen.param("Random:SetSeed").value = "false"
        seed = int(gen.param("Random:Seed").value)
        copies, changed = S.seeded_tasks(events, 3)
        gen3 = next(t for t in RunDatum.all_tasks(copies) if t.name == "Gen")
        self.assertEqual(changed, ["Gen:Random:Seed"])
        self.assertEqual(int(gen3.param("Random:Seed").value), seed + 3)
        self.assertEqual(gen3.param("Random:SetSeed").value, "true")
        self.assertEqual(int(gen.param("Random:Seed").value), seed)          # the workflow is unchanged
        self.assertEqual(gen.param("Random:SetSeed").value, "false")
        self.assertEqual(S.seeded_value(str(S.MAX_SEED), 1), "1")          # within the range of Pythia
        self.assertEqual(S.seeded_value("0", 2), "3")

    def test_copies_without_widgets(self):
        """Parameters edited in the window of a task hold a Tk variable (widget_var), which cannot be copied."""
        import threading
        stages, lib, jobs = workflow()
        events = stages[RunDatum.EVENTS]
        for t in RunDatum.all_tasks(events):
            for p in t.params:
                p.widget_var = threading.Lock()                 # not copyable, as a tkinter variable
        copies, changed = S.seeded_tasks(events, 1)
        self.assertEqual(changed, ["Gen:Random:Seed"])
        self.assertFalse(any(hasattr(p, "widget_var") for t in RunDatum.all_tasks(copies) for p in t.params))
        self.assertTrue(all(hasattr(p, "widget_var") for t in RunDatum.all_tasks(events) for p in t.params))
        events[0].clone()

    def test_stages_of_the_modes(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        for mode, run, replica in ((S.SUBSAMPLE, [RunDatum.EVENTS, RunDatum.DERIVED], []),
                                   (S.JACKKNIFE, [RunDatum.EVENTS, RunDatum.DERIVED], []),
                                   (S.JACKKNIFE_STAGES, [RunDatum.EVENTS], [RunDatum.DERIVED])):
            s.mode = mode
            self.assertEqual(S.subsample_stages(s, RunDatum, stages), run)
            self.assertEqual(S.jackknife_stages(s, RunDatum, stages), replica)
        s.mode, s.stage = S.SUBSAMPLE, RunDatum.EVENTS
        self.assertEqual(S.subsample_stages(s, RunDatum, stages), [RunDatum.EVENTS])


class TestProduction(unittest.TestCase):

    def test_files(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        s.count, s.mode = 3, S.JACKKNIFE_STAGES
        with tempfile.TemporaryDirectory() as d:
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
            self.assertEqual([os.path.basename(f) for f in p.files], ["sub_000.xml", "sub_001.xml", "sub_002.xml"])
            self.assertEqual(p.stages, [RunDatum.EVENTS])
            self.assertEqual(p.seeds, ["Gen:Random:Seed"])
            self.assertEqual(p.outputs, ["fill.cap"])
            seeds = []
            for k, f in enumerate(p.files):
                tops = ET.parse(f).getroot().findall("TASK")
                self.assertEqual([t.get("stage") for t in tops], [RunDatum.EVENTS])       # event processing only
                keys = parameters(f)
                self.assertEqual(keys["JOB:SEED"], str(s.seed + k))
                self.assertEqual(keys["JOB:OUTPUT_FILE"], "fill.cap")
                seeds.append(next(e.text for e in ET.parse(f).iter("PARAMETER") if e.get("name") == "Seed"))
            self.assertEqual(len(set(seeds)), 3)
            c = parameters(p.combine)
            self.assertEqual(c["MODE"], "JACKKNIFE")
            self.assertEqual(c["JACKKNIFE:STAGES"], "DerivedHistos")
            self.assertEqual(c["JACKKNIFE:WORKFLOW"], p.base)
            self.assertEqual(c["HISTOGRAM:IMPORT:FILE_NAME"], "fill.cap")
            self.assertEqual(c["HISTOGRAM:EXPORT:FILE_NAME"], "fillDerived_Jackknife.datum")
            self.assertEqual(c["SUBSAMPLE:PATTERN"], "sub_*")
            self.assertEqual(c["JOB:OUTPUT_FILE"], "NONE")
            self.assertEqual(sorted(t.get("stage") for t in ET.parse(p.base).getroot().findall("TASK")),
                             sorted([RunDatum.EVENTS, RunDatum.DERIVED]))
            cmd = S.subsample_commands(p, s, RunDatum, 1)
            self.assertEqual(len(cmd), 1)
            self.assertEqual(cmd[0][1][1:4], ["Workflow", d + "/", "sub_001.xml"])
            self.assertEqual(cmd[0][2], os.path.join(d, "sub_001"))
            self.assertEqual(S.combine_command(p, RunDatum)[1][1:4], [S.COMBINE_TASK, d + "/", S.COMBINE_FILE])
            self.assertEqual(p.sbatch, "")

            # sub-sample average of the derived histograms: both stages run by each sub-sample
            s.mode = S.SUBSAMPLE
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
            self.assertEqual(p.stages, [RunDatum.EVENTS, RunDatum.DERIVED])
            self.assertEqual([c[1][1] for c in S.subsample_commands(p, s, RunDatum, 0)], ["Workflow", "DerivedHistos"])
            c = parameters(p.combine)
            self.assertEqual((c["MODE"], c["JACKKNIFE:STAGES"], c["HISTOGRAM:IMPORT:FILE_NAME"],
                              c["HISTOGRAM:EXPORT:FILE_NAME"]),
                             ("SUBSAMPLE", "NONE", "fillDerived.cap", "fillDerived_SubSample.datum"))

    def test_pthat_bins(self):
        """pT-hat bins: one job per sub-sample and bin (<prefix>sss_pthat<kk>), each with the edges of its bin in the
        PYTHIA generator, a seed of its own, the raw histograms (JOB:NORMALIZE false) and event processing only; the
        combination is told the number of bins and the normalization; the checks of the generator and of the stages."""
        if "Datum::PythiaEventGenerator" not in TEMPLATES:
            self.skipTest("Pythia not built (no template)")
        stages, lib, jobs = workflow()
        def generators(tasks):
            for t in tasks:
                yield from ([t] if t.cls == "Datum::BasicEventGen" else [])
                yield from generators(t.children)
        gen = next(generators(stages[RunDatum.EVENTS]))
        pythia = TEMPLATES["Datum::PythiaEventGenerator"].clone()
        pythia.name = "Pythia"
        pythia.filters = dict(getattr(gen, "filters", {}) or {})
        parent = next(t for t in S._tasks_of(stages[RunDatum.EVENTS]) if gen in t.children)
        parent.children[parent.children.index(gen)] = pythia
        s = S.SubSampleSettings()
        s.count, s.mode, s.ptHatEdges, s.normalization = 2, S.JACKKNIFE_STAGES, "5 20 100", S.COVERED
        self.assertEqual((s.pthat(), s.nbins(), s.njobs(), S.job_of(s, 3)), (True, 2, 4, (1, 1)))
        errors = S.check_settings(s, RunDatum, stages)
        self.assertTrue(any("no hard process" in e for e in errors), errors)
        pythia.param("Option0").value = "HardQCD:all = on"
        self.assertEqual(S.check_settings(s, RunDatum, stages), [])
        with tempfile.TemporaryDirectory() as d:
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
            self.assertEqual([os.path.basename(f) for f in p.files],
                             ["sub_000_pthat00.xml", "sub_000_pthat01.xml", "sub_001_pthat00.xml", "sub_001_pthat01.xml"])
            self.assertEqual(p.stages, [RunDatum.EVENTS])
            edges, seeds = [], []
            for f in p.files:
                keys = parameters(f)
                self.assertEqual(keys["JOB:NORMALIZE"], "false")
                seeds.append(keys["JOB:SEED"])
                values = {e.get("name"): e.text for e in ET.parse(f).iter("PARAMETER")}
                edges.append((float(values["PTHAT_MIN"]), float(values["PTHAT_MAX"])))
            self.assertEqual(edges, [(5, 20), (20, 100), (5, 20), (20, 100)])
            self.assertEqual(len(set(seeds)), 4)
            c = parameters(p.combine)
            self.assertEqual((c["PTHAT:BINS"], c["PTHAT:NORMALIZATION"], c["SUBSAMPLE:PATTERN"]), ("2", "COVERED", "sub_*"))
            self.assertEqual(S.subsample_commands(p, s, RunDatum, 3)[0][2], os.path.join(d, "sub_001_pthat01"))
            s.where = S.SLURM
            s.slurm.host, s.slurm.cap, s.slurm.directory = "me@grid", "/wsu/CAP8.0", "/wsu/prod"
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
            with open(p.sbatch) as f:
                text = f.read()
            self.assertIn("#SBATCH --array=0-3", text)
            self.assertIn("K=$(printf '%03d_pthat%02d' $((SLURM_ARRAY_TASK_ID / 2)) $((SLURM_ARRAY_TASK_ID % 2)))", text)
        s.where = S.LOCAL
        element = s.to_element()
        back = S.SubSampleSettings.from_element(element)
        self.assertEqual((back.ptHatEdges, back.normalization), ("5 20 100", S.COVERED))
        s.mode = S.SUBSAMPLE                                     # the derived stage: on the combined bins only
        self.assertTrue(any("Jackknife through stages" in e for e in S.check_settings(s, RunDatum, stages)))
        s.mode, s.ptHatEdges = S.JACKKNIFE_STAGES, "20 5"
        self.assertTrue(any("increasing" in e for e in S.check_settings(s, RunDatum, stages)))
        pythia.param("Option1").value = "SoftQCD:inelastic = on"
        s.ptHatEdges = "5 20"
        self.assertTrue(any("SoftQCD" in e for e in S.check_settings(s, RunDatum, stages)))

    def test_combine_only(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        with tempfile.TemporaryDirectory() as d:
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs, subsample_files=False)
            self.assertEqual(sorted(os.listdir(d)), sorted([S.BASE_FILE, S.COMBINE_FILE]))
            self.assertEqual(p.files, [])

    def test_slurm(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        s.count, s.where = 20, S.SLURM
        s.slurm.host, s.slurm.cap, s.slurm.directory = "me@grid", "/wsu/CAP8.0", "/wsu/prod/run1"
        s.slurm.partition, s.slurm.setup = "primary", "module load root\nmodule load pythia"
        with tempfile.TemporaryDirectory() as d:
            p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
            with open(p.sbatch) as f:
                text = f.read()
            for line in ("#SBATCH --array=0-19", "#SBATCH --partition=primary", "#SBATCH --time=04:00:00",
                         "#SBATCH --mem=4G", "#SBATCH --output=/wsu/prod/run1/logs/sub_%03a.log",
                         "module load root", "module load pythia", "export DATUM_ROOT_PATH=/wsu/CAP8.0",
                         "DATUM=$DATUM_ROOT_PATH/bin/Datum", '[ -x "$DATUM" ] || DATUM=$DATUM_ROOT_PATH/bin/CAP',
                         "$DATUM Workflow $WORK/ sub_$K.xml $OUT/", "$DATUM DerivedHistos $WORK/ sub_$K.xml $OUT/"):
                self.assertIn(line, text)
            self.assertNotIn("#SBATCH --account", text)
            submit = S.submit_commands(p, s)
            self.assertEqual(submit[0][1], ["ssh", "-o", "BatchMode=yes", "me@grid", "mkdir -p /wsu/prod/run1/logs"])
            self.assertEqual(submit[1][1][-1], "me@grid:/wsu/prod/run1/")
            self.assertIn("sbatch submit.sbatch", submit[2][1][-1])
            self.assertIn("squeue", S.status_commands(p, s)[0][1][-1])
            self.assertIn("/wsu/prod/run1/sub_*/fillDerived.cap", S.status_commands(p, s)[0][1][-1])
            fetch = S.fetch_commands(p, s)[0][1]
            self.assertEqual(fetch[-2:], ["me@grid:/wsu/prod/run1/", d + "/"])

    def test_command_line(self):
        stages, lib, jobs = workflow()
        s = S.SubSampleSettings()
        s.count = 2
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_stages(path, stages, lib, TEMPLATES, jobs, [s.to_element()])
            out = io.StringIO()
            with redirect_stdout(out):
                code = RunDatum.main(["--subsamples", path, os.path.join(d, "prod")])
            self.assertEqual(code, 0)
            text = out.getvalue()
            self.assertIn("2 sub-samples", text)
            self.assertIn("sub_001.xml", text)
            self.assertIn("Then combine with:", text)
            production = RunDatum.production_directory(os.path.join(d, "prod"), jobs)
            self.assertEqual(os.path.dirname(production), os.path.join(d, "prod"))
            self.assertTrue(os.path.exists(os.path.join(production, "sub_001.xml")))


class TestProductionDirectory(unittest.TestCase):
    """Sub-samples go to <output dir>/<output file without extension>."""

    def test_named_after_output_file(self):
        E, D = RunDatum.EVENTS, RunDatum.DERIVED
        self.assertEqual(RunDatum.production_directory("/out", {E: {}, D: {}}),
                         os.path.join("/out", RunDatum.WRAPPER_NAME))
        jobs = {E: {"OUTPUT_FILE": "PythiaJets.cap"}, D: {"OUTPUT_FILE": "PythiaJetsDerived.cap"}}
        self.assertEqual(RunDatum.production_directory("/out", jobs), os.path.join("/out", "PythiaJets"))
        jobs[E] = {"OUTPUT_FILE": "sub/Run.root"}
        self.assertEqual(RunDatum.production_directory("/out", jobs), os.path.join("/out", "Run"))
        jobs[E] = {"OUTPUT_FILE": " "}        # event processing without output file: that of the next stage
        self.assertEqual(RunDatum.production_directory("/out", jobs), os.path.join("/out", "PythiaJetsDerived"))

    def test_input_path_written(self):
        stages, lib, jobs = workflow()
        jobs[RunDatum.DERIVED]["INPUT_PATH"] = "/data/fill"
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_stages(path, stages, lib, TEMPLATES, jobs)
            self.assertIn('name="INPUT_PATH"', open(path).read())
            _, _, read, _ = RunDatum.load_stages_with_filters(path, TEMPLATES)
            self.assertEqual(read[RunDatum.DERIVED]["INPUT_PATH"], "/data/fill")
            self.assertEqual(read[RunDatum.EVENTS].get("INPUT_PATH", ""), "")


class TestPtHatModels(unittest.TestCase):
    """pT-hat bins only with a generator producing events in pT-hat bins (template attribute ptHatBinning)."""

    def test_template_attribute(self):
        with tempfile.TemporaryDirectory() as d:
            for cls, attribute in (("HerwigEventGenerator", ' ptHatBinning="true"'), ("BasicEventGen", ""),
                                   ("PythiaEventGenerator", "")):      # Pythia: a template before the attribute
                with open(os.path.join(d, cls + ".xml"), "w") as f:
                    f.write('<Datum type="template"><TASK name="%s" class="Datum::%s"%s/></Datum>' % (cls, cls, attribute))
            t = RunDatum.load_templates(d)
        self.assertEqual([t["Datum::" + c].pthat_binning for c in ("HerwigEventGenerator", "BasicEventGen",
                                                                   "PythiaEventGenerator")], [True, False, True])
        self.assertTrue(t["Datum::HerwigEventGenerator"].clone().pthat_binning)

    def test_herwig(self):
        """A Herwig generator in pT-hat bins: its keys set per job; minimum bias refused."""
        stages, lib, jobs = workflow()
        gen = next(t for t in S._tasks_of(stages[RunDatum.EVENTS]) if t.cls == "Datum::BasicEventGen")
        s = S.SubSampleSettings()
        s.count, s.mode, s.ptHatEdges = 2, S.JACKKNIFE_STAGES, "10 20 40"
        self.assertTrue(any("no generator producing events in pT-hat bins" in e
                            for e in S.check_settings(s, RunDatum, stages)))
        P = type(gen.params[0])
        herwig = RunDatum.TaskConfig("Herwig", "Datum::HerwigEventGenerator", pthat_binning=True,
                                     params=[P("InputFile", "string", "none"), P("RunFile", "string", "LHC.run"),
                                             P("PTHAT_MIN", "double", "-1"), P("PTHAT_MAX", "double", "-1")])
        herwig.filters = dict(getattr(gen, "filters", {}) or {})
        parent = next(t for t in S._tasks_of(stages[RunDatum.EVENTS]) if gen in t.children)
        parent.children[parent.children.index(gen)] = herwig
        self.assertEqual(S.check_settings(s, RunDatum, stages), [])
        with tempfile.TemporaryDirectory() as d:
            mb = os.path.join(d, "MB.in")
            with open(mb, "w") as f:
                f.write("insert /Herwig/MatrixElements/SubProcess:MatrixElements[0] MEMinBias\nsaverun MB EventGenerator\n")
            herwig.param("InputFile").value = mb
            self.assertTrue(any("MEMinBias" in e for e in S.check_settings(s, RunDatum, stages)))
            herwig.param("InputFile").value = "none"
            S.pthat_tasks(stages[RunDatum.EVENTS], s, 1)
            self.assertEqual((float(herwig.param("PTHAT_MIN").value), float(herwig.param("PTHAT_MAX").value)), (20, 40))


class TestBar(unittest.TestCase):
    """The sub-sample bar: three lines (where; sub-samples and pT-hat; Slurm)."""

    def test_three_lines(self):
        try:
            import tkinter as tk
            root = tk.Tk()
        except Exception as e:
            self.skipTest("no display: %s" % e)
        root.withdraw()

        class App:
            changes = 0
            def subsamples_changed(self, dirty=True):
                App.changes += 1
            def present_stages(self):
                return [RunDatum.EVENTS]
            combine_subsamples = run_subsamples = lambda self: None
            def slurm_action(self, kind):
                pass
        s = S.SubSampleSettings()
        bar = S.make_bar(root, App(), s, RunDatum, lambda *a: None)
        self.assertEqual(len(bar.winfo_children()), 3)
        self.assertEqual(str(bar.submit.cget("state")), "disabled")
        bar.vars["where"].set("Slurm")
        s.slurm.host = "me@login"
        s.slurm.directory = "/scratch/me"
        for child in bar.winfo_children()[0].winfo_children():
            if isinstance(child, tk.Widget) and child.winfo_class() == "TRadiobutton" and child.cget("text") == "Slurm":
                child.invoke()
        self.assertEqual(s.where, S.SLURM)
        self.assertEqual(str(bar.submit.cget("state")), "normal")
        self.assertEqual(bar.slurm_label.cget("text"), "me@login:/scratch/me")
        self.assertEqual(str(bar.pthat_entry.cget("state")), "normal")      # App without pthat_models: offered
        App.pthat_models = lambda self: []
        bar.update_stages()
        self.assertEqual(str(bar.pthat_entry.cget("state")), "disabled")    # no generator in pT-hat bins
        App.pthat_models = lambda self: ["Pythia"]
        bar.update_stages()
        self.assertEqual(str(bar.pthat_entry.cget("state")), "normal")
        bar.vars["pthat"].set("5 10 20")
        self.assertEqual(s.ptHatEdges, "5 10 20")
        root.destroy()


class TestUnusedGroups(unittest.TestCase):

    def test_dropped_on_load(self):
        """Keys of corrections in a calculator (written by older versions): dropped with one warning per task."""
        element = ET.fromstring(
            '<TASK name="SingleDerived" class="Datum::ParticleSingleDerivedCalculator">'
            '<GROUP name="PARTICLE_SMEARER"><PARAMETER name="USE" type="bool">false</PARAMETER>'
            '<GROUP name="IMPORT"><PARAMETER name="PATH" type="string">DEFAULT</PARAMETER></GROUP></GROUP>'
            '<GROUP name="EVENT_EFFICIENCY"><PARAMETER name="CREATE" type="bool">false</PARAMETER></GROUP>'
            '<GROUP name="EVENT_FILTER"><PARAMETER name="USE" type="bool">true</PARAMETER></GROUP>'
            '<PARAMETER name="Unknown" type="int">3</PARAMETER></TASK>')
        warnings = []
        t = RunDatum.task_from_element(element, TEMPLATES, warnings)
        self.assertFalse(any(p.key.startswith(("PARTICLE_SMEARER", "EVENT_EFFICIENCY")) for p in t.params))
        self.assertEqual(t.param("EVENT_FILTER:USE").value, "true")
        self.assertIsNotNone(t.param("Unknown"))                     # other keys: kept, with a warning
        self.assertEqual(len(warnings), 2)
        self.assertIn("parameter Unknown is not defined", warnings[0])
        self.assertIn("PARTICLE_SMEARER, EVENT_EFFICIENCY were dropped", warnings[1])


class TestSources(unittest.TestCase):

    def test_calculator_without_its_analyzer(self):
        """A calculator of derived histograms whose analyzer was removed from event processing: an error when both
        stages run (also before the sub-samples), none when the derived stage runs alone."""
        stages, lib, jobs = workflow()
        self.assertEqual(RunDatum.check_sources(stages), [])
        events = stages[RunDatum.EVENTS]
        iterator = events[0]
        iterator.children = [c for c in iterator.children if c.name != "Pair"]
        errors = RunDatum.check_sources(stages)
        self.assertEqual(len(errors), 1)
        self.assertIn("task PairDerived reads the histograms of Pair", errors[0])
        self.assertEqual(RunDatum.check_sources(stages, [RunDatum.DERIVED]), [])


class TestRunner(unittest.TestCase):

    def test_parallel_and_failures(self):
        q = queue.Queue()
        with tempfile.TemporaryDirectory() as d:
            sequences = [("a", [("one", ["sh", "-c", "echo a1"], d), ("two", ["sh", "-c", "echo a2"], d)]),
                         ("b", [("one", ["sh", "-c", "exit 3"], d), ("two", ["sh", "-c", "echo never"], d)]),
                         ("c", [("one", ["sh", "-c", "echo c1"], d)])]
            final = [("Final", ["sh", "-c", "echo final"], d)]
            ok, message = S.ParallelRunner(sequences, 2, dict(os.environ), q.put, final).run()
            lines = []
            while not q.empty():
                item = q.get()
                if item[0] == "line":
                    lines.append(item[1])
            self.assertFalse(ok)
            self.assertIn("1 sub-sample(s) failed: b", message)
            self.assertIn("[a] a2\n", lines)
            self.assertIn("[c] c1\n", lines)
            self.assertNotIn("[b] never\n", lines)
            self.assertNotIn("final\n", lines)                   # not combined after a failure
            ok, message = S.ParallelRunner(sequences[:1], 4, dict(os.environ), q.put, final).run()
            self.assertTrue(ok)


@unittest.skipUnless(os.path.exists(DATUM_TEST_EXE), "bin/Datum is not built")
class TestRealRun(unittest.TestCase):

    def test_run_and_combine(self):
        """Three sub-samples of a small workflow, run by bin/Datum and combined by the jackknife through stages."""
        stages, lib, jobs = workflow(100)
        s = S.SubSampleSettings()
        s.count, s.parallel, s.mode = 3, 3, S.JACKKNIFE_STAGES
        saved = RunDatum.DATUM_EXE
        RunDatum.DATUM_EXE = DATUM_TEST_EXE
        try:
            with tempfile.TemporaryDirectory() as d:
                p = S.write_production(d, s, RunDatum, stages, lib, TEMPLATES, jobs)
                sequences = [(S.directory_name(s, k), S.subsample_commands(p, s, RunDatum, k)) for k in range(s.count)]
                env = RunDatum.job_environment()
                env.setdefault("DATUM_DATABASE_PATH", os.path.join(DATUM_DIR, "DB") + "/")
                q = queue.Queue()
                ok, message = S.ParallelRunner(sequences, s.parallel, env, q.put, [S.combine_command(p, RunDatum)]).run()
                self.assertTrue(ok, message)
                outputs = [os.path.join(d, "sub_%03d" % k, "fill.cap") for k in range(3)]
                contents = set()
                for f in outputs:
                    with open(f, "rb") as h:
                        contents.add(h.read())
                self.assertEqual(len(contents), 3)                     # different seeds: different events
                self.assertTrue(os.path.getsize(os.path.join(d, "fillDerived_Jackknife.datum")) > 0)
                self.assertTrue(os.path.getsize(os.path.join(d, "fillDerived_Jackknife_biasCorrected.datum")) > 0)
        finally:
            RunDatum.DATUM_EXE = saved


if __name__ == "__main__":
    unittest.main()
