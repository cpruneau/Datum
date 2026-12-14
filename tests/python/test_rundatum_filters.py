# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""Tests of RunDatumFilters (filters of RunDatum.py workflows), with the templates of DB/Templates.

Run from the Datum directory:  python3 -m unittest discover -s tests/python
"""

import copy
import os
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

DATUM_DIR = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(DATUM_DIR, "scripts"))

import RunDatum                                   # noqa: E402
import RunDatumFilters as F                       # noqa: E402

TEMPLATES = RunDatum.load_templates(os.path.join(DATUM_DIR, "DB", "Templates"))
TEMPLATES.update(RunDatum.load_templates(os.path.join(DATUM_DIR, "tests", "python", "templates")))   # legacy designs


def task(cls, name=None):
    if "Datum::" + cls not in TEMPLATES:          # an optional module (Glauber, ...) not in the last build
        raise unittest.SkipTest("%s not built (no template)" % cls)
    t = TEMPLATES["Datum::" + cls].clone()
    if name:
        t.name = name
    return t


def values(t):
    return {p.key: p.value for p in t.params}


def library():
    lib = F.FilterLibrary.with_defaults()
    lib.add(F.FilterDef("EVENT_FILTER", "MB", "minimum bias", [F.Condition("MULT_0", F.RANGE, 0, 1e6)]))
    lib.add(F.FilterDef("EVENT_FILTER", "Central", "", [F.Condition("MULT_0", F.RANGE, 100, 1e6)]))
    lib.add(F.FilterDef("PARTICLE_FILTER", "PiP", "pi+", [F.Condition("PDG", F.VALUE, 211),
                                                         F.Condition("PT", F.RANGE, 0.2, 2.0),
                                                         F.Condition("ETA", F.DUAL_RANGE, -0.8, -0.1, 0.1, 0.8),
                                                         F.Condition("LIVE", F.FLAG, 1)]))
    lib.add(F.FilterDef("PARTICLE_FILTER", "PiM", "pi-", [F.Condition("PDG", F.VALUE, -211)]))
    lib.add(F.FilterDef("PARTICLE_FILTER", "Unused", "", [F.Condition("CHARGE", F.VALUE, 1)]))
    lib.add(F.FilterDef("PARTICLE_EFFICIENCY", "Eff", "", parameters={"pt_nbins": "50"}))   # parameters ignored
    F.set_maps_file(lib, "/data/maps/Maps.datum")
    return lib


def workflow():
    """EventIterator with a generator and two analyzers of the design with numbered lists of folders (single:
    LegacySingleAnalyzer, lists 1 and 2; pair: LegacyPairAnalyzer, lists 1 to 4 (test templates))."""
    it = task("EventIterator")
    gen = task("BasicEventGen")
    single = task("LegacySingleAnalyzer", "Single")
    pair = task("LegacyPairAnalyzer", "Pair")
    it.children = [gen, single, pair]
    for t in (it, gen, single, pair):
        F.default_event_settings(t, TEMPLATES)                      # the generator creates the events
    for t in (single, pair):
        F.default_histogram_settings(t, TEMPLATES)                  # histograms used, created, exported
        for l in (2, 4) if t is pair else (2,):
            t.param("HISTOGRAM_%d:USE" % l).value = "true"           # derived histograms used too
            t.param("HISTOGRAM_%d:CREATE" % l).value = "true"
    gen.filters = {"EVENT_FILTER": ["MB"], "PARTICLE_FILTER": ["PiP", "PiM"], "EVENT": ["Event"],
                   "PARTICLE_DB": ["ParticleDb"]}
    single.filters = {"EVENT_FILTER": ["MB", "Central"], "PARTICLE_FILTER": ["PiP", "PiM"],
                      "PARTICLE_EFFICIENCY": ["Eff"], "EVENT": ["Event"], "PARTICLE_DB": ["ParticleDb"]}
    pair.filters = {"EVENT_FILTER": ["MB"], "PARTICLE_FILTER": ["PiP", "PiM"], "EVENT": ["Event"],
                    "PARTICLE_DB": ["ParticleDb"]}
    it.filters = {"EVENT": ["Event"]}
    it.param("EVENT:USE").value = "true"                             # the iterator resets the events of the generator
    return [it]


class TestTemplates(unittest.TestCase):

    def test_kinds_and_layouts(self):
        self.assertIn("PARTICLE_FILTER", F.task_kinds(task("LegacySingleAnalyzer"), TEMPLATES))
        self.assertEqual(F.task_kinds(task("GlauberGenerator"), TEMPLATES), ["EVENT_FILTER", "EVENT"])
        self.assertEqual(F.histogram_layout(task("LegacySingleAnalyzer"), TEMPLATES), "single")
        self.assertEqual(F.histogram_layout(task("LegacyPairAnalyzer"), TEMPLATES), "pair")
        self.assertIsNone(F.histogram_layout(task("BasicEventGen"), TEMPLATES))
        self.assertIn("pt_nbins", F.binning_keys(task("LegacySingleAnalyzer"), TEMPLATES))
        self.assertTrue(F.is_glauber(task("GlauberGenerator")))


class TestKeys(unittest.TestCase):

    def setUp(self):
        self.tasks = workflow()
        F.apply_choices(self.tasks, library(), TEMPLATES, RunDatum.Param)
        self.gen, self.single, self.pair = self.tasks[0].children

    def creator(self):
        creator = F.creator_task(library(), TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        return creator, {t.cls: values(t) for t in creator.children}

    def test_creator(self):
        creator, subs = self.creator()
        self.assertEqual((creator.name, creator.cls), ("FilterCreator", "Datum::FilterCreator"))
        # one subtask per kind; the optional kinds (jet filters) only when the library has objects of the kind
        self.assertEqual([t.cls for t in creator.children],
                         [c for k, (_, c) in F.CREATORS.items() if k not in F.OPTIONAL_KINDS])
        e = subs["Datum::EventFilterCreator"]
        self.assertEqual(e["EVENT_FILTER:N"], "2")
        self.assertEqual((e["EVENT_FILTER_0:NAME"], e["EVENT_FILTER_0:OWNER"]), ("MB", "true"))
        self.assertEqual(e["EVENT_FILTER_0:TITLE"], "minimum bias")
        self.assertEqual(e["EVENT_FILTER_1:CONDITION_0:MINIMUM"], "100")
        p = subs["Datum::ParticleFilterCreator"]
        self.assertEqual(p["PARTICLE_FILTER:N"], "3")                 # Unused too
        self.assertEqual(p["PARTICLE_FILTER_2:NAME"], "Unused")
        self.assertEqual(subs["Datum::EventSmearerCreator"]["EVENT_SMEARER:N"], "0")
        self.assertEqual(subs["Datum::ParticleEfficiencyCreator"]["PARTICLE_EFFICIENCY:CREATE"], "false")

    def test_tasks_by_name(self):
        g, s = values(self.gen), values(self.single)
        self.assertEqual(g["EVENT_FILTER:N"], "1")
        self.assertEqual(g["EVENT_FILTER:USE"], "true")
        self.assertEqual((g["EVENT_FILTER_0:NAME"], g["EVENT_FILTER_0:OWNER"]), ("MB", "false"))
        self.assertEqual(g["EVENT_FILTER_0:TITLE"], "minimum bias")
        self.assertNotIn("EVENT_FILTER_0:CONDITION:N", g)
        self.assertEqual((s["EVENT_FILTER_1:NAME"], s["EVENT_FILTER_1:OWNER"]), ("Central", "false"))
        self.assertEqual(s["PARTICLE_EFFICIENCY_0:OWNER"], "false")
        self.assertNotIn("PARTICLE_EFFICIENCY_0:pt_nbins", s)
        self.assertEqual(s["EVENT_SMEARER:N"], "0")
        self.assertEqual(s["EVENT_SMEARER:USE"], "false")

    def test_conditions(self):
        _, subs = self.creator()
        g = subs["Datum::ParticleFilterCreator"]
        p = "PARTICLE_FILTER_0:CONDITION_"
        self.assertEqual(g["PARTICLE_FILTER_0:CONDITION:N"], "4")
        self.assertEqual((g[p + "0:TYPE"], g[p + "0:SUBTYPE"], g[p + "0:MINIMUM"]), ("INTEGER", "PDG", "211"))
        self.assertEqual((g[p + "1:TYPE"], g[p + "1:MINIMUM"], g[p + "1:MAXIMUM"]), ("DOUBLE_RANGE", "0.2", "2"))
        self.assertEqual((g[p + "2:TYPE"], g[p + "2:MINIMUM2"], g[p + "2:MAXIMUM2"]), ("DOUBLE_DUAL_RANGE", "0.1", "0.8"))
        self.assertNotIn(p + "1:MINIMUM2", g)
        self.assertEqual(g[p + "3:TYPE"], "Bool")
        self.assertEqual(subs["Datum::EventFilterCreator"]["EVENT_FILTER_0:CONDITION_0:MAXIMUM"], "1000000")

    def test_parameters(self):
        """The particle efficiencies and smearers are imported from the maps file: their names only, no parameters."""
        _, subs = self.creator()
        e = subs["Datum::ParticleEfficiencyCreator"]
        self.assertEqual((e["PARTICLE_EFFICIENCY_0:NAME"], e["PARTICLE_EFFICIENCY_0:OWNER"]), ("Eff", "true"))
        self.assertFalse(any(k.startswith("PARTICLE_EFFICIENCY_0:") and k.split(":", 1)[1] not in ("NAME", "TITLE", "OWNER")
                             for k in e))
        self.assertEqual((e["PARTICLE_EFFICIENCY:IMPORT"], e["PARTICLE_EFFICIENCY:CREATE"], e["PARTICLE_EFFICIENCY:EXPORT"]),
                         ("true", "false", "false"))
        self.assertEqual((e["PARTICLE_EFFICIENCY:IMPORT:PATH"], e["PARTICLE_EFFICIENCY:IMPORT:FILE_NAME"]),
                         ("/data/maps", "Maps.datum"))
        self.assertEqual(subs["Datum::ParticleSmearerCreator"]["PARTICLE_SMEARER:IMPORT"], "false")   # none: not opened

    def test_settings(self):
        lib = library()
        F.set_maps_file(lib, "/other/Eff.root")
        self.assertEqual(F.maps_file(lib), "/other/Eff.root")
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        e = values(creator.children[3])
        self.assertEqual((e["PARTICLE_EFFICIENCY:IMPORT"], e["PARTICLE_EFFICIENCY:IMPORT:FILE_NAME"]),
                         ("true", "Eff.root"))
        self.assertEqual(len([k for k in e if k == "PARTICLE_EFFICIENCY:IMPORT"]), 1)
        F.set_maps_file(lib, "")
        self.assertEqual(F.maps_file(lib), "")
        self.assertIn("read from a maps file", " ".join(F.check_library(lib)))

    def test_list_flags_off(self):
        """FilterCreator imports, creates and exports the objects: never the tasks (their model is unchanged)."""
        tasks = workflow()
        single = tasks[0].children[1]
        single.param("PARTICLE_EFFICIENCY:IMPORT").value = "true"
        copies = F.prepared_for_writing(tasks, library(), TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        self.assertEqual(values(copies[1].children[1])["PARTICLE_EFFICIENCY:IMPORT"], "false")
        self.assertEqual(single.param("PARTICLE_EFFICIENCY:IMPORT").value, "true")

    def test_events_and_databases(self):
        creator, subs = self.creator()
        self.assertEqual([t.name for t in creator.children][-2:], ["Events", "ParticleDbs"])
        db = subs["Datum::ParticleDbCreator"]
        self.assertEqual((db["PARTICLE_DB:N"], db["PARTICLE_DB_0:NAME"], db["PARTICLE_DB_0:OWNER"]),
                         ("1", "ParticleDb", "true"))
        self.assertEqual((db["PARTICLE_DB:IMPORT"], db["PARTICLE_DB:IMPORT:PATH"], db["PARTICLE_DB:IMPORT:FILE_NAME"]),
                         ("true", "ParticleData", "ParticleDb.xml"))
        self.assertEqual(subs["Datum::EventCreator"]["EVENT_0:NAME"], "Event")
        g = values(self.gen)
        self.assertEqual((g["EVENT:N"], g["EVENT_0:NAME"], g["EVENT_0:OWNER"]), ("1", "Event", "false"))
        self.assertEqual((g["PARTICLE_DB_0:NAME"], g["PARTICLE_DB_0:OWNER"]), ("ParticleDb", "false"))
        self.assertEqual(g["PARTICLE_DB:IMPORT"], "false")
        it = values(self.tasks[0])
        self.assertIn("EVENT:REQUESTED:N", it)                      # not a setting of the list of events
        self.assertFalse(F.LIST_SETTING_KEY.match("EVENT:REQUESTED:N"))
        self.assertTrue(F.LIST_SETTING_KEY.match("PARTICLE_DB:IMPORT:DECAYS_FILE"))

    def test_default_choices(self):
        lib = library()
        analyzer, glauber = task("LegacySingleAnalyzer"), task("GlauberGenerator")
        F.default_choices(analyzer, lib, TEMPLATES)
        F.default_choices(glauber, lib, TEMPLATES)
        self.assertEqual(analyzer.filters, {"EVENT": ["Event"], "PARTICLE_DB": ["ParticleDb"]})
        self.assertEqual(glauber.filters, {"EVENT": ["Event"]})
        empty = task("LegacySingleAnalyzer")
        F.default_choices(empty, F.FilterLibrary(), TEMPLATES)
        self.assertEqual(F.choices(empty), {})

    def test_database_file(self):
        """Particle databases are read from XML files: the former text files are replaced, and reported."""
        lib = library()
        lib.settings["PARTICLE_DB"]["IMPORT:FILE_NAME"] = "particles.data"
        self.assertIn("is not one", "\n".join(F.check_library(lib)))
        warnings = F.update_database_files(lib)
        self.assertEqual(lib.settings["PARTICLE_DB"]["IMPORT:FILE_NAME"], "ParticleDb.xml")
        self.assertEqual(len(warnings), 1)
        self.assertEqual(F.check_library(lib), [])
        self.assertEqual(F.update_database_files(lib), [])

    def test_owner_settings_migrate(self):
        """A workflow written before FilterCreator: the import of the particle database moves to FilterCreator."""
        gen = task("BasicEventGen")
        P = RunDatum.Param
        gen.params += [P("PARTICLE_DB_0:NAME", "string", "DefaultDb"), P("PARTICLE_DB_0:OWNER", "bool", "true")]
        gen.param("PARTICLE_DB:N").value = "1"
        gen.param("PARTICLE_DB:IMPORT:FILE_NAME").value = "pdg.xml"
        lib, _ = F.extract_choices([gen], TEMPLATES)
        self.assertEqual(lib.names("PARTICLE_DB"), ["DefaultDb"])
        self.assertEqual(lib.settings["PARTICLE_DB"]["IMPORT:FILE_NAME"], "pdg.xml")

    def test_glauber(self):
        lib = library()
        lib.add(F.FilterDef("EVENT_FILTER", "B", "", [F.Condition("IMPACT", F.RANGE, 0, 5)]))
        gen, ana = task("GlauberGenerator"), task("GlauberAnalyzer")
        gen.filters = {"EVENT_FILTER": ["B"]}
        ana.filters = {"EVENT_FILTER": ["B"]}
        gen.filters["EVENT"] = ["Event"]
        ana.filters["EVENT"] = ["Event"]
        F.apply_choices([gen, ana], lib, TEMPLATES, RunDatum.Param)
        self.assertEqual(values(gen)["EVENT_FILTER_0:OWNER"], "true")       # store of the Glauber tasks
        self.assertEqual(values(gen)["EVENT_0:OWNER"], "true")
        self.assertEqual(values(ana)["EVENT_0:OWNER"], "false")
        self.assertEqual(values(gen)["EVENT_FILTER_0:CONDITION_0:SUBTYPE"], "IMPACT")
        self.assertEqual(values(ana)["EVENT_FILTER_0:OWNER"], "false")
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        self.assertEqual(values(creator.children[0])["EVENT_FILTER:N"], "2")  # MB, Central: not B

    def test_single_folders(self):
        s = values(self.single)
        self.assertEqual((s["HISTOGRAM_1:N"], s["HISTOGRAM_2:N"]), ("4", "4"))
        self.assertNotIn("HISTOGRAM_3:N", s)
        # index e*nP + p
        self.assertEqual(s["HISTOGRAM_1_0:NAME"], "Single_MB_PiP")
        self.assertEqual(s["HISTOGRAM_1_1:NAME"], "Single_MB_PiM")
        self.assertEqual(s["HISTOGRAM_1_2:NAME"], "Single_Central_PiP")
        self.assertEqual(s["HISTOGRAM_2_3:NAME"], "Single_Central_PiM_D")
        self.assertNotIn("HISTOGRAM_2_3:BASE_NAME", s)                    # short names: the folders tell them apart
        self.assertEqual(s["HISTOGRAM_1_0:OWNER"], "true")
        self.assertNotIn("HISTOGRAM_1_0:pt_nbins", s)

    def test_pair_folders(self):
        p = values(self.pair)
        self.assertEqual([p["HISTOGRAM_%d:N" % l] for l in (1, 2, 3, 4)], ["4", "4", "2", "2"])
        # index e*nP*nP + p1*nP + p2
        self.assertEqual([p["HISTOGRAM_1_%d:NAME" % k] for k in range(4)],
                         ["Pair_MB_PiP_PiP", "Pair_MB_PiP_PiM", "Pair_MB_PiM_PiP", "Pair_MB_PiM_PiM"])
        self.assertEqual(p["HISTOGRAM_2_1:NAME"], "Pair_MB_PiP_PiM_D")
        self.assertEqual(p["HISTOGRAM_3_1:NAME"], "Pair_MB_PiM")
        self.assertEqual(p["HISTOGRAM_4_0:NAME"], "Pair_MB_PiP_D")

    def test_reapply_replaces_keys(self):
        F.apply_choices(self.tasks, library(), TEMPLATES, RunDatum.Param)
        keys = [p.key for p in self.single.params]
        self.assertEqual(len(keys), len(set(keys)))

    def test_lists_used(self):
        """Folders only for the lists used: one per combination of filters (n*m), none for the others."""
        tasks = workflow()
        single = tasks[0].children[1]
        single.param("HISTOGRAM_2:USE").value = "false"
        F.apply_choices(tasks, library(), TEMPLATES, RunDatum.Param)
        s = values(single)
        self.assertEqual((s["HISTOGRAM_1:N"], s["HISTOGRAM_2:N"]), ("4", "0"))       # 2 event x 2 particle filters
        self.assertNotIn("HISTOGRAM_2_0:NAME", s)

    def test_default_histogram_settings(self):
        pair = task("LegacyPairAnalyzer", "Pair")
        F.default_histogram_settings(pair, TEMPLATES)
        v = values(pair)
        self.assertEqual([v["HISTOGRAM_%d:USE" % l] for l in (1, 2, 3, 4)], ["true", "false", "true", "false"])
        self.assertEqual((v["HISTOGRAM_1:CREATE"], v["HISTOGRAM_1:IMPORT"]), ("true", "false"))
        self.assertFalse(any(k.startswith("HISTOGRAM_1:EXPORT") or k.startswith("HISTOGRAM_1:IMPORT:") for k in v))
        self.assertEqual(F.list_label(pair, TEMPLATES, 4), "Derived single histograms")

    def test_histogram_modes(self):
        a = task("LegacySingleAnalyzer", "PSA")
        F.set_histogram_mode(a, TEMPLATES, F.FILL)
        self.assertEqual(F.histogram_mode(a, TEMPLATES), F.FILL)
        F.set_histogram_mode(a, TEMPLATES, F.DERIVED)
        v = values(a)
        self.assertEqual(F.histogram_mode(a, TEMPLATES), F.DERIVED)
        self.assertEqual((v["HISTOGRAM_1:USE"], v["HISTOGRAM_1:IMPORT"], v["HISTOGRAM_1:CREATE"]),
                         ("true", "true", "false"))                          # from the input file of the job
        self.assertEqual((v["HISTOGRAM_2:USE"], v["HISTOGRAM_2:CREATE"], v["HISTOGRAM_2:IMPORT"]), ("true", "true", "false"))
        a.param("HISTOGRAM_2:CREATE").value = "false"
        self.assertEqual(F.histogram_mode(a, TEMPLATES), F.CUSTOM)

    def test_mode_checks(self):
        lib = library()
        tasks = workflow()
        it, gen, single, pair = tasks[0], *tasks[0].children
        F.set_histogram_mode(single, TEMPLATES, F.DERIVED)              # in an EventIterator
        F.set_histogram_mode(pair, TEMPLATES, F.FILL)
        pair.filters.pop("EVENT")
        text = "\n".join(F.check_choices(tasks, lib, TEMPLATES))
        self.assertIn("Task Single computes its derived histograms from a file: put it in a FileIterator", text)
        self.assertIn("Task Pair uses no event", text)
        single.filters.pop("EVENT")
        self.assertNotIn("Task Single uses no event", "\n".join(F.check_choices(tasks, lib, TEMPLATES)))
        pair.param("HISTOGRAM_1:USE").value = "false"
        pair.param("HISTOGRAM_2:USE").value = "true"
        self.assertIn("derived pair histograms are computed from its pair histograms: use them too",
                      "\n".join(F.check_choices(tasks, lib, TEMPLATES)))

    def test_derived_workflow(self):
        tasks = workflow()
        derived = F.derived_workflow(tasks, TEMPLATES, RunDatum.TaskConfig)
        self.assertEqual([(t.name, t.cls) for t in derived], [("EventIterator", "Datum::FileIterator")])
        self.assertEqual([t.name for t in derived[0].children], ["Single", "Pair"])      # no generator
        single = derived[0].children[0]
        self.assertEqual(F.histogram_mode(single, TEMPLATES), F.DERIVED)
        self.assertEqual(single.filters, tasks[0].children[1].filters)
        self.assertEqual(F.histogram_mode(tasks[0].children[1], TEMPLATES), F.CUSTOM)   # the workflow is unchanged
        self.assertEqual(single.param("EVENT:USE").value, "false")              # no event loop
        self.assertEqual(F.check_choices(derived, library(), TEMPLATES), [])

    def test_folders_layout(self):
        """An analyzer whose folders hold all its histograms: one list (HISTOGRAM), one folder per combination."""
        a = task("ParticleSingleAnalyzer", "Single")
        F.default_histogram_settings(a, TEMPLATES)
        a.filters = {"EVENT_FILTER": ["MB", "Central"], "PARTICLE_FILTER": ["PiP", "PiM"], "EVENT": ["Event"],
                     "PARTICLE_DB": ["ParticleDb"]}
        self.assertEqual(F.histogram_layout(a, TEMPLATES), "folders")
        self.assertEqual(F.folder_lists(a, TEMPLATES), [0])
        self.assertEqual(F.histogram_mode(a, TEMPLATES), F.FILL)
        self.assertEqual([f.name for f in F.folders(a, TEMPLATES)],
                         ["Single_MB_PiP", "Single_MB_PiM", "Single_Central_PiP", "Single_Central_PiM"])
        tasks = [a]
        F.apply_choices(tasks, library(), TEMPLATES, RunDatum.Param)
        v = values(a)
        self.assertEqual((v["HISTOGRAM:N"], v["HISTOGRAM:USE"], v["HISTOGRAM:CREATE"], v["HISTOGRAM:IMPORT"]),
                         ("4", "true", "true", "false"))
        self.assertEqual((v["HISTOGRAM_0:NAME"], v["HISTOGRAM_3:NAME"]), ("Single_MB_PiP", "Single_Central_PiM"))
        self.assertNotIn("HISTOGRAM_1:N", v)
        lib, warnings = F.extract_choices(tasks, TEMPLATES, library())     # read back: the keys are managed again
        self.assertEqual(warnings, [])
        self.assertEqual(a.filters["PARTICLE_FILTER"], ["PiP", "PiM"])
        self.assertFalse(any(F.MANAGED_KEY.match(p.key) for p in a.params))
        self.assertEqual(a.param("HISTOGRAM:USE").value, "true")          # list settings stay parameters

    def test_derived_calculator(self):
        """The derived phase of an analyzer of the folders design: its calculator, outside of any iterator, with the
        filters and histogram settings of the analyzer and SOURCE_TASK the analyzer."""
        tasks = workflow()
        it = tasks[0]
        a = task("ParticleSingleAnalyzer", "Single2")
        F.default_histogram_settings(a, TEMPLATES)
        F.default_event_settings(a, TEMPLATES)
        a.filters = {"EVENT_FILTER": ["MB"], "PARTICLE_FILTER": ["PiP", "PiM"], "EVENT": ["Event"],
                     "PARTICLE_DB": ["ParticleDb"]}
        a.param("HISTOGRAM:pt_nbins").value = "17"
        it.children.append(a)
        self.assertEqual(F.check_choices(tasks, library(), TEMPLATES), [])
        derived = F.derived_workflow(tasks, TEMPLATES, RunDatum.TaskConfig)
        self.assertEqual([(t.name, t.cls) for t in derived],
                         [("Single2Derived", "Datum::ParticleSingleDerivedCalculator"), ("EventIterator", "Datum::FileIterator")])
        c = derived[0]
        self.assertEqual(c.param("SOURCE_TASK").value, "Single2")
        self.assertEqual(c.param("HISTOGRAM:pt_nbins").value, "17")
        self.assertEqual(c.filters, {k: v for k, v in a.filters.items() if k in ("EVENT_FILTER", "PARTICLE_FILTER")})
        self.assertEqual(F.histogram_mode(c, TEMPLATES), F.DERIVED)
        self.assertEqual(F.task_kinds(c, TEMPLATES), ["EVENT_FILTER", "PARTICLE_FILTER"])   # no events, efficiencies...
        self.assertIsNone(c.param("EVENT:USE"))
        self.assertTrue(F.is_calculator(c, TEMPLATES) and not F.is_calculator(a, TEMPLATES))
        self.assertEqual(F.check_choices(derived, library(), TEMPLATES), [])
        it.children.append(c)                                               # a calculator in the event loop
        self.assertIn("Task Single2Derived computes histograms from the output of an earlier job: put it outside",
                      "\n".join(F.check_choices(tasks, library(), TEMPLATES)))

    def test_pair_analysis(self):
        """A pair analysis of the folders design: n event filters, m particle filters, a pair folder per event filter
        and ordered pair of particle filters (the single-particle folders are made by the task)."""
        a = task("ParticlePairAnalyzer", "Pair2")
        F.default_histogram_settings(a, TEMPLATES)
        F.default_event_settings(a, TEMPLATES)
        a.filters = {"EVENT_FILTER": ["MB", "Central"], "PARTICLE_FILTER": ["PiP", "PiM", "Unused"], "EVENT": ["Event"],
                     "PARTICLE_DB": ["ParticleDb"]}
        self.assertEqual((F.histogram_layout(a, TEMPLATES), F.folder_rank(a, TEMPLATES)), ("folders", 2))
        names = [f.name for f in F.folders(a, TEMPLATES)]
        self.assertEqual(len(names), 2 * 3 * 3)
        self.assertEqual(names[:4], ["Pair2_MB_PiP_PiP", "Pair2_MB_PiP_PiM", "Pair2_MB_PiP_Unused", "Pair2_MB_PiM_PiP"])
        self.assertEqual(names[-1], "Pair2_Central_Unused_Unused")
        self.assertNotIn("FOLDER_RANK", F.binning_keys(a, TEMPLATES))
        tasks = workflow()
        tasks[0].children.append(a)
        self.assertEqual(F.check_choices(tasks, library(), TEMPLATES), [])
        derived = F.derived_workflow(tasks, TEMPLATES, RunDatum.TaskConfig)
        c = derived[0]
        self.assertEqual((c.name, c.cls, c.param("SOURCE_TASK").value),
                         ("Pair2Derived", "Datum::ParticlePairDerivedCalculator", "Pair2"))
        self.assertEqual(len(F.folders(c, TEMPLATES)), 2 * 3 * 3)
        self.assertEqual(F.check_choices(derived, library(), TEMPLATES), [])

    def test_analyses_of_folders_design(self):
        """The analyzers of the folders design and their calculators of the derived histograms (none for analyses
        without derived histograms)."""
        for cls, rank, calculator in (("ParticleSingleAnalyzer", 1, True), ("ParticlePairAnalyzer", 2, True),
                                      ("GlobalAnalyzer", 1, True), ("NuDynAnalyzer", 2, True), ("PtPtAnalyzer", 1, True),
                                      ("ParticlePair3DAnalyzer", 2, True), ("SpherocityAnalyzer", 1, False),
                                      ("ParticleFlowAnalyzer", 1, True), ("PerformanceAnalyzer", 1, True)):
            a = task(cls, "A")
            self.assertEqual((cls, F.histogram_layout(a, TEMPLATES), F.folder_rank(a, TEMPLATES)), (cls, "folders", rank))
            c = F.derived_calculator(a, TEMPLATES)
            self.assertEqual((cls, c is not None), (cls, calculator))
            if c is not None:
                self.assertEqual((c.name, c.param("SOURCE_TASK").value), ("ADerived", "A"))

    def test_jet_filters(self):
        """Jet filters (JET_FILTER, optional module Jets): conditions on the jet and its rank, created by
        JetFilterCreator only when the library has some, and chosen by a jet analyzer."""
        lib = library()
        self.assertEqual(F.subtypes_for("JET_FILTER")["RANK"][1], (F.VALUE, F.RANGE))
        lib.add(F.FilterDef("JET_FILTER", "Leading", "leading jet", [F.Condition("RANK", F.VALUE, 1, 1),
                                                                     F.Condition("PT", F.RANGE, 10, 100)]))
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        jets = [t for t in creator.children if t.cls == "Datum::JetFilterCreator"]
        self.assertEqual(len(jets), 1)
        v = values(jets[0])
        self.assertEqual((v["JET_FILTER:N"], v["JET_FILTER_0:NAME"], v["JET_FILTER_0:OWNER"]), ("1", "Leading", "true"))
        self.assertEqual((v["JET_FILTER_0:CONDITION_0:TYPE"], v["JET_FILTER_0:CONDITION_0:SUBTYPE"]), ("INTEGER", "RANK"))
        self.assertEqual(v["JET_FILTER_0:CONDITION_1:TYPE"], "DOUBLE_RANGE")
        self.assertEqual(F.check_library(lib), [])
        if "Datum::JetAnalyzer" in TEMPLATES:
            a = task("JetAnalyzer", "Jets")
            self.assertIn("JET_FILTER", F.task_kinds(a, TEMPLATES))

    def test_jet_settings(self):
        """Jet settings (JET_SETTINGS, optional module Jets): a list of named objects defined by parameters (algorithm,
        R, recombination, pT floor), created by JetSettingsCreator only when the library has some, chosen by the jet
        analyzers (at least one); workflows with the former keys JET:R, ... are converted."""
        lib = library()
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        self.assertFalse([t for t in creator.children if t.cls == "Datum::JetSettingsCreator"])
        lib.add(F.FilterDef("JET_SETTINGS", "AntiKtR0p4", "", None, {"R": "0.4"}))
        lib.add(F.FilterDef("JET_SETTINGS", "KtR0p6Pt", "", None, {"ALGORITHM": "KT", "R": "0.6",
                                                                   "RECOMBINATION": "PT", "PT_FLOOR": "2"}))
        self.assertEqual(lib.get("JET_SETTINGS", "AntiKtR0p4").parameters,
                         {"ALGORITHM": "ANTIKT", "R": "0.4", "RECOMBINATION": "E", "PT_FLOOR": "1.0"})
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        made = [t for t in creator.children if t.cls == "Datum::JetSettingsCreator"]
        self.assertEqual(len(made), 1)
        v = values(made[0])
        self.assertEqual((v["JET_SETTINGS:N"], v["JET_SETTINGS_1:NAME"], v["JET_SETTINGS_1:ALGORITHM"],
                          v["JET_SETTINGS_1:R"], v["JET_SETTINGS_1:RECOMBINATION"], v["JET_SETTINGS_1:PT_FLOOR"]),
                         ("2", "KtR0p6Pt", "KT", "0.6", "PT", "2"))
        kinds = [c.cls for c in creator.children]
        self.assertLess(kinds.index("Datum::JetSettingsCreator"), kinds.index("Datum::ParticleFilterCreator") + 2)
        self.assertEqual(F.check_library(lib), [])
        lib.get("JET_SETTINGS", "KtR0p6Pt").parameters.update({"ALGORITHM": "SISCONE", "R": "0"})
        problems = F.check_library(lib)
        self.assertTrue(any("ALGORITHM is SISCONE" in e for e in problems), problems)
        self.assertTrue(any("radius R must be positive" in e for e in problems), problems)
        lib.get("JET_SETTINGS", "KtR0p6Pt").parameters.update({"ALGORITHM": "KT", "R": "0.6"})
        self.assertEqual(F.jet_settings_name({"ALGORITHM": "KT", "R": "0.6", "RECOMBINATION": "PT"}), "KtR0p6Pt")
        if "Datum::JetAnalyzer" not in TEMPLATES or "JET_SETTINGS:N" not in F._template_keys(task("JetAnalyzer", "J"),
                                                                                             TEMPLATES):
            return                                      # templates of a build before the jet settings
        a = task("JetAnalyzer", "Jets")
        self.assertIn("JET_SETTINGS", F.task_kinds(a, TEMPLATES))
        self.assertTrue(any("choose at least one jet settings" in e for e in F._jet_task_problems(a, lib)))
        F.choices(a)["JET_SETTINGS"] = ["AntiKtR0p4", "KtR0p6Pt"]
        self.assertEqual(F._jet_task_problems(a, lib), [])
        # the former keys of the jet finder: one jet settings per radius, shared with the existing ones
        old = task("JetAnalyzer", "Old")
        for key, value in (("JET:R", "0.4, 0.2"), ("JET:ALGORITHM", "ANTIKT"), ("JET:RECOMBINATION", "E"),
                           ("JET:PT_MIN", "5"), ("JET:PARTICLE_ETA_MAX", "0.9")):
            old.params.append(RunDatum.Param(key, "string", value))
        warnings = F.update_jet_settings([old], lib, TEMPLATES)
        self.assertEqual(F.choices(old)["JET_SETTINGS"], ["AntiKtR0p4", "AntiKtR0p2"])
        self.assertFalse([p for p in old.params if p.key.startswith("JET:")])
        self.assertEqual(lib.get("JET_SETTINGS", "AntiKtR0p2").parameters["PT_FLOOR"], "1")
        self.assertTrue(warnings and "dropped" in warnings[0])

    def test_jet_groomers(self):
        """Jet groomers (JET_GROOMER, optional module Jets): a METHOD and its parameters only (shown, written and
        checked), created by JetGroomerCreator when the library has some, at least one chosen by JetGroomingAnalyzer."""
        lib = library()
        lib.add(F.FilterDef("JET_GROOMER", "SD", "", None, {"METHOD": "SOFT_DROP", "Z_CUT": "0.1", "BETA": "0"}))
        lib.add(F.FilterDef("JET_GROOMER", "Trim", "", None, {"METHOD": "TRIMMING", "R_SUB": "0.2", "F_CUT": "0.05",
                                                             "RECLUSTER": "KT"}))
        names = lambda o: [n for n, _, _ in F.shown_parameters(o.kind, o.parameters)]
        self.assertEqual(names(lib.get("JET_GROOMER", "Trim")), ["METHOD", "RECLUSTER", "R_SUB", "F_CUT"])
        self.assertIn("BETA", names(lib.get("JET_GROOMER", "SD")))
        self.assertNotIn("R_SUB", names(lib.get("JET_GROOMER", "SD")))
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        made = [t for t in creator.children if t.cls == "Datum::JetGroomerCreator"]
        self.assertEqual(len(made), 1)
        v = values(made[0])
        self.assertEqual((v["JET_GROOMER:N"], v["JET_GROOMER_1:METHOD"], v["JET_GROOMER_1:R_SUB"],
                          v["JET_GROOMER_1:RECLUSTER"]), ("2", "TRIMMING", "0.2", "KT"))
        self.assertNotIn("JET_GROOMER_1:BETA", v)                 # the parameters of the other methods: not written
        self.assertEqual(F.check_library(lib), [])
        lib.get("JET_GROOMER", "Trim").parameters.update({"R_SUB": "0", "BETA": "-7"})   # BETA: not used, not checked
        problems = F.check_library(lib)
        self.assertEqual(problems, ["Jet groomer Trim: R_SUB must be positive."])
        lib.get("JET_GROOMER", "Trim").parameters["METHOD"] = "RECURSIVE"
        self.assertTrue(any("METHOD is RECURSIVE" in e for e in F.check_library(lib)))
        lib.get("JET_GROOMER", "Trim").parameters.update({"METHOD": "TRIMMING", "R_SUB": "0.2"})
        if "Datum::JetGroomingAnalyzer" not in TEMPLATES:
            return
        a = task("JetGroomingAnalyzer", "Grooming")
        self.assertTrue({"JET_SETTINGS", "JET_FILTER", "JET_GROOMER"} <= set(F.task_kinds(a, TEMPLATES)))
        lib.add(F.FilterDef("JET_SETTINGS", "AntiKtR0p4", "", None, {}))
        F.choices(a)["JET_SETTINGS"] = ["AntiKtR0p4"]
        self.assertTrue(any("choose at least one jet groomer" in e for e in F._jet_task_problems(a, lib)))
        F.choices(a)["JET_GROOMER"] = ["SD", "Trim"]
        self.assertEqual(F._jet_task_problems(a, lib), [])

    def test_jet_pair_filters(self):
        """Jet pair filters (JET_PAIR_FILTER, optional module Jets): ranks of the two jets and pair variables, created
        by JetPairFilterCreator only when the library has some, and chosen by the jet pair analyzer."""
        lib = library()
        self.assertEqual(F.subtypes_for("JET_PAIR_FILTER")["RANK2"][1], (F.VALUE, F.RANGE))
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        self.assertFalse([t for t in creator.children if t.cls == "Datum::JetPairFilterCreator"])
        lib.add(F.FilterDef("JET_PAIR_FILTER", "LeadSub", "leading-subleading, back to back",
                            [F.Condition("RANK1", F.VALUE, 1, 1), F.Condition("RANK2", F.VALUE, 2, 2),
                             F.Condition("DPHI", F.RANGE, 2.8, 3.2), F.Condition("PTRATIO", F.RANGE, 0.5, 1.0)]))
        creator = F.creator_task(lib, TEMPLATES, RunDatum.TaskConfig, RunDatum.Param)
        pairs = [t for t in creator.children if t.cls == "Datum::JetPairFilterCreator"]
        self.assertEqual(len(pairs), 1)
        v = values(pairs[0])
        self.assertEqual((v["JET_PAIR_FILTER:N"], v["JET_PAIR_FILTER_0:NAME"]), ("1", "LeadSub"))
        self.assertEqual((v["JET_PAIR_FILTER_0:CONDITION_1:TYPE"], v["JET_PAIR_FILTER_0:CONDITION_1:SUBTYPE"]),
                         ("INTEGER", "RANK2"))
        self.assertEqual(v["JET_PAIR_FILTER_0:CONDITION_3:TYPE"], "DOUBLE_RANGE")
        self.assertEqual(F.check_library(lib), [])
        if "Datum::JetPairAnalyzer" in TEMPLATES:
            a = task("JetPairAnalyzer", "Pairs")
            self.assertTrue({"JET_FILTER", "JET_PAIR_FILTER"} <= set(F.task_kinds(a, TEMPLATES)))

    def test_poi_filters(self):
        """The particles of interest of the flow analysis (POI_FILTER) are particle filters of the library: written as
        the keys of its list, read back, checked against the library, and renamed with the particle filters."""
        a = task("ParticleFlowAnalyzer", "Flow")
        self.assertIn("POI_FILTER", F.task_kinds(a, TEMPLATES))
        self.assertEqual(F.library_kind("POI_FILTER"), "PARTICLE_FILTER")
        self.assertEqual(F.lists_of_kind("PARTICLE_FILTER"), ["PARTICLE_FILTER", "POI_FILTER"])
        F.default_event_settings(a, TEMPLATES)
        F.default_histogram_settings(a, TEMPLATES)
        a.filters = {"EVENT_FILTER": ["MB"], "PARTICLE_FILTER": ["PiP"], "POI_FILTER": ["PiM", "Unused"],
                     "EVENT": ["Event"], "PARTICLE_DB": ["ParticleDb"]}
        tasks = workflow()
        tasks[0].children.append(a)
        lib = library()
        self.assertEqual(F.check_choices(tasks, lib, TEMPLATES), [])
        written = copy.deepcopy(tasks)
        F.apply_choices(written, lib, TEMPLATES, RunDatum.Param)
        v = values(written[0].children[-1])
        self.assertEqual((v["POI_FILTER:N"], v["POI_FILTER:USE"]), ("2", "true"))
        self.assertEqual((v["POI_FILTER_0:NAME"], v["POI_FILTER_0:OWNER"], v["POI_FILTER_1:NAME"]),
                         ("PiM", "false", "Unused"))
        self.assertEqual(v["HISTOGRAM:N"], "1")                      # one folder per event filter and RF filter
        read, warnings = F.extract_choices(written, TEMPLATES, lib)
        self.assertEqual(F.choices(written[0].children[-1])["POI_FILTER"], ["PiM", "Unused"])
        self.assertEqual(warnings, [])
        self.assertEqual(len(read.names("PARTICLE_FILTER")), 3)       # no object added for the POI list
        a.filters["POI_FILTER"] = ["NoSuchFilter"]
        self.assertTrue(any("NoSuchFilter" in e for e in F.check_choices(tasks, lib, TEMPLATES)))

    def test_event_settings(self):
        """A generator creates its events, an analyzer uses them; the settings are written as set."""
        gen, ana, it = task("BasicEventGen"), task("LegacySingleAnalyzer", "PSA"), task("EventIterator")
        for t in (gen, ana, it):
            F.default_event_settings(t, TEMPLATES)
        self.assertEqual((values(gen)["EVENT:CREATE"], values(gen)["EVENT:USE"]), ("true", "false"))
        self.assertEqual((values(ana)["EVENT:CREATE"], values(ana)["EVENT:USE"]), ("false", "true"))
        self.assertEqual((values(it)["EVENT:CREATE"], values(it)["EVENT:USE"]), ("false", "false"))
        self.assertTrue(F.makes_events(task("Therminator3")))
        tasks = workflow()
        gen, single = tasks[0].children[0], tasks[0].children[1]
        F.default_event_settings(gen, TEMPLATES)
        F.default_event_settings(single, TEMPLATES)
        gen.param("EVENT:EXPORT").value = "true"
        gen.param("EVENT:EXPORT:FILE_NAME").value = "events.datum"
        copies = F.prepared_for_writing(tasks, library(), TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        g, s = values(copies[1].children[0]), values(copies[1].children[1])
        self.assertEqual((g["EVENT:CREATE"], g["EVENT:USE"], g["EVENT:EXPORT"]), ("true", "false", "true"))
        self.assertEqual((s["EVENT:CREATE"], s["EVENT:USE"]), ("false", "true"))
        self.assertEqual(len([k for k in g if k == "EVENT:USE"]), 1)
        events = values(next(t for t in copies[0].children if t.cls == "Datum::EventCreator"))
        self.assertEqual(events["EVENT:USE"], "true")                    # FilterCreator's list of events
        self.assertEqual(F.check_choices(tasks, library(), TEMPLATES), [])
        gen.param("EVENT:CREATE").value = "false"
        text = "\n".join(F.check_choices(tasks, library(), TEMPLATES))
        self.assertIn("Task Single uses the events Event, which no task creates or imports", text)
        gen.param("EVENT:IMPORT").value = "true"
        self.assertIn("Task BasicEventGen imports events but the file is not named",
                      "\n".join(F.check_choices(tasks, library(), TEMPLATES)))

    def test_job_files(self):
        """The files of the job: keys of the task Datum runs, in the RUNDATUM element too; read back."""
        lib = library()
        lib.job.update({"OUTPUT_FILE": "fill.datum"})
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_workflow(path, workflow(), lib, TEMPLATES)
            top = ET.parse(path).getroot().find("TASK")
            keys = {p.get("name"): p.text for g in top.findall("GROUP") if g.get("name") == "JOB"
                    for p in g.findall("PARAMETER")}
            self.assertEqual(keys, {"OUTPUT_FILE": "fill.datum"})
            _, lib2, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
            self.assertEqual(lib2.job, {"OUTPUT_FILE": "fill.datum", "INPUT_FILE": "", "INPUT_PATH": ""})
            tree = ET.parse(path)
            tree.getroot().remove(tree.getroot().find("RUNDATUM"))     # from the keys alone
            tree.write(path)
            _, lib3, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
            self.assertEqual(lib3.job["OUTPUT_FILE"], "fill.datum")
            self.assertEqual(warnings, [])

    def test_check_job(self):
        tasks = workflow()
        single = tasks[0].children[1]
        F.set_histogram_mode(single, TEMPLATES, F.DERIVED)
        lib = library()
        self.assertIn("Single imports histograms: name the input file", "\n".join(F.check_job(tasks, lib, TEMPLATES)))
        lib.job.update({"INPUT_FILE": "a.datum", "OUTPUT_FILE": "a.datum"})
        self.assertIn("are the same file", "\n".join(F.check_job(tasks, lib, TEMPLATES)))
        lib.job["OUTPUT_FILE"] = "b.datum"
        self.assertEqual(F.check_job(tasks, lib, TEMPLATES), [])

    def test_obsolete_keys(self):
        """Keys of earlier versions (files of the lists of folders) are dropped when a workflow is read."""
        it = task("EventIterator")
        a = task("LegacySingleAnalyzer", "PSA")
        it.children = [a]
        a.params += [RunDatum.Param("HISTOGRAM_1:EXPORT", "bool", "true"),
                     RunDatum.Param("HISTOGRAM_1:EXPORT:FILE_NAME", "string", "x.datum")]
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "old.xml")
            RunDatum.write_workflow(path, [it])
            tasks, _, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        self.assertIsNone(tasks[0].children[0].param("HISTOGRAM_1:EXPORT"))
        self.assertFalse([w for w in warnings if "HISTOGRAM_1:EXPORT" in w])

    def test_event_settings_migrate(self):
        """A workflow written before the event settings were the tasks' (generator: USE true, CREATE false)."""
        tasks = workflow()
        gen, single = tasks[0].children[0], tasks[0].children[1]
        gen.param("EVENT:USE").value = "true"
        gen.param("EVENT:CREATE").value = "false"
        single.param("EVENT:USE").value = "true"
        text = "\n".join(F.check_choices(tasks, library(), TEMPLATES))
        self.assertIn("Task BasicEventGen makes events but is set neither to create nor to import them", text)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "old.xml")
            RunDatum.write_workflow(path, tasks, library(), TEMPLATES)
            read, lib, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        g = read[0].children[0]
        self.assertEqual((g.param("EVENT:CREATE").value, g.param("EVENT:USE").value), ("true", "false"))
        self.assertIn("Task BasicEventGen makes events: set to create them", "\n".join(warnings))
        self.assertEqual(read[0].children[1].param("EVENT:USE").value, "true")      # the analyzer is unchanged
        self.assertEqual(F.check_choices(read, lib, TEMPLATES), [])

    def test_iterator_uses_events(self):
        """A workflow whose EventIterator does not use the events its generator creates (written before the iterator
        reset them): on loading, the iterator uses them, and the checks report an iterator that does not."""
        tasks = workflow()
        it = tasks[0]
        it.filters = {}
        it.param("EVENT:USE").value = "false"
        text = "\n".join(F.check_choices(tasks, library(), TEMPLATES))
        self.assertIn("Event iterator EventIterator does not use the events Event made by its tasks", text)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "old.xml")
            RunDatum.write_workflow(path, tasks, library(), TEMPLATES)
            read, lib, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        self.assertEqual((F.choices(read[0]).get("EVENT"), read[0].param("EVENT:USE").value), (["Event"], "true"))
        self.assertIn("Event iterator EventIterator set to use the events of its tasks (Event)", "\n".join(warnings))
        self.assertEqual(F.check_choices(read, lib, TEMPLATES), [])
        self.assertEqual(F.update_iterator_events(read, TEMPLATES), [])            # nothing more to do

    def test_iterator_uses_events_of_all_generators(self):
        """Embedding: two generators fill events under one iterator, which uses (resets) all of them."""
        tasks = workflow()
        it, gen = tasks[0], tasks[0].children[0]
        second = task("BasicEventGen", "Embedded")
        F.default_event_settings(second, TEMPLATES)
        second.filters = dict(gen.filters, EVENT=["Event", "Other"])
        it.children.insert(1, second)
        self.assertEqual(F.events_made_below(it, TEMPLATES), ["Event", "Other"])
        self.assertEqual(len(F.update_iterator_events(tasks, TEMPLATES)), 1)
        self.assertEqual(F.choices(it)["EVENT"], ["Event", "Other"])

    def test_measurement_simulator_writes_fast_sim_event(self):
        """MeasurementSimulator reads the generator-level event and writes FastSimEvent: a new one gets both (FastSimEvent
        added to the library), the iterator uses (resets) FastSimEvent too, the analyzers may choose it, and a workflow
        written before is completed on loading."""
        tasks = workflow()
        it = tasks[0]
        lib = library()
        sim = task("MeasurementSimulator", "Simulator")
        F.default_choices(sim, lib, TEMPLATES)
        F.default_event_settings(sim, TEMPLATES)
        self.assertEqual(F.choices(sim)["EVENT"], ["Event", "FastSimEvent"])
        self.assertIn("FastSimEvent", lib.names("EVENT"))
        self.assertEqual((sim.param("EVENT:USE").value, sim.param("EVENT:CREATE").value), ("true", "false"))
        performance = task("PerformanceAnalyzer", "Performance")                    # reads FastSimEvent, then Event
        F.default_choices(performance, lib, TEMPLATES)
        self.assertEqual(F.choices(performance)["EVENT"], ["FastSimEvent", "Event"])
        sim.filters.update({"EVENT_FILTER": ["MB"], "PARTICLE_FILTER": ["PiP"]})
        it.children.insert(1, sim)
        F.choices(it.children[2])["EVENT"] = ["FastSimEvent"]                       # Single analyzes the detector level
        self.assertEqual(F.events_made_below(it, TEMPLATES), ["Event", "FastSimEvent"])
        self.assertEqual(len(F.update_iterator_events(tasks, TEMPLATES)), 1)
        self.assertEqual(F.choices(it)["EVENT"], ["Event", "FastSimEvent"])
        self.assertEqual(F.check_choices(tasks, lib, TEMPLATES), [])
        F.choices(sim)["EVENT"] = ["Event"]                                          # one event: reported
        self.assertIn("Task Simulator reads one event and writes another", "\n".join(F.check_choices(tasks, lib, TEMPLATES)))
        with tempfile.TemporaryDirectory() as d:                                     # completed when read
            path = os.path.join(d, "old.xml")
            RunDatum.write_workflow(path, tasks, lib, TEMPLATES)
            read, lib2, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        read_sim = read[0].children[1]
        self.assertEqual(F.choices(read_sim)["EVENT"], ["Event", "FastSimEvent"])
        self.assertIn("Task Simulator reads Event and writes FastSimEvent", "\n".join(warnings))
        self.assertEqual(F.check_choices(read, lib2, TEMPLATES), [])

    def test_nested_iterator_resets_its_own_events(self):
        """The events made under a nested EventIterator are its own, not those of the enclosing iterator."""
        outer = task("EventIterator", "Outer")
        inner = workflow()[0]
        inner.name = "Inner"
        outer.children = [inner]
        self.assertEqual(F.events_made_below(outer, TEMPLATES), [])
        self.assertEqual(F.update_iterator_events([outer], TEMPLATES), [])
        self.assertEqual(F.choices(outer).get("EVENT", []), [])

    def test_use_migrates(self):
        """A workflow whose folders were written without USE (Datum did not read it): the lists are used."""
        a = task("LegacySingleAnalyzer", "PSA")
        a.params += [RunDatum.Param("HISTOGRAM_1:N", "int", "1"), RunDatum.Param("HISTOGRAM_1_0:NAME", "string", "X")]
        F.extract_choices([a], TEMPLATES)
        self.assertTrue(F.list_used(a, 1))
        self.assertFalse(F.list_used(a, 2))

    def test_per_folder_binning(self):
        tasks = workflow()
        single = tasks[0].children[1]
        single.histograms = F.HistogramOptions(False, {("Central", "PiM"): {"pt_nbins": "7"}})
        F.apply_choices(tasks, library(), TEMPLATES, RunDatum.Param)
        s = values(single)
        default = s["HISTOGRAM:pt_nbins"]
        self.assertEqual(s["HISTOGRAM_1_0:NAME"], "Single_MB_PiP")
        self.assertEqual(s["HISTOGRAM_1_0:pt_nbins"], default)
        self.assertEqual(s["HISTOGRAM_1_3:pt_nbins"], "7")
        self.assertEqual(s["HISTOGRAM_2_3:pt_nbins"], "7")        # derived folders as their base folder
        self.assertEqual(s["HISTOGRAM_1_3:eta_nbins"], s["HISTOGRAM:eta_nbins"])


class TestReading(unittest.TestCase):

    def roundtrip(self, tasks, lib):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_workflow(path, tasks, lib, TEMPLATES)
            root = ET.parse(path).getroot()
            self.assertEqual([e.tag for e in root], ["TASK", "RUNDATUM"])
            return RunDatum.load_workflow_with_filters(path, TEMPLATES)

    def test_roundtrip(self):
        tasks = workflow()
        tasks[0].children[1].histograms = F.HistogramOptions(False, {("Central", "PiM"): {"pt_nbins": "7"}})
        lib = library()
        before = [p.key for p in tasks[0].children[1].params]
        read, lib2, warnings = self.roundtrip(tasks, lib)
        self.assertEqual([p.key for p in tasks[0].children[1].params], before)       # tasks unchanged by writing
        self.assertEqual(warnings, [])
        self.assertEqual(lib2, lib)                                                   # Unused kept
        gen, single, pair = read[0].children
        self.assertEqual(single.filters, tasks[0].children[1].filters)
        self.assertEqual(pair.filters, tasks[0].children[2].filters)
        self.assertEqual(single.histograms, tasks[0].children[1].histograms)
        self.assertEqual(pair.histograms, F.HistogramOptions())
        self.assertFalse(any(F.MANAGED_KEY.match(p.key) for p in single.params))
        self.assertEqual(len(read), 1)                                                # FilterCreator removed

    def test_creator_first(self):
        """The file runs FilterCreator first; without RUNDATUM element, the library comes from FilterCreator."""
        lib = library()
        lib.settings["PARTICLE_EFFICIENCY"]["IMPORT"] = "true"
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            RunDatum.write_workflow(path, workflow(), lib, TEMPLATES)
            tree = ET.parse(path)
            top = tree.getroot().find("TASK")
            self.assertEqual(top.get("class"), "Datum::Task")                         # Workflow wrapper
            self.assertEqual([t.get("name") for t in top.findall("TASK")], ["FilterCreator", "EventIterator"])
            self.assertEqual(len(top.find("TASK").findall("TASK")), 8)
            tree.getroot().remove(tree.getroot().find("RUNDATUM"))
            tree.write(path)
            read, lib2, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        self.assertEqual(warnings, [])
        self.assertEqual([t.name for t in read], ["EventIterator"])
        self.assertEqual(lib2, lib)

    def test_run_root_name(self):
        """Datum runs the task written at the root of the file (the wrapper holding FilterCreator and the tasks), also
        for a workflow of one top-level task, as RunDatum's Run and --print-command give it."""
        lib = library()
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "w.xml")
            written = RunDatum.write_workflow(path, workflow(), lib, TEMPLATES)
            tasks, lib2, _ = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        self.assertEqual(len(tasks), 1)                                 # EventIterator alone, FilterCreator removed
        self.assertEqual(written, "Workflow")
        self.assertEqual(RunDatum.run_root_name(tasks, lib2, TEMPLATES), "Workflow")

    def test_writing_keeps_parameters(self):
        """Writing copies the tasks without copying their parameters (the GUI attaches widgets to them)."""
        tasks = workflow()
        single = tasks[0].children[1]
        kept = single.param("HISTOGRAM:pt_nbins")
        kept.widget_var = object()
        values_before = [(p.key, p.value) for p in single.params]
        copies = F.prepared_for_writing(tasks, library(), TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        self.assertEqual(copies[0].cls, F.CREATOR_CLASS)
        self.assertIs(copies[1].children[1].param("HISTOGRAM:pt_nbins"), kept)
        self.assertEqual([(p.key, p.value) for p in single.params], values_before)
        self.assertIn("HISTOGRAM_1_0:NAME", values(copies[1].children[1]))

    def test_old_format(self):
        """A workflow without RUNDATUM element, with the keys written by hand."""
        it = task("EventIterator")
        a = task("LegacySingleAnalyzer", "PSA")
        it.children = [a]
        P = RunDatum.Param
        a.params += [P("EVENT_FILTER:N", "int", "1"), P("EVENT_FILTER_0:NAME", "string", "All"),
                     P("EVENT_FILTER_0:OWNER", "bool", "1"), P("EVENT_FILTER_0:CONDITION:N", "int", "1"),
                     P("EVENT_FILTER_0:CONDITION_0:TYPE", "string", "DOUBLE_RANGE"),
                     P("EVENT_FILTER_0:CONDITION_0:SUBTYPE", "string", "MULT_0"),
                     P("EVENT_FILTER_0:CONDITION_0:MINIMUM", "double", "0"),
                     P("EVENT_FILTER_0:CONDITION_0:MAXIMUM", "double", "1000"),
                     P("PARTICLE_FILTER:N", "int", "1"), P("PARTICLE_FILTER_0:NAME", "string", "Ch"),
                     P("PARTICLE_FILTER_0:OWNER", "bool", "true"), P("PARTICLE_FILTER_0:CONDITION:N", "int", "1"),
                     P("PARTICLE_FILTER_0:CONDITION_0:TYPE", "string", "Bool"),
                     P("PARTICLE_FILTER_0:CONDITION_0:SUBTYPE", "string", "LIVE"),
                     P("PARTICLE_FILTER_0:CONDITION_0:MINIMUM", "double", "1"),
                     P("HISTOGRAM_1:N", "int", "1"), P("HISTOGRAM_1_0:NAME", "string", "SG_All_Ch"),
                     P("HISTOGRAM_1_0:pt_nbins", "int", "11"),
                     P("HISTOGRAM_2:N", "int", "1"), P("HISTOGRAM_2_0:NAME", "string", "SG_All_Ch_D")]
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "old.xml")
            RunDatum.write_workflow(path, [it])
            self.assertIsNone(ET.parse(path).getroot().find("RUNDATUM"))
            tasks, lib, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
        self.assertEqual(warnings, [])
        psa = tasks[0].children[0]
        self.assertEqual(psa.filters, {"EVENT_FILTER": ["All"], "PARTICLE_FILTER": ["Ch"]})
        self.assertEqual(lib.get("EVENT_FILTER", "All").conditions, [F.Condition("MULT_0", F.RANGE, 0, 1000)])
        self.assertEqual(lib.get("PARTICLE_FILTER", "Ch").conditions[0].form, F.FLAG)
        self.assertEqual(psa.histograms, F.HistogramOptions(False, {("All", "Ch"): {"pt_nbins": "11"}}))

    def test_renamed_folders_warn(self):
        it = task("EventIterator")
        a = task("LegacySingleAnalyzer", "PSA")
        it.children = [a]
        a.params += [RunDatum.Param("HISTOGRAM_1:N", "int", "3")]
        _, warnings = F.extract_choices([it], TEMPLATES)
        self.assertEqual(len(warnings), 1)

    def test_conflicting_definitions(self):
        """A task defining an object of the creator differently: the definition of the creator is kept."""
        written = F.prepared_for_writing(workflow(), library(), TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        single = written[1].children[1]
        single.param("EVENT_FILTER_0:OWNER").value = "true"
        single.params += [RunDatum.Param("EVENT_FILTER_0:CONDITION:N", "int", "0")]
        lib, warnings = F.extract_choices(written, TEMPLATES)
        self.assertEqual(len(lib.get("EVENT_FILTER", "MB").conditions), 1)
        self.assertTrue(any("MB" in w for w in warnings))

    def test_undefined_name(self):
        it = task("EventIterator")
        a = task("BasicEventGen")
        it.children = [a]
        a.params += [RunDatum.Param("EVENT_FILTER:N", "int", "1"), RunDatum.Param("EVENT_FILTER_0:NAME", "string", "X")]
        lib, warnings = F.extract_choices([it], TEMPLATES)
        self.assertEqual(lib.names("EVENT_FILTER"), ["X"])
        self.assertEqual(len(warnings), 1)


class TestChecks(unittest.TestCase):

    def test_valid(self):
        self.assertEqual(F.check_choices(workflow(), library(), TEMPLATES), [])

    def test_errors(self):
        lib = library()
        for k in range(9):
            lib.add(F.FilterDef("PARTICLE_FILTER", "P%d" % k, "", [F.Condition("PT", F.RANGE, k, k + 1)]))
        lib.add(F.FilterDef("EVENT_FILTER", "Glau", "", [F.Condition("IMPACT", F.RANGE, 0, 5)]))
        lib.add(F.FilterDef("EVENT_FILTER", "Bad name", "", [F.Condition("MULT_0", F.VALUE, 0, 5)]))
        lib.add(F.FilterDef("EVENT_FILTER", "Empty", "", [F.Condition("MULT_1", F.RANGE, 5, 5)]))
        tasks = workflow()
        gen, single, pair = tasks[0].children
        gen.filters["PARTICLE_FILTER"] = ["P%d" % k for k in range(9)]
        gen.filters["EVENT_FILTER"] = ["Glau", "Missing"]
        pair.filters = {"EVENT_FILTER": ["MB"]}                 # no particle filter, no event
        errors = F.check_choices(tasks, lib, TEMPLATES)
        text = "\n".join(errors)
        self.assertIn("Invalid name 'Bad name'", text)
        self.assertIn("cannot be tested as a value", text)
        self.assertIn("minimum of multiplicity 1 is not below", text)
        self.assertNotIn("at most 8", text)          # no limit of particle filters (shared selections)
        self.assertIn("only the Glauber tasks", text)
        self.assertIn("Missing is not in the library", text)
        self.assertIn("Task Pair fills histograms", text)
        self.assertIn("Task Pair uses no event", text)
        self.assertEqual(len(errors), 7)
        pair.param("HISTOGRAM_3:CREATE").value = "false"
        text = "\n".join(F.check_choices(tasks, lib, TEMPLATES))
        self.assertIn("single histograms are used but neither created nor imported (HISTOGRAM_3)", text)

    def test_list_flags_off(self):
        """FilterCreator imports, creates and exports the objects: never the tasks (their model is unchanged)."""
        tasks = workflow()
        single = tasks[0].children[1]
        single.param("PARTICLE_EFFICIENCY:IMPORT").value = "true"
        copies = F.prepared_for_writing(tasks, library(), TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        self.assertEqual(values(copies[1].children[1])["PARTICLE_EFFICIENCY:IMPORT"], "false")
        self.assertEqual(single.param("PARTICLE_EFFICIENCY:IMPORT").value, "true")

    def test_glauber(self):
        lib = F.FilterLibrary()
        lib.add(F.FilterDef("EVENT_FILTER", "B", "", [F.Condition("IMPACT", F.DUAL_RANGE, 0, 2, 4, 6)]))
        g = task("GlauberGenerator")
        F.default_event_settings(g, TEMPLATES)
        g.filters = {"EVENT_FILTER": ["B"]}
        self.assertEqual(F.check_choices([g], lib, TEMPLATES), [])
        g.filters["PARTICLE_FILTER"] = ["B"]
        self.assertEqual(len(F.check_choices([g], lib, TEMPLATES)), 1)

    def test_resize(self):
        lib = library()
        lib.resize("PARTICLE_FILTER", 5)
        self.assertEqual(lib.names("PARTICLE_FILTER"), ["PiP", "PiM", "Unused", "ParticleFilter0", "ParticleFilter1"])
        lib.resize("PARTICLE_FILTER", 1)
        self.assertEqual(lib.names("PARTICLE_FILTER"), ["PiP"])



class TestSelectionFiles(unittest.TestCase):
    """Objects of the library in XML: elements, selection files, files imported or linked by a workflow."""

    def objects(self):
        pip = F.FilterDef("PARTICLE_FILTER", "PiP", "positive pions",
                          [F.Condition("PDG", F.VALUE, 211, 0), F.Condition("PT", F.RANGE, 0.2, 2.0),
                           F.Condition("ETA", F.DUAL_RANGE, -0.9, -0.1, 0.1, 0.9), F.Condition("LIVE", F.FLAG, 1, 0)])
        central = F.FilterDef("EVENT_FILTER", "Central", "", [F.Condition("MULT", F.RANGE, 100, 1000, selection="PiP")])
        efficiency = F.FilterDef("EVENT_EFFICIENCY", "Eff", "", parameters={"nBins_mult": "50", "Max_mult": "200"})
        return [central, pip, efficiency]

    def test_elements(self):
        warnings = []
        for o in self.objects():
            e = F.object_element(o)
            self.assertEqual(e.tag, F.TAG_OF_KIND[o.kind])
            back = F.object_from_element(ET.fromstring(ET.tostring(e)), warnings)
            self.assertTrue(back.same_definition(o), (o, back))
        self.assertEqual(warnings, [])
        pdg = F.object_element(self.objects()[1]).find("Condition")
        self.assertEqual((pdg.get("quantity"), pdg.get("form"), pdg.get("value"), pdg.get("maximum")),
                         ("PDG", "value", "211", None))
        self.assertIsNone(F.object_from_element(ET.Element("Unknown"), warnings))
        bad = ET.fromstring('<ParticleFilter name="X"><Condition quantity="PT" form="range" minimum="a"/>'
                            '<Parameter name="nope">1</Parameter></ParticleFilter>')
        o = F.object_from_element(bad, warnings, "file.xml")
        self.assertEqual(o.conditions, [])
        self.assertTrue(any("not a number" in w for w in warnings) and any("unknown parameter" in w for w in warnings))
        old = ET.fromstring('<OBJECT kind="PARTICLE_FILTER" name="Old"><CONDITION subtype="PT" form="range" minimum="1" '
                            'maximum="2"/></OBJECT>')
        self.assertEqual(F.object_from_element(old, warnings).conditions, [F.Condition("PT", F.RANGE, 1, 2)])

    def test_selection_file(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "selections.xml")
            F.write_selections(path, self.objects())
            with open(path) as f:
                text = f.read()
            self.assertIn("<DatumSelections", text)
            self.assertIn('<Condition quantity="PDG" form="value" value="211" />', text)
            objects, extras, warnings = F.read_selections(path)
            self.assertEqual((extras, warnings), ([], []))
            self.assertTrue(all(a.same_definition(b) for a, b in zip(objects, self.objects())))
            # particle maps and unknown elements are kept as they are
            root = ET.parse(path).getroot()
            ET.SubElement(root, "ParticleEfficiency", {"name": "TPC"})
            ET.SubElement(root, "Future", {"x": "1"})
            ET.ElementTree(root).write(path)
            objects, extras, warnings = F.read_selections(path)
            self.assertEqual([e.tag for e in extras], ["ParticleEfficiency", "Future"])
            with open(path, "w") as f:
                f.write("<Other/>")
            with self.assertRaises(ValueError):
                F.read_selections(path)

    def test_link_import_and_save(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "shared", "selections.xml")
            os.makedirs(os.path.dirname(path))
            F.write_selections(path, self.objects())
            library = F.FilterLibrary.with_defaults()
            library.add(F.FilterDef("EVENT_FILTER", "Central", "the workflow's own"))
            warnings = library.link(path)
            self.assertEqual(len(warnings), 1)                                # Central: the workflow's kept
            self.assertEqual(library.get("EVENT_FILTER", "Central").title, "the workflow's own")
            self.assertEqual([o.name for o in library.linked(path)], ["PiP", "Eff"])
            # written in the workflow: an Include, relative, not the linked objects
            element = F.rundatum_element(library, [], d)
            self.assertEqual([e.get("file") for e in element.findall("Include")], [os.path.join("shared", "selections.xml")])
            self.assertEqual([e.get("name") for e in element if e.tag in F.KIND_OF_TAG],
                             ["Central", "Event", "ParticleDb"])
            back, warnings = F.read_rundatum_element(ET.fromstring(ET.tostring(element)), [], d)
            self.assertEqual(len(warnings), 1)                                # Central, in both
            self.assertEqual(back.links, [os.path.abspath(path)])
            self.assertEqual(back.get("PARTICLE_FILTER", "PiP").source, os.path.abspath(path))
            self.assertEqual(back.get("EVENT_FILTER", "Central").source, "")
            # changes of linked objects: written back to the file (only when changed)
            self.assertEqual(F.save_linked(back), [])
            back.get("PARTICLE_FILTER", "PiP").title = "pi+"
            self.assertEqual(F.save_linked(back), [os.path.abspath(path)])
            objects, _, _ = F.read_selections(path)
            self.assertEqual([o.title for o in objects if o.name == "PiP"], ["pi+"])
            self.assertEqual([o.name for o in objects], ["Central", "PiP", "Eff"])   # Central: kept in the file
            # unlinked: copied into the workflow, or removed
            copy = F.read_rundatum_element(ET.fromstring(ET.tostring(element)), [], d)[0]
            self.assertEqual(copy.unlink(path, keep=True), {})
            self.assertEqual((copy.links, copy.get("PARTICLE_FILTER", "PiP").source), ([], ""))
            self.assertEqual(back.unlink(path, keep=False), {"PARTICLE_FILTER": ["PiP"], "EVENT_EFFICIENCY": ["Eff"]})
            self.assertIsNone(back.get("PARTICLE_FILTER", "PiP"))
            # imported: copies, replacing those of the same names (or not)
            library = F.FilterLibrary.with_defaults()
            library.add(F.FilterDef("EVENT_FILTER", "Central", "mine"))
            objects, _, _ = F.read_selections(path)
            self.assertEqual(library.import_objects(objects, {("PARTICLE_FILTER", "PiP")}), [])
            self.assertEqual(library.names("PARTICLE_FILTER"), ["PiP"])
            self.assertEqual(library.import_objects(objects), [("EVENT_FILTER", "Central"), ("PARTICLE_FILTER", "PiP")])
            self.assertEqual(library.get("PARTICLE_FILTER", "PiP").source, "")
            # a missing linked file: reported, still linked
            os.remove(path)
            back, warnings = F.read_rundatum_element(ET.fromstring(ET.tostring(element)), [], d)
            self.assertTrue(warnings and "cannot be read" in warnings[0])
            self.assertEqual(back.links, [os.path.abspath(path)])
            self.assertTrue(any("missing" in e for e in F.check_library(back)))

    def test_workflow(self):
        """A workflow linking a selection file: its tasks use the linked objects, and the file is read again when
        the workflow is loaded (a change of the file reaches the workflow, without warning)."""
        with tempfile.TemporaryDirectory() as d:
            shared = os.path.join(d, "selections.xml")
            F.write_selections(shared, self.objects())
            library = F.FilterLibrary.with_defaults()
            library.link(shared)
            gen, single = task("BasicEventGen", "Gen"), task("ParticleSingleAnalyzer", "Single")
            F.default_choices(gen, library, TEMPLATES)
            F.default_choices(single, library, TEMPLATES)
            F.choices(single)["PARTICLE_FILTER"] = ["PiP"]
            F.choices(single)["EVENT_FILTER"] = ["Central"]
            path = os.path.join(d, "workflow.xml")
            RunDatum.write_workflow(path, [gen, single], library, TEMPLATES)
            pip = F.FilterDef("PARTICLE_FILTER", "PiP", "changed", [F.Condition("PDG", F.VALUE, 211, 211)])
            F.write_selections(shared, [pip] + self.objects()[::2])
            tasks, back, warnings = RunDatum.load_workflow_with_filters(path, TEMPLATES)
            self.assertEqual([w for w in warnings if "defined differently" in w or "selection" in w.lower()], [])
            self.assertEqual(back.get("PARTICLE_FILTER", "PiP").title, "changed")
            self.assertEqual(F.choices(tasks[1])["PARTICLE_FILTER"], ["PiP"])


class TestMaps(unittest.TestCase):
    """The particle efficiencies and smearers read from a maps file."""

    def test_list(self):
        text = ("Some line of Datum\nMAP\tPARTICLE_EFFICIENCY\tEffPi\t211,-211\tEFFICIENCY=function\n"
                "MAP\tPARTICLE_SMEARER\tSmear\t\tPT=function, ETA=none\nMAP\tOTHER\tx\n")
        entries = F.parse_maps_list(text)
        self.assertEqual([(e.kind, e.name, e.species) for e in entries],
                         [("PARTICLE_EFFICIENCY", "EffPi", "211,-211"), ("PARTICLE_SMEARER", "Smear", "")])
        lib = library()
        removed = F.sync_maps(lib, entries)
        self.assertEqual(removed, {"PARTICLE_EFFICIENCY": ["Eff"], "PARTICLE_SMEARER": []})
        self.assertEqual((lib.names("PARTICLE_EFFICIENCY"), lib.names("PARTICLE_SMEARER")), (["EffPi"], ["Smear"]))
        with self.assertRaises(RuntimeError):
            F.list_maps("/no/such/Maps.datum")

    def test_modes_and_grids(self):
        lib = library()
        lib.add(F.FilterDef("PARTICLE_EFFICIENCY", "Eff2"))
        t = task("LegacySingleAnalyzer", "Single")
        F.choices(t).update({"EVENT_FILTER": ["MB", "Central"], "PARTICLE_FILTER": ["PiP", "PiM"]})
        kind = "PARTICLE_EFFICIENCY"
        F.set_maps_mode(t, kind, F.ONE_FOR_ALL, lib)
        self.assertEqual((F.choices(t)[kind], F.maps_mode(t, kind)), (["Eff"], F.ONE_FOR_ALL))
        F.set_maps_mode(t, kind, F.PER_FILTERS, lib)
        self.assertEqual(F.choices(t)[kind], ["Eff"] * 4)
        F.choices(t)[kind][1] = "Eff2"                                   # MB, PiM
        before = F.filter_grid(t)
        F.choices(t)["EVENT_FILTER"] = ["Central", "MB"]                 # rows swapped: the cells follow
        F.regrid_maps(t, before)
        self.assertEqual(F.choices(t)[kind], ["Eff", "Eff", "Eff", "Eff2"])
        before = F.filter_grid(t)
        F.choices(t)["PARTICLE_FILTER"] = ["PiM"]
        F.regrid_maps(t, before)
        self.assertEqual(F.choices(t)[kind], ["Eff", "Eff2"])
        self.assertEqual(F.check_maps_choices(t), [])
        F.choices(t)[kind] = ["Eff", "Eff", "Eff"]
        self.assertIn("one per event filter and particle filter (2)", F.check_maps_choices(t)[0])
        F.remove_maps_names(t, kind, ["Eff"], lib)                      # Eff2 left in the library
        lib.objects[kind] = [o for o in lib.objects[kind] if o.name != "Eff"]
        F.remove_maps_names(t, kind, ["Eff"], lib)
        self.assertEqual(F.choices(t)[kind], ["Eff2", "Eff2", "Eff2"])
        lib.objects[kind] = []
        F.remove_maps_names(t, kind, ["Eff2"], lib)
        self.assertNotIn(kind, F.choices(t))

    def test_old_parameters_ignored(self):
        """A workflow written with the parameters of an efficiency: they are ignored, with a warning."""
        lib = library()
        tasks = workflow()
        copies = F.prepared_for_writing(tasks, lib, TEMPLATES, RunDatum.Param, RunDatum.TaskConfig)
        creator = copies[0]
        sub = next(c for c in creator.children if c.cls == "Datum::ParticleEfficiencyCreator")
        F._set(sub, "PARTICLE_EFFICIENCY_0:pt_nbins", "int", "50", RunDatum.Param)
        library2, warnings = F.extract_choices(copies, TEMPLATES)
        self.assertTrue(any("read from the maps file now" in w for w in warnings))
        self.assertEqual(library2.get("PARTICLE_EFFICIENCY", "Eff").parameters, {})


class TestJetFluctuationTasks(unittest.TestCase):
    """The former JetFluctuationAnalyzer: removed, its settings of the underlying event given to JetAnalyzer."""

    def test_dropped_next_to_an_analyzer(self):
        P = RunDatum.Param
        it = RunDatum.TaskConfig("It", "Datum::EventIterator")
        jets = RunDatum.TaskConfig("JetAnalyzer", "Datum::JetAnalyzer", params=[P("UE:MODE", "string", "TRANSVERSE"),
                                                                           P("UE:ETA_MAX", "double", "0.9")])
        fluct = RunDatum.TaskConfig("Fluct", "Datum::JetFluctuationAnalyzer", known=False,
                                  params=[P("UE:MODE", "string", "TRANSVERSE_SHIFTED"), P("UE:ETA_MAX", "double", "0.8")])
        it.children = [jets, fluct]
        warnings = F.update_jet_fluctuation_tasks([it])
        self.assertEqual([t.name for t in it.children], ["JetAnalyzer"])
        self.assertEqual(jets.param("UE:MODE").value, "TRANSVERSE_SHIFTED")
        self.assertEqual(jets.param("UE:ETA_MAX").value, "0.8")
        self.assertEqual(len(warnings), 1)
        self.assertIn("dropped", warnings[0])

    def test_settings_of_the_analyzer_kept(self):
        P = RunDatum.Param
        jets = RunDatum.TaskConfig("J", "Datum::JetAnalyzer", params=[P("UE:ETA_MAX", "double", "0.9")])
        jets.param("UE:ETA_MAX").value = "0.7"            # changed from its default: kept
        fluct = RunDatum.TaskConfig("F", "Datum::JetFluctuationAnalyzer", params=[P("UE:ETA_MAX", "double", "0.8")])
        tasks = [jets, fluct]
        F.update_jet_fluctuation_tasks(tasks)
        self.assertEqual([t.name for t in tasks], ["J"])
        self.assertEqual(jets.param("UE:ETA_MAX").value, "0.7")

    def test_alone_becomes_an_analyzer(self):
        fluct = RunDatum.TaskConfig("F", "Datum::JetFluctuationAnalyzer", known=False)
        tasks = [fluct]
        warnings = F.update_jet_fluctuation_tasks(tasks)
        self.assertEqual(tasks[0].cls, "Datum::JetAnalyzer")
        self.assertIn("now a JetAnalyzer", warnings[0])
        self.assertTrue(F.is_fluctuation_class_warning(
            "Task F: class Datum::JetFluctuationAnalyzer is not in the current build (no template)"))


if __name__ == "__main__":
    unittest.main()
