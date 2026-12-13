#!/usr/bin/env python3
# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""
RunDatum.py -- graphical front end to compose, configure and run Datum jobs (workflows).

Usage (from anywhere; the script locates Datum from its own position):
    python3 RunDatum.py [workflow.xml]          # open the GUI (and load a workflow)
    python3 RunDatum.py --print-command FILE    # print the command that runs the workflow FILE and exit (no GUI)
    python3 RunDatum.py --check FILE            # load FILE, check its values against the templates and exit (no GUI)
    python3 RunDatum.py --subsamples FILE [DIR] # write the sub-samples of FILE in DIR, print how to run them (no GUI)
    python3 RunDatum.py --combine FILE [DIR]    # combine the sub-samples of DIR (e.g. run on a cluster) (no GUI)

The window has four parts, from top to bottom:
  * a toolbar: Run (the stage shown), Run all stages, Save workflow, Load workflow, Clear workflow (a new, empty
    workflow), Save log, Clear log, Kill and Exit;
  * the workflow editor: the tasks available in the current build (left), the workflow (right), and between them two
    arrow buttons. The right arrow appends the tasks selected on the left to the workflow (a task can be added several
    times, each copy with its own parameters); the left arrow removes the tasks selected in the workflow. The buttons
    under the workflow reorder the tasks and nest them: a nested task is a subtask of the task above it (e.g. the
    event generator and the analyzers inside an EventIterator, which executes them for every event);
  * the filters (RunDatumFiltersGui.py): the filters, efficiencies and smearers of the workflow, created by the task
    FilterCreator (written first in the workflow file, with one subtask per kind) and used by the tasks by name. One
    tab per kind (event and particle filters, event efficiencies and smearers, events, particle databases), the number
    of objects of that kind, and for each its name and title and its conditions (a range, two ranges, a value or a flag
    of one quantity) or parameters. The particle efficiencies and smearers are not defined here: they are made and
    edited in DatumGui (Detector Maps) and saved in a maps file, which the tab Detector maps names (RunDatum lists its
    objects with bin/Datum --maps-list); each task then uses none, one for all particles, or one per event filter and
    particle filter;
  * the tasks: one line per task of the workflow, in run order, with the filters it uses, the number of its
    histogram folders and its first problem. Above it, the buttons of the stages of the workflow (Event Processing,
    Derived Histos, Balance Fct) choose the stage shown in the workflow editor, and the files of its job. Double-clicking
    a task (here or in the workflow) opens its window (RunDatumTaskDialog.py): General (name, report level, the filters, corrections, events and particle
    databases it uses, parameters) and Histograms (for each list of folders: use, creation, import, export; a used
    list has one folder per combination of the event and particle filters; prefix of the folder names, same binning
    for all folders or binning folder by folder). Booleans have a true/false menu, integers and reals fields that only accept numbers;
  * the output of Datum, which can be saved to a log file.

Available tasks: the XML templates written by "bin/Datum --xml-templates" (one file per task class, listing every
parameter with its default value and type, see Datum::Task::exportXmlTemplates()). They are kept in <Datum>/DB/Templates
and regenerated automatically when bin/Datum or the libraries are newer than them (or with the Refresh button). The folder
then holds exactly the task classes of the last build: templates of classes no longer built are removed. The base class
Task is not offered (only the stage wrappers, Workflow, DerivedHistos and BalanceFct, are Tasks). The catalog of the
functions of Datum (bin/Datum --function-catalog, DB/FunctionCatalog.xml) is written at the same time.

Stages: a workflow has up to three stages, each run by its own Datum job, one after the other: Event Processing
(generators, analyzers filling their histograms event by event), Derived Histos (the calculators of the derived
histograms, reading the output file of event processing; made from its analyzers the first time the stage is shown)
and Balance Fct (the tasks computing balance functions: offered for workflows that have such tasks; adding one puts it
in this stage). The stages are kept together: showing or adding one does not remove the others.

Workflow files: a Datum configuration file (root element Datum, TASK elements, see Task.hpp) with a TASK element per stage
that has tasks (attribute stage: EventProcessing, DerivedHistos, BalanceFct), the task Datum runs for that stage, holding
its tasks (FilterCreator first) and the files of its job (JOB group). That task is named Workflow for event processing
(as in the files written before the stages, which are read as event processing, or as derived histograms when all their
analysis tasks are calculators), DerivedHistos and BalanceFct for the others. Run uses the file last saved, or, when the
workflow was changed since (or never saved), a temporary file. The job of a stage is run as:
    <Datum>/bin/Datum <task of the stage> <directory of the file>/ <file name> <output directory>/
in the output directory, with the environment of SetupDatum.sh (taken from BuildDatum.py's settings). The job writes the
histograms of all its tasks to one output file in that directory (Output file; by default Workflow.datum): a folder per
task, holding a folder per combination of event and particle filters with its histograms and derived histograms. A
derived run reads the histograms it imports from its input file (Input file: the output file of the fill run).

Sub-samples (RunDatumSubSamples.py): the row under the files of the job runs the workflow as N independent sub-samples
(each with its own seeds, in <output>/sub_000, ...), here (several at once) or on a Slurm cluster (job array submitted
over ssh), and combines them with Datum::SubSampleStatCalculator: the sub-sample average with the uncertainty of the mean,
or the delete-one jackknife (on the outputs of a stage, or through the later stages, run on each replica). Run all
stages then runs the sub-samples; Combine combines those of the output directory. The settings are saved in the
workflow file.

Filters (RunDatumFilters.py): the event and particle filters, efficiencies and smearers of a workflow form a library
shared by its tasks; each task chooses its objects by name, and the analyzers get one histogram folder per combination
of their filters. write_workflow() writes their keys in the tasks (the first task using an object defines it) and the
library in a RUNDATUM element next to the TASK element; load_workflow_with_filters() reads them back, also from files
without RUNDATUM element.

The settings are saved in <Datum>/.RunDatum.json (those of RunCAP.py, .RunCAP.json, are read when it does not exist). Requires Python 3.7+ with tkinter (on macOS with Homebrew Python:
brew install python-tk).
"""

import copy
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
import tempfile
import threading
import time
import xml.etree.ElementTree as ET

import RunDatumFilters as filters
import RunDatumSubSamples as subsamples

DATUM_DIR = os.path.dirname(os.path.abspath(__file__))
BIN_DIR = os.path.join(DATUM_DIR, "bin")
DATUM_EXE = os.path.join(BIN_DIR, "Datum")
if not os.path.exists(DATUM_EXE) and os.path.exists(os.path.join(BIN_DIR, "CAP")):
    DATUM_EXE = os.path.join(BIN_DIR, "CAP")      # built before the program was named Datum
TEMPLATES_DIR = os.path.join(DATUM_DIR, "DB", "Templates")
TEMPLATES_STAMP = os.path.join(TEMPLATES_DIR, ".generated")
TEMPLATES_STAGING = os.path.join(TEMPLATES_DIR, ".new")     # bin/Datum writes the templates here first
SETTINGS_FILE = os.path.join(DATUM_DIR, ".RunDatum.json")
LEGACY_SETTINGS_FILE = os.path.join(DATUM_DIR, ".RunCAP.json")     # of RunCAP.py, read if the new one does not exist

#: Report levels of a task (Datum::Object).
SEVERITIES = ["TRACE", "DEBUG0", "DEBUG1", "DEBUG2", "INFO", "WARNING", "ERROR", "FATAL"]
#: Parameter types (Datum::Property::typeName()) and their aliases.
TYPE_ALIASES = {"bool": "bool", "boolean": "bool", "int": "int", "integer": "int", "long": "long",
                "double": "double", "float": "double", "real": "double", "string": "string", "text": "string"}
#: Name and class of the task wrapping a workflow of several top-level tasks.
WRAPPER_NAME, WRAPPER_CLASS = "Workflow", "Datum::Task"
#: Stages of a workflow, run one after the other by separate Datum jobs: event processing (generators, analyzers filling
#: histograms event by event), derived histograms (calculators computing them from the histograms of the first stage)
#: and balance functions (computed from the derived histograms). A workflow file holds a TASK element per stage that has
#: tasks (attribute stage, the name of the stage); Datum runs one of them (its name is the first argument of bin/Datum).
EVENTS, DERIVED, BF = "EventProcessing", "DerivedHistos", "BalanceFct"
STAGES = (EVENTS, DERIVED, BF)
#: Titles of the stages (the buttons of RunDatum.py).
STAGE_TITLES = {EVENTS: "Event Processing", DERIVED: "Derived Histos", BF: "Balance Fct"}
#: names of the stages on the Run buttons and on the tabs of the workflow editor
STAGE_SHORT = {EVENTS: "Basic", DERIVED: "Derived", BF: "BF"}
STAGE_TAB_TITLES = {EVENTS: "Basic", DERIVED: "Derived", BF: "Balance functions"}
#: Name of the task Datum runs for a stage of several tasks (the stage of event processing keeps the name of the earlier
#: single-stage files, Workflow).
STAGE_ROOTS = {EVENTS: WRAPPER_NAME, DERIVED: DERIVED, BF: BF}
#: Classes of the tasks computing balance functions (they belong to the stage BF).
BF_CLASS = re.compile(r"(?:Bf|BF)Calculator$")

INT_PARTIAL = re.compile(r"[+-]?\d*")
FLOAT_PARTIAL = re.compile(r"[+-]?\d*\.?\d*([eE][+-]?\d*)?")
INT_FULL = re.compile(r"[+-]?\d+")
NAME_FULL = re.compile(r"[A-Za-z_][A-Za-z0-9_.-]*")
TRUE_WORDS = ("1", "TRUE", "YES", "ON")
FALSE_WORDS = ("0", "FALSE", "NO", "OFF")


# ------------------------------------------------------------------------------------------------------------------
# Model (no GUI: usable and testable without tkinter)
# ------------------------------------------------------------------------------------------------------------------

class Param:
    """A task parameter: key relative to the task (groups joined with ':'), type, value, description."""

    def __init__(self, key, ptype, value, description=""):
        self.key = key
        self.type = TYPE_ALIASES.get((ptype or "string").lower(), "string")
        self.value = normalize_value(self.type, value)
        self.default = self.value
        self.description = description or ""

    def __getstate__(self):
        """State copied (copy.deepcopy, TaskConfig.clone()): without the links to widgets (widget_var, set by the
        window of the task), which cannot be copied."""
        return {k: v for k, v in self.__dict__.items() if not k.startswith("widget_")}


class TaskConfig:
    """A task of the workflow: name (unique), class, report level, parameters, subtasks (used on load/save only)."""

    def __init__(self, name, cls, severity="INFO", params=None, known=True, pthat_binning=False):
        self.name = name
        self.cls = cls
        self.severity = severity or "INFO"
        self.params = params or []
        self.children = []
        self.known = known       # False if the class is not among the templates (not in the current build)
        # True for the generators that produce events in pT-hat bins weighted by their cross sections (attribute
        # ptHatBinning of the template, see Datum::Task::hasWeightedPtHatBinning()): the sub-samples offer pT-hat bins
        self.pthat_binning = pthat_binning
        self.enabled = True      # a task of a later stage switched off: kept in the workflow, not run
    def clone(self):
        c = copy.deepcopy(self)
        c.children = []
        return c

    def param(self, key):
        for p in self.params:
            if p.key == key:
                return p
        return None


def normalize_class(cls):
    """Class name with the namespace of Datum: CAP::X, as written in the files of CAP (before Datum 1.0), is Datum::X."""
    return "Datum::" + cls[5:] if cls and cls.startswith("CAP::") else cls


def short_class_name(cls):
    """Class name without namespace, as in Datum::Task::xmlTemplateName() (e.g. Datum::PtPtAnalyzer -> PtPtAnalyzer)."""
    s = normalize_class(cls).replace("Datum::", "").replace("::", "_").replace("<", "_").replace(",", "_")
    return s.replace(">", "").replace(" ", "")


def normalize_value(ptype, value):
    value = "" if value is None else str(value).strip()
    if ptype == "bool":
        if value.upper() in TRUE_WORDS:
            return "true"
        if value.upper() in FALSE_WORDS:
            return "false"
    return value


def valid_value(ptype, text):
    """True if text is a complete value of the given type."""
    if ptype == "bool":
        return text in ("true", "false")
    if ptype in ("int", "long"):
        if not INT_FULL.fullmatch(text):
            return False
        limit = 2 ** 31 if ptype == "int" else 2 ** 63
        return -limit <= int(text) < limit
    if ptype == "double":
        try:
            float(text)
            return text.strip() != "" and "_" not in text and text.lower().lstrip("+-") not in ("nan", "inf", "infinity")
        except ValueError:
            return False
    return True


def partial_value(ptype, text):
    """True if text can be the beginning of a value of the given type (validation while typing)."""
    if ptype in ("int", "long"):
        return INT_PARTIAL.fullmatch(text) is not None
    if ptype == "double":
        return FLOAT_PARTIAL.fullmatch(text) is not None
    return True


def read_parameters(element, prefix=""):
    """Parameters of a TASK (or GROUP) element: PARAMETER children, and GROUP children recursively."""
    params = []
    for child in element:
        if child.tag == "PARAMETER":
            key = prefix + child.get("name", "")
            params.append(Param(key, child.get("type", "string"), child.text, child.get("description", "")))
        elif child.tag == "GROUP":
            params += read_parameters(child, prefix + child.get("name", "") + ":")
    return params


#: Classes producing events in pT-hat bins, for the templates written before the attribute ptHatBinning
PTHAT_BINNING_BEFORE = ("PythiaEventGenerator",)


def load_templates(directory=TEMPLATES_DIR):
    """Templates of the task classes: {class name: TaskConfig with the default parameters}."""
    templates = {}
    for path in sorted(glob.glob(os.path.join(directory, "*.xml"))):
        try:
            root = ET.parse(path).getroot()
        except (ET.ParseError, OSError):
            continue
        for element in root.iter("TASK"):
            cls = normalize_class(element.get("class"))
            if not cls:
                continue
            binning = element.get("ptHatBinning")
            binning = (binning.strip().lower() in ("1", "true", "yes", "on") if binning is not None
                       else short_class_name(cls) in PTHAT_BINNING_BEFORE)
            templates[cls] = TaskConfig(short_class_name(cls), cls, (element.get("severity") or "INFO").upper(),
                                        read_parameters(element), pthat_binning=binning)
            break
    return templates


def unique_name(base, used):
    """base, or base_2, base_3, ... : the first one not in used."""
    if base not in used:
        return base
    k = 2
    while "%s_%d" % (base, k) in used:
        k += 1
    return "%s_%d" % (base, k)


def new_task(cls, templates, used_names):
    """New task of class cls with the default parameters, named after its class (made unique)."""
    t = templates[cls].clone()
    t.name = unique_name(t.name, used_names)
    return t


def task_from_element(element, templates, warnings):
    """TaskConfig (with subtasks) from a TASK element: template defaults updated with the values of the element."""
    cls = normalize_class(element.get("class", ""))
    name = element.get("name", "") or short_class_name(cls)
    if cls in templates:
        t = templates[cls].clone()
        t.name = name
    elif cls == WRAPPER_CLASS:
        t = TaskConfig(name, cls)
    else:
        t = TaskConfig(name, cls, known=False)
        warnings.append("Task %s: class %s is not in the current build (no template); its parameters are kept as read."
                        % (name, cls or "?"))
    if element.get("severity"):
        t.severity = element.get("severity").upper()
    groups = {p.key.split(":")[0] for p in t.params}
    unused = []                  # groups of the filters, corrections and databases that the class does not have
    for p in read_parameters(element):
        if filters.OBSOLETE_KEY.match(p.key) or filters.JOB_KEY.match(p.key):
            continue            # keys of earlier versions; files of the job (see load_workflow_with_filters())
        group = p.key.split(":")[0]
        if t.known and cls in templates and group in filters.CHOICE_KINDS and group not in groups:
            if group not in unused:     # e.g. the corrections of an analyzer, kept by its calculator in older files
                unused.append(group)
            continue
        existing = t.param(p.key)
        if existing is None:
            if t.known and not filters.MANAGED_KEY.match(p.key):
                warnings.append("Task %s: parameter %s is not defined by class %s (kept)." % (name, p.key, cls))
            t.params.append(p)
        else:
            existing.value = normalize_value(existing.type, p.value)
    if unused:
        warnings.append("Task %s: the keys of %s were dropped (class %s does not use them; saving the workflow removes "
                        "them from the file)." % (name, ", ".join(unused), cls))
    for child in element.findall("TASK"):
        t.children.append(task_from_element(child, templates, warnings))
    return t


def is_bf_task(task):
    """Whether a task computes balance functions (stage BF)."""
    return bool(BF_CLASS.search(task.cls))


def _stage_elements(path):
    """The TASK elements of a workflow file by stage: {stage: [elements]}. A TASK element of the root names its stage
    (attribute stage, or its name DerivedHistos or BalanceFct); the others are those of event processing (files written
    before the stages). Raises ValueError for invalid files."""
    try:
        root = ET.parse(path).getroot()
    except ET.ParseError as e:
        raise ValueError("%s is not a valid XML file: %s" % (path, e))
    elements = [root] if root.tag == "TASK" else root.findall("TASK")
    if not elements:
        raise ValueError("%s contains no TASK element." % path)
    by_stage = {}
    for e in elements:
        stage = e.get("stage") or (e.get("name") if e.get("name") in (DERIVED, BF) else EVENTS)
        if stage not in STAGES:
            raise ValueError("%s: unknown stage '%s' of task %s (%s)." % (path, stage, e.get("name", "?"),
                                                                         ", ".join(STAGES)))
        by_stage.setdefault(stage, []).append(e)
    return by_stage


def _unwrapped(tasks, stage):
    """The tasks of a stage: those held by the task Datum runs for the stage (STAGE_ROOTS), if it only holds them."""
    if (len(tasks) == 1 and tasks[0].name == STAGE_ROOTS[stage] and tasks[0].cls == WRAPPER_CLASS
            and not any(p.value != p.default for p in tasks[0].params)):
        return tasks[0].children
    return tasks


def load_stages(path, templates):
    """Top-level tasks (with subtasks) of each stage of a workflow file: {stage: tasks}, warnings. A file of one stage
    written before the stages whose analysis tasks all compute derived histograms (a derived run) is read as the stage
    DERIVED. Raises ValueError for invalid files."""
    warnings = []
    stages = {}
    for stage, elements in _stage_elements(path).items():
        tasks = [task_from_element(e, templates, warnings) for e in elements]
        stages[stage] = _unwrapped(tasks, stage)
    if list(stages) == [EVENTS] and not any(e.get("stage") for e in _stage_elements(path)[EVENTS]):
        analyses = [t for t in all_tasks(stages[EVENTS]) if filters.histogram_layout(t, templates)]
        if analyses and all(filters.is_calculator(t, templates) for t in analyses):
            stages = {DERIVED: stages[EVENTS]}
    return stages, warnings


def load_workflow(path, templates):
    """Top-level tasks (with subtasks) of a workflow file (those of its first stage), and warnings. Raises ValueError
    for invalid files."""
    stages, warnings = load_stages(path, templates)
    return next(stages[s] for s in STAGES if s in stages), warnings


def all_tasks(tasks):
    for t in tasks:
        yield t
        yield from all_tasks(t.children)


def task_to_element(t):
    element = ET.Element("TASK", {"name": t.name, "class": t.cls, "severity": t.severity})
    groups = {}
    for p in t.params:
        parts = p.key.split(":")
        parent, path = element, ""
        for g in parts[:-1]:
            path += g + ":"
            if path not in groups:
                groups[path] = ET.SubElement(parent, "GROUP", {"name": g})
            parent = groups[path]
        attributes = {"name": parts[-1], "type": p.type}
        if p.description:
            attributes["description"] = p.description
        ET.SubElement(parent, "PARAMETER", attributes).text = p.value
    for c in t.children:
        element.append(task_to_element(c))
    return element


def root_task(tasks, name=WRAPPER_NAME):
    """The task run by Datum: the single top-level task, or a wrapper (named name) holding the top-level tasks."""
    if len(tasks) == 1 and name == WRAPPER_NAME:
        return tasks[0]
    wrapper = TaskConfig(name, WRAPPER_CLASS, "INFO")
    wrapper.children = list(tasks)
    return wrapper


def run_root_name(tasks, library, templates, stage=EVENTS):
    """Name of the task Datum runs for a stage of a workflow written with its library: the root of the tasks written
    (FilterCreator first, so the wrapper of the top-level tasks), as write_stages() names it."""
    if library is None:
        return root_task(tasks, STAGE_ROOTS[stage]).name
    return root_task(filters.prepared_for_writing(tasks, library, templates, Param, TaskConfig), STAGE_ROOTS[stage]).name


def _indent(element, level=0):
    pad = "\n" + "  " * level
    if len(element):
        if not (element.text or "").strip():
            element.text = pad + "  "
        for child in element:
            _indent(child, level + 1)
        if not (child.tail or "").strip():
            child.tail = pad
    if level and not (element.tail or "").strip():
        element.tail = pad


def new_job():
    """Files of the job of a stage, not named yet: {name: ""} for RunDatumFilters.JOB_SETTINGS."""
    return {name: "" for name in filters.JOB_SETTINGS}


#: start of the note listing the calculators of the later stages brought in line with event processing on loading
SYNC_NOTE = "The calculators of the later stages now follow the analyzers of Event Processing"


#: quantum numbers of a particle filter that change sign for the antiparticle
CONJUGATED = ("PDG", "CHARGE", "BARYON", "STRANGE", "CHARM")


def _conjugate_signature(definition, conjugate):
    """What a particle filter selects (its conditions), with the quantum numbers of the antiparticle if conjugate."""
    out = []
    for c in definition.conditions:
        subtype, selection, form, values = c.significant()
        if conjugate and subtype in CONJUGATED and form == filters.VALUE:
            values = tuple(-v for v in values)
        out.append(repr((subtype, selection, form, values)))
    return sorted(out)


def _particle_first(definition):
    """Whether a filter selects the particle (rather than the antiparticle): its first quantum number is positive."""
    for name in CONJUGATED:
        for c in definition.conditions:
            if c.subtype == name and c.form == filters.VALUE and c.minimum != 0:
                return c.minimum > 0
    return True


def bf_species(names, library):
    """Species of balance functions among particle filters (names, in order): the pairs of a particle filter and the
    filter of its antiparticle (same conditions, quantum numbers of opposite signs: PDG code, charge, baryon number,
    strangeness, charm), particle first, e.g. "PiP/PiM, KP/KM, PP/PM". Self-conjugate filters (all particles,
    neutral pions) are no species. The balance functions are computed for every ordered pair of species."""
    definitions = {n: library.get("PARTICLE_FILTER", n) for n in names}
    species, used = [], set()
    for i, a in enumerate(names):
        da = definitions[a]
        if a in used or da is None or _conjugate_signature(da, True) == _conjugate_signature(da, False):
            continue
        for b in names[i + 1:]:
            db = definitions[b]
            if b in used or db is None:
                continue
            if _conjugate_signature(da, True) == _conjugate_signature(db, False):
                species.append((a, b) if _particle_first(da) else (b, a))
                used.update((a, b))
                break
    return ", ".join("%s/%s" % p for p in species)


def bf_calculator_class(cls):
    """Class of the task computing the balance functions of an analyzer (Datum::XAnalyzer -> Datum::XBFCalculator)."""
    return cls[:-len("Analyzer")] + "BFCalculator" if cls.endswith("Analyzer") else None


def _is_binning_key(key):
    """Parameters of the histograms of a task copied from its analyzer (not the use/creation/import of the lists)."""
    return key.startswith("HISTOGRAM") and key.split(":")[-1] not in filters.FOLDER_LIST_SETTINGS


def _state(task):
    """What a calculator takes from its analyzer: filters, histogram options, binning parameters, species."""
    options = getattr(task, "histograms", None)
    binning = None if options is None else (options.same_binning, sorted((k, sorted(v.items()))
                                                                       for k, v in options.binning.items()))
    species = task.param("SPECIES")
    return (sorted((k, list(v)) for k, v in filters.choices(task).items()), binning,
            sorted((p.key, p.value) for p in task.params if _is_binning_key(p.key)),
            species.value if species is not None else None)


#: the filters a calculator may use a subset of (the others are those of its analyzer)
SUBSET_KINDS = ("EVENT_FILTER", "PARTICLE_FILTER")


def _follow_analyzer(task, analyzer, templates, library):
    """Give a calculator (derived histograms, balance functions) the histogram options and binning of its analyzer
    (it reads and completes the folders the analyzer writes) and its filters: all of them while the calculator uses
    all of them (as when it was made, or at the last sync), otherwise the subset it uses, of those still used by the
    analyzer. The species of a balance-function calculator follow the particle filters too, unless they were set by
    hand. Returns whether the calculator changed."""
    before = _state(task)
    kinds = filters.task_kinds(task, templates)
    mine, theirs = filters.choices(task), filters.choices(analyzer)
    snapshot = getattr(task, "_analyzer_filters", None)
    following = ({k: list(mine.get(k, [])) for k in SUBSET_KINDS} == (snapshot if snapshot is not None else
                 {k: list(theirs.get(k, [])) for k in SUBSET_KINDS}))
    chosen = {}
    for k, names in theirs.items():
        if k not in kinds:
            continue
        if k in SUBSET_KINDS and not following:
            subset = [n for n in names if n in mine.get(k, [])]
            chosen[k] = subset or list(names)
        else:
            chosen[k] = list(names)
    task.filters = chosen
    task._analyzer_filters = {k: list(theirs.get(k, [])) for k in SUBSET_KINDS}
    if getattr(analyzer, "histograms", None) is not None:
        task.histograms = copy.deepcopy(analyzer.histograms)
    values = {p.key: p.value for p in analyzer.params if _is_binning_key(p.key)}
    for p in task.params:
        if p.key in values:
            p.value = values[p.key]
    species = task.param("SPECIES")
    if species is not None and library is not None:
        automatic = bf_species(chosen.get("PARTICLE_FILTER", []), library)
        previous = getattr(task, "_automatic_species", None)
        if species.value in ("", "NONE", previous) or previous is None and not species.value:
            species.value = automatic
        task._automatic_species = automatic
    return _state(task) != before


def bf_calculator(analyzer, templates, library):
    """Task computing the balance functions of a pair analyzer: its BF calculator class, named <analyzer>BF, reading
    the folders of the analyzer (SOURCE_TASK), with its filters, histogram options and binning, and all the species of
    its particle filters (bf_species()); None if the class has no BF calculator or the filters hold no species."""
    template = templates.get(bf_calculator_class(analyzer.cls) or "")
    if template is None or library is None:
        return None
    task = template.clone()
    task.name = analyzer.name + "BF"
    source = task.param("SOURCE_TASK")
    if source is not None:
        source.value = analyzer.name
    filters.set_histogram_mode(task, templates, filters.DERIVED)
    if task.param("EVENT:USE") is not None:
        task.param("EVENT:USE").value = "false"
    _follow_analyzer(task, analyzer, templates, library)
    species = task.param("SPECIES")
    if species is None or not species.value:
        return None
    return task


def source_of(task):
    """The analyzer whose folders a calculator reads (SOURCE_TASK), or None."""
    p = task.param("SOURCE_TASK")
    return p.value if p is not None and p.value not in ("", "NONE") else None


def runnable(stages):
    """The stages that run (that have tasks switched on), in order."""
    return [s for s in STAGES if any(is_enabled(t) for t in stages.get(s) or [])]


def enabled_stages(stages):
    """{stage: top-level tasks switched on}: what Datum runs."""
    return {s: [t for t in stages.get(s) or [] if is_enabled(t)] for s in STAGES}


def is_enabled(task):
    """Whether a task of a later stage is run (a task switched off stays in the workflow, and is not run)."""
    return getattr(task, "enabled", True)


def sync_stages(stages, templates, library=None):
    """Set up and keep the later stages ({stage: top-level tasks}, changed in place) from the analyzers of event
    processing: every analyzer gets its calculator of derived histograms and, for a pair analysis whose particle
    filters hold particle/antiparticle pairs, its calculator of balance functions (all the species); the calculators
    whose analyzer is no longer in event processing are removed. A calculator switched off (is_enabled()) is kept as
    it is, and not made again. The calculators take the histogram options and binning of their analyzer, and its
    filters, or the subset of them they use (_follow_analyzer()). The other tasks of the later stages are kept.
    Returns the changes made, as texts."""
    events = stages.get(EVENTS) or []
    changes = []
    analyzers = {t.name: t for t in all_tasks(events)}
    for stage in (DERIVED, BF):
        stages.setdefault(stage, [])
    if not events:
        return changes          # later stages run alone (histograms of a production made elsewhere): kept as they are
    # the calculators of analyzers no longer in event processing
    for stage in (DERIVED, BF):
        kept = []
        for t in stages[stage]:
            source = source_of(t)
            auto = (t.cls.endswith("DerivedCalculator") if stage == DERIVED else is_bf_task(t))
            if source is not None and source not in analyzers and auto and filters.is_calculator(t, templates):
                changes.append("%s: removed %s (%s is no longer in %s)" % (STAGE_TITLES[stage], t.name, source,
                                                                            STAGE_TITLES[EVENTS]))
                continue
            kept.append(t)
        stages[stage][:] = kept
    # the calculators of the analyzers that have none
    wanted = {}
    for c in filters.derived_workflow(events, templates, TaskConfig):
        source = c.param("SOURCE_TASK")
        if source is not None and filters.is_calculator(c, templates):
            wanted[source.value] = c
    present = {source_of(t) for t in all_tasks(stages[DERIVED])}
    for source, calculator in wanted.items():
        if source not in present:
            stages[DERIVED].append(calculator)
            calculator._analyzer_filters = None
            changes.append("%s: added %s" % (STAGE_TITLES[DERIVED], calculator.name))
    present = {source_of(t) for t in all_tasks(stages[BF])}
    for name, analyzer in analyzers.items():
        if name in present or bf_calculator_class(analyzer.cls) not in templates:
            continue
        task = bf_calculator(analyzer, templates, library)
        if task is not None:
            stages[BF].append(task)
            changes.append("%s: added %s (species %s)" % (STAGE_TITLES[BF], task.name, task.param("SPECIES").value))
    # the calculators follow their analyzer
    for stage in (DERIVED, BF):
        for t in all_tasks(stages[stage]):
            source = source_of(t)
            if source in analyzers and analyzers[source] is not t and \
                    _follow_analyzer(t, analyzers[source], templates, library):
                changes.append("%s: %s follows %s" % (STAGE_TITLES[stage], t.name, source))
    return changes


#: the output file of a later stage: <stem of the output file of the first stage><suffix>.datum
STAGE_OUTPUT_SUFFIXES = {DERIVED: "Derived", BF: "BF"}
#: start of the note listing the files of the jobs aligned when a workflow is loaded
CHAIN_NOTE = "The files of the later stages now follow the output file of the first stage"


def chain_jobs(stages, jobs, first_output=""):
    """Align the files of the jobs of the stages ({stage: top-level tasks}, {stage: job}), so that the user names one
    file only: the output file of the first stage that has tasks (event processing). Each later stage with tasks reads
    the output file of the stage before it (INPUT_FILE) and writes <stem><suffix>.datum (OUTPUT_FILE, suffixes
    STAGE_OUTPUT_SUFFIXES); e.g. SinglePair.datum -> SinglePairDerived.datum -> SinglePairBF.datum. A stage with an
    input directory (INPUT_PATH: histograms of a production made elsewhere) keeps the files it names, and the stages
    after it read its output file. first_output: the output file of the first stage when it names none (the file Datum
    writes by default). Returns the changes made, as texts (empty: the files were aligned already)."""
    present = runnable(stages)
    changes = []
    if not present:
        return changes
    head = jobs.setdefault(present[0], new_job())
    previous = (head.get("OUTPUT_FILE") or "").strip() or first_output
    if not previous:
        return changes
    stem = subsamples.datum_stem(previous)
    extension = subsamples.datum_file_name(previous)[len(stem):]
    for stage in present[1:]:
        job = jobs.setdefault(stage, new_job())
        if (job.get("INPUT_PATH") or "").strip():           # a production made elsewhere: its own files
            previous = (job.get("OUTPUT_FILE") or "").strip() or previous
            continue
        wanted = {"INPUT_FILE": previous, "OUTPUT_FILE": stem + STAGE_OUTPUT_SUFFIXES[stage] + extension}
        for name, value in wanted.items():
            if (job.get(name) or "") != value:
                changes.append("%s %s: %s \u2192 %s" % (STAGE_TITLES[stage], name.replace("_", " ").lower(),
                                                       job.get(name) or "(none)", value))
                job[name] = value
        previous = wanted["OUTPUT_FILE"]
    return changes


def default_output(stages, library, templates):
    """The output file Datum writes for the first stage with tasks when it names none (<task it runs>.datum)."""
    first = next((s for s in STAGES if stages.get(s)), None)
    if first is None:
        return ""
    return run_root_name(stages[first], library, templates, first) + subsamples.DATUM_EXTENSION


def load_stages_with_filters(path, templates):
    """Top-level tasks of each stage of a workflow file with their filters (RunDatumFilters): the library of filters,
    efficiencies and smearers shared by the stages (from the RUNDATUM element of the file, if any, and the objects
    defined by the tasks), the choices of the tasks (task.filters) and their histogram options (task.histograms); the
    keys of these objects are removed from the parameters of the tasks (write_stages() writes them again), and the
    files of the job of each stage (the JOB keys of the task Datum runs for it). Returns {stage: tasks}, library,
    {stage: job}, warnings."""
    stages, warnings = load_stages(path, templates)
    root = ET.parse(path).getroot()
    elements = _stage_elements(path)
    if list(stages) == [DERIVED] and DERIVED not in elements:          # a derived run written before the stages
        elements = {DERIVED: elements[EVENTS]}
    jobs = {stage: new_job() for stage in STAGES}
    for stage, tops in elements.items():
        if len(tops) == 1:
            jobs[stage].update({p.key[len("JOB:"):]: p.value for p in read_parameters(tops[0])
                                if filters.JOB_KEY.match(p.key)})
    element = filters.find_rundatum_element(root)
    off = {}                 # stage -> names of the tasks switched off (RUNDATUM/SKIPPED)
    for holder in (element.findall("SKIPPED") if element is not None else []):
        stage = holder.get("stage", "")
        if stage not in STAGES:
            continue
        tasks = [task_from_element(e, templates, warnings) for e in holder.findall("TASK")]
        stages.setdefault(stage, []).extend(tasks)
        off.setdefault(stage, set()).update(t.name for t in tasks)
    everything = [t for s in STAGES for t in stages.get(s, [])]
    library = None
    if element is not None:
        library, more = filters.read_rundatum_element(element, everything, os.path.dirname(os.path.abspath(path)))
        warnings += more
        first = next(s for s in STAGES if s in stages)
        for name, value in library.job.items():           # files of the job written before the stages
            if value and not jobs[first].get(name):
                jobs[first][name] = value
    more = []
    lists = []
    for stage in STAGES:
        if stage not in stages:
            continue
        tasks = stages[stage]
        lists += filters.update_jet_fluctuation_tasks(tasks)
        library, extra = filters.extract_choices(tasks, templates, library)
        more += extra
        tasks = filters.remove_creator(tasks, library)
        more += filters.update_event_settings(tasks, templates)
        more += filters.update_writer_events(tasks, library)
        more += filters.update_iterator_events(tasks, templates)
        lists += filters.update_histogram_lists(tasks, templates)
        lists += filters.update_jet_settings(tasks, library, templates)
        stages[stage] = tasks
    more += filters.update_database_files(library)
    if lists:                              # the keys moved: no warning of their own
        warnings = [w for w in warnings
                    if not filters.is_numbered_list_warning(w) and not filters.is_old_jet_key_warning(w)
                    and not filters.is_fluctuation_class_warning(w)]
    for stage, names in off.items():
        for t in stages.get(stage, []):
            if t.name in names:
                t.enabled = False
    library.job = jobs[next(s for s in STAGES if s in stages)]
    synced = sync_stages(stages, templates, library)
    if synced:
        more.append(SYNC_NOTE + ": " + "; ".join(synced) + " (save the workflow to keep them).")
    chained = chain_jobs(stages, jobs, default_output(stages, library, templates))
    if chained:
        more.append(CHAIN_NOTE + ": " + "; ".join(chained) + " (save the workflow to keep them).")
    return stages, library, jobs, warnings + more + lists


def load_workflow_with_filters(path, templates):
    """Top-level tasks of the first stage of a workflow file with their filters (see load_stages_with_filters()); the
    library holds the files of the job of that stage. Returns tasks, library, warnings."""
    stages, library, jobs, warnings = load_stages_with_filters(path, templates)
    return next(stages[s] for s in STAGES if s in stages), library, warnings


def write_workflow(path, tasks, library=None, templates=None):
    """Write a workflow of one stage (event processing) to path (see write_stages()). Returns the name of the task to
    run."""
    jobs = {EVENTS: library.job} if library is not None else None
    return write_stages(path, {EVENTS: tasks}, library, templates, jobs)[EVENTS]


def write_stages(path, stages, library=None, templates=None, jobs=None, extra=None):
    """Write the stages of a workflow ({stage: top-level tasks}; stages without tasks are left out) to path: a TASK
    element per stage, the task Datum runs for it (attribute stage), with the files of its job (jobs[stage]: keys JOB:...
    of that task). With a library (RunDatumFilters.FilterLibrary), the keys of the filters, efficiencies, smearers and
    histogram folders chosen by the tasks are written in their parameters (the tasks are unchanged), FilterCreator
    first in each stage, and the library in a RUNDATUM element. extra: more elements of the root (e.g. the settings of
    the sub-samples, RunDatumSubSamples). Returns {stage: name of the task to run}."""
    document = ET.Element("Datum", {"version": "1"})
    names = {}
    everything = []
    skipped = {}            # stage -> tasks switched off: kept in the RUNDATUM element, not run by Datum
    for stage in STAGES:
        tasks = stages.get(stage) or []
        off = [t for t in tasks if not is_enabled(t)]
        if off:
            written = filters.prepared_for_writing(off, library, templates or {}, Param, TaskConfig) \
                if library is not None else off
            skipped[stage] = [t for t in written if t.cls != filters.CREATOR_CLASS]
            everything += skipped[stage]
        tasks = [t for t in tasks if is_enabled(t)]
        if not tasks:
            continue
        written = filters.prepared_for_writing(tasks, library, templates or {}, Param, TaskConfig) \
            if library is not None else tasks
        everything += written
        top = root_task(written, STAGE_ROOTS[stage])
        job = (jobs or {}).get(stage) or {}
        if library is not None or job:           # files of the job: keys of the task Datum runs (see Datum.cxx)
            top.params = [p for p in top.params if not filters.JOB_KEY.match(p.key)]
            for name, value in job.items():
                if value:
                    top.params.append(Param("JOB:" + name, "string", value))
        element = task_to_element(top)
        element.set("stage", stage)
        document.append(element)
        names[stage] = top.name
    if library is not None:
        saved, library.job = library.job, {}           # the files of the jobs are in the TASK elements
        try:
            element = filters.rundatum_element(library, everything, os.path.dirname(os.path.abspath(path)))
        finally:
            library.job = saved
        for stage, tasks in skipped.items():
            holder = ET.SubElement(element, "SKIPPED", {"stage": stage})
            for t in tasks:
                holder.append(task_to_element(t))
        document.append(element)
    for element in extra or []:
        document.append(element)
    _indent(document)
    with open(path, "wb") as f:
        f.write(b'<?xml version="1.0" encoding="UTF-8"?>\n')
        f.write(b"<!-- Datum workflow written by RunDatum.py on %s -->\n"
                % datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S").encode())
        f.write(ET.tostring(document, encoding="utf-8"))
        f.write(b"\n")
    return names


def check_workflow(tasks, stage=EVENTS):
    """List of problems that prevent saving or running (the tasks of a stage of) the workflow."""
    errors = []
    if not tasks:
        return ["The workflow is empty: add tasks with the right arrow."]
    names = [t.name for t in all_tasks(tasks)]
    for reserved in sorted(set(STAGE_ROOTS.values()) & set(names)):
        errors.append("The name %s is reserved for the task holding the tasks of a stage of the workflow." % reserved)
    for name in sorted(set(n for n in names if names.count(n) > 1)):
        errors.append("Several tasks are named %s: task names must be unique." % name)
    reserved = {filters.CREATOR_NAME} | {name for name, _ in filters.CREATORS.values()}
    for name in sorted(reserved & set(names)):
        errors.append("The name %s is reserved for the task creating the filters (FilterCreator)." % name)
    for t in all_tasks(tasks):
        if is_bf_task(t) and stage != BF:
            errors.append("Task %s computes balance functions: it belongs to the stage %s." % (t.name, STAGE_TITLES[BF]))
        if not NAME_FULL.fullmatch(t.name):
            errors.append("Invalid task name '%s' (letters, digits, _ . -; no spaces or colons)." % t.name)
        for p in t.params:
            if not valid_value(p.type, p.value):
                errors.append("Task %s: invalid %s value '%s' for %s." % (t.name, p.type, p.value, p.key))
    return errors


def check_sources(stages, run=None):
    """Problems of the tasks reading the histograms of an analyzer of the stage before (SOURCE_TASK): a calculator of
    derived histograms needs its analyzer in Event Processing, a balance function the folders of its analyzer in Derived
    Histos (its calculator, or the analyzer itself run as derived). Checked for the stages of run (default: all) whose
    stage before has tasks and is run too (a stage run alone may read a file made earlier)."""
    errors = []
    run = list(run if run is not None else STAGES)
    for stage, before in ((DERIVED, EVENTS), (BF, DERIVED)):
        if stage not in run or before not in run or not stages.get(stage) or not stages.get(before):
            continue
        made = set()
        for t in all_tasks(stages[before]):
            made.add(t.name)
            source = t.param("SOURCE_TASK")
            if source is not None and source.value not in ("", "NONE"):
                made.add(source.value)
        for t in all_tasks(stages[stage]):
            source = t.param("SOURCE_TASK")
            if source is not None and source.value not in ("", "NONE") and source.value not in made:
                errors.append("%s: task %s reads the histograms of %s, which %s does not make (remove %s, or add %s "
                              "back to %s)." % (STAGE_TITLES[stage], t.name, source.value, STAGE_TITLES[before], t.name,
                                                source.value, STAGE_TITLES[before]))
    return errors


def run_command(xml_path, root_name, output_dir):
    xml_path = os.path.abspath(xml_path)
    return [DATUM_EXE, root_name, os.path.dirname(xml_path) + "/", os.path.basename(xml_path),
            os.path.abspath(output_dir).rstrip("/") + "/"]


def template_command():
    return [DATUM_EXE, "--xml-templates", TEMPLATES_STAGING + "/"]


def catalog_command():
    """Command writing the catalog of the functions of Datum (see RunDatumFilters.FUNCTION_CATALOG_FILE)."""
    return [DATUM_EXE, "--function-catalog", filters.FUNCTION_CATALOG_FILE]


def prepare_template_staging():
    """Empty staging directory for bin/Datum --xml-templates."""
    shutil.rmtree(TEMPLATES_STAGING, ignore_errors=True)
    os.makedirs(TEMPLATES_STAGING, exist_ok=True)


def install_templates():
    """Make DB/Templates hold exactly the templates just written by bin/Datum: those of the task classes of the last build.

    Templates of classes that are no longer built (a module turned off, a class removed) are deleted. Returns the short
    names of the removed classes, or None if bin/Datum wrote no template (DB/Templates is then left unchanged).
    """
    new = {os.path.basename(f) for f in glob.glob(os.path.join(TEMPLATES_STAGING, "*.xml"))}
    if not new:
        return None
    removed = []
    for path in glob.glob(os.path.join(TEMPLATES_DIR, "*.xml")):
        name = os.path.basename(path)
        if name not in new:
            os.remove(path)
            removed.append(name[:-4])
    for name in new:
        os.replace(os.path.join(TEMPLATES_STAGING, name), os.path.join(TEMPLATES_DIR, name))
    shutil.rmtree(TEMPLATES_STAGING, ignore_errors=True)
    return sorted(removed)


def build_time():
    """Modification time of the newest of bin/Datum and the Datum libraries (0 if Datum is not built)."""
    if not os.path.exists(DATUM_EXE):
        return 0
    files = [DATUM_EXE] + glob.glob(os.path.join(lib_dir(), "lib*.dylib")) + glob.glob(os.path.join(lib_dir(), "lib*.so"))
    return max(os.path.getmtime(f) for f in files if os.path.exists(f))


def templates_outdated():
    if not os.path.exists(DATUM_EXE):
        return False
    if not glob.glob(os.path.join(TEMPLATES_DIR, "*.xml")) or not os.path.exists(TEMPLATES_STAMP):
        return True
    if not os.path.exists(filters.FUNCTION_CATALOG_FILE):
        return True
    return build_time() > os.path.getmtime(TEMPLATES_STAMP)


def lib_dir():
    try:
        import BuildDatum as BuildDatum
        return BuildDatum.load_settings().get("install_lib_dir") or os.path.join(DATUM_DIR, "lib")
    except Exception:
        return os.path.join(DATUM_DIR, "lib")


def job_environment():
    """Environment of SetupDatum.sh, with ROOT and the Datum libraries (from BuildDatum.py's settings when available)."""
    try:
        import BuildDatum as BuildDatum
        return BuildDatum.build_environment(BuildDatum.load_settings())
    except Exception:
        env = dict(os.environ)
        lib = os.path.join(DATUM_DIR, "lib") + "/"
        env.update({"DATUM_ROOT_PATH": DATUM_DIR, "DATUM_SRC_PATH": os.path.join(DATUM_DIR, "src") + "/",
                    "DATUM_BIN_PATH": BIN_DIR + "/", "DATUM_LIB_PATH": lib,
                    "DATUM_MACROS_PATH": os.path.join(DATUM_DIR, "src", "Macros") + "/",
                    "DATUM_PROJECTS_PATH": os.path.join(DATUM_DIR, "projects") + "/",
                    "DATUM_DATABASE_PATH": os.path.join(DATUM_DIR, "DB") + "/"})
        if sys.platform == "darwin":       # the inherited value is dropped (see BuildDatum.library_path_environment())
            env["DYLD_LIBRARY_PATH"] = lib
        else:
            env["LD_LIBRARY_PATH"] = lib + (os.pathsep + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
        return env


def shell_text(cmd):
    return " ".join(c if re.fullmatch(r"[\w@%+=:,./-]+", c) else "'" + c.replace("'", "'\\''") + "'" for c in cmd)


def default_settings():
    return {
        "output_dir": os.environ.get("DATUM_USER_HISTO_EXPORT_PATH") or os.environ.get("CAP_USER_HISTO_EXPORT_PATH") or os.path.join(DATUM_DIR, "output"),
        "last_workflow": "",
        "workflow_dir": os.path.join(DATUM_DIR, "projects"),
        "geometry": "1280x960",
    }


def load_settings():
    s = default_settings()
    try:
        with open(SETTINGS_FILE if os.path.exists(SETTINGS_FILE) or not os.path.exists(LEGACY_SETTINGS_FILE)
                  else LEGACY_SETTINGS_FILE) as f:
            s.update(json.load(f))
    except (OSError, ValueError):
        pass
    return s


def save_settings(s):
    try:
        with open(SETTINGS_FILE, "w") as f:
            json.dump(s, f, indent=2)
    except OSError:
        pass


# ------------------------------------------------------------------------------------------------------------------
# GUI
# ------------------------------------------------------------------------------------------------------------------

def run_gui(initial_file=None, hook=None):
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from tkinter.scrolledtext import ScrolledText

    MONO = ("Menlo", 11) if sys.platform == "darwin" else ("DejaVu Sans Mono", 10)

    from DatumToolTip import ToolTip       # hints of the widgets (dark text on pale yellow, any theme)

    class ArrowButton(tk.Canvas):
        """Arrow-shaped button (direction 'right' or 'left') that can be enabled or disabled."""

        COLORS = {"normal": "#2f74c0", "active": "#1d5594", "disabled": "#c4c4c4"}

        def __init__(self, parent, direction, command, background):
            super().__init__(parent, width=56, height=40, highlightthickness=0, background=background,
                             cursor="hand2")
            pts = [6, 13, 30, 13, 30, 4, 50, 20, 30, 36, 30, 27, 6, 27]
            if direction == "left":
                pts = [56 - v if i % 2 == 0 else v for i, v in enumerate(pts)]
            self.shape = self.create_polygon(pts, outline="", fill=self.COLORS["normal"])
            self.command, self.enabled = command, True
            self.bind("<Enter>", lambda e: self._paint("active"))
            self.bind("<Leave>", lambda e: self._paint("normal"))
            self.bind("<ButtonRelease-1>", self._click)

        def _paint(self, state):
            self.itemconfigure(self.shape, fill=self.COLORS[state if self.enabled else "disabled"])

        def _click(self, _event):
            if self.enabled:
                self.command()

        def set_enabled(self, enabled):
            self.enabled = bool(enabled)
            self.configure(cursor="hand2" if enabled else "arrow")
            self._paint("normal")

    class ScrollFrame(ttk.Frame):
        """Frame with a vertical scroll bar; widgets go in self.inner."""

        def __init__(self, parent):
            super().__init__(parent)
            self.canvas = tk.Canvas(self, highlightthickness=0, borderwidth=0)
            bar = ttk.Scrollbar(self, orient=tk.VERTICAL, command=self.canvas.yview)
            self.inner = ttk.Frame(self.canvas, padding=(4, 2))
            self.window = self.canvas.create_window((0, 0), window=self.inner, anchor="nw")
            self.canvas.configure(yscrollcommand=bar.set)
            self.canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
            bar.pack(side=tk.RIGHT, fill=tk.Y)
            self.inner.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
            self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self.window, width=e.width))
            for w in (self.canvas, self.inner):
                w.bind("<Enter>", self._bind_wheel, add="+")
                w.bind("<Leave>", self._unbind_wheel, add="+")

        def _bind_wheel(self, _event):
            self.canvas.bind_all("<MouseWheel>", self._wheel)
            self.canvas.bind_all("<Button-4>", lambda e: self.canvas.yview_scroll(-3, "units"))
            self.canvas.bind_all("<Button-5>", lambda e: self.canvas.yview_scroll(3, "units"))

        def _unbind_wheel(self, _event):
            for seq in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
                self.canvas.unbind_all(seq)

        def _wheel(self, event):
            if self.inner.winfo_reqheight() <= self.canvas.winfo_height():
                return
            step = -event.delta if sys.platform == "darwin" else -int(event.delta / 120) * 3
            self.canvas.yview_scroll(step, "units")

    class RunDatumApp:
        def __init__(self, root):
            self.root = root
            self.settings = load_settings()
            self.templates = {}
            self.items = {}             # workflow tree item -> TaskConfig
            self.dialogs = {}           # workflow tree item -> window of the task (RunDatumTaskDialog)
            self.library = filters.FilterLibrary.with_defaults()   # objects of the workflow (Filters pane)
            self.stage = EVENTS                         # stage shown in the workflow editor
            self.stages = {s: [] for s in STAGES}       # tasks of the stages not shown (those shown are in the tree)
            self.jobs = {s: new_job() for s in STAGES}         # files of the job of each stage (library.job: the stage shown)
            self.library.job = self.jobs[self.stage]
            self.filters_panel = None       # Filters pane (RunDatumFiltersGui.FiltersPanel)
            self.saved_path = ""        # file of the last save or load
            self.dirty = False
            self.process = None
            self.runner = None              # sub-samples running (RunDatumSubSamples.ParallelRunner)
            self.subsamples = subsamples.SubSampleSettings()
            self.worker = None
            self.kill_requested = False
            self.dropped_lines = 0          # lines of output not shown (after Kill)
            self.queue = queue.Queue()
            self.start_time = None
            root.title("Datum Workflow")
            root.geometry(self.settings.get("geometry") or "1280x960")
            root.minsize(980, 700)
            style = ttk.Style()
            if "clam" in style.theme_names() and sys.platform != "darwin":
                style.theme_use("clam")
            style.configure("Run.TButton", font=("TkDefaultFont", 12, "bold"))
            style.configure("Invalid.TEntry", foreground="firebrick")
            style.configure("Section.TLabel", font=("TkDefaultFont", 11, "bold"))
            self.background = style.lookup("TFrame", "background") or root.cget("background")
            self._make_toolbar()
            self.run_panel = ttk.Frame(root, padding=(6, 0, 6, 4))      # files and run options (filled below)
            self.run_panel.pack(fill=tk.X)
            self.status = tk.StringVar(value="Ready")
            ttk.Label(root, textvariable=self.status, anchor="w", relief=tk.SUNKEN).pack(fill=tk.X, side=tk.BOTTOM)
            panes = ttk.PanedWindow(root, orient=tk.VERTICAL)
            panes.pack(fill=tk.BOTH, expand=True, padx=6, pady=(0, 6))
            self.panes = panes
            selection, filter_pane = ttk.Frame(panes), ttk.Frame(panes)
            parameters, output = ttk.Frame(panes), ttk.Frame(panes)
            panes.add(selection, weight=2)
            panes.add(filter_pane, weight=3)
            panes.add(parameters, weight=2)
            panes.add(output, weight=2)
            self._make_selection(selection)
            self._make_filters(filter_pane)
            self._make_run_panel(self.run_panel)
            self._make_parameters(parameters)
            self._make_output(output)
            self._update_arrows()
            self._update_title()
            self._update_stages()
            root.protocol("WM_DELETE_WINDOW", self.exit)
            root.report_callback_exception = self._callback_error
            root.after(50, self._poll_queue)
            root.after(100, lambda: self._startup(initial_file))
            root.after(200, self._place_sashes)

        def _place_sashes(self):
            # initial heights: workflow (tabs) 34%, filters 32%, task list 17%, output 17%
            self.root.update_idletasks()
            h = self.panes.winfo_height()
            if h > 100:
                self.panes.sashpos(0, int(h * 0.34))
                self.panes.sashpos(1, int(h * 0.66))
                self.panes.sashpos(2, int(h * 0.83))

        def _dialog(self, kind, **options):
            """File dialog of filedialog.<kind>. On macOS the file types are left out: Tk's native panel can abort
            the program when it is given type filters (seen with Load workflow), and it shows all files anyway."""
            if sys.platform == "darwin":
                options.pop("filetypes", None)
            options.setdefault("parent", self.root)
            initial = options.get("initialdir")
            if initial and not os.path.isdir(initial):
                options["initialdir"] = DATUM_DIR
            try:
                return getattr(filedialog, kind)(**options) or ""
            except tk.TclError as e:
                messagebox.showerror("File dialog", str(e))
                return ""

        def _callback_error(self, exc, value, tb):
            """Errors of the GUI callbacks: shown in the output and in a dialog instead of only on the terminal."""
            import traceback
            text = "".join(traceback.format_exception(exc, value, tb))
            sys.stderr.write(text)
            self.append("\nInternal error of RunDatum.py:\n" + text, "failure")
            messagebox.showerror("RunDatum.py error", "%s: %s\n\nDetails in the output pane." % (exc.__name__, value))

        # ---------------------------------------------------------------------------------------------- toolbar
        def _make_toolbar(self):
            bar = ttk.Frame(self.root, padding=(6, 6, 6, 4))
            bar.pack(fill=tk.X)
            self.run_buttons = {}
            tips = {EVENTS: "Run the basic stage: generators and analyzers filling their histograms event by event "
                            "(with sub-samples: in every sub-sample, then their combination)",
                    DERIVED: "Run the derived stage: the calculators of the derived histograms, from the output file "
                             "of the basic stage (with sub-samples: in every sub-sample, then their combination)",
                    BF: "Run the balance functions, from the output file of the derived stage (with sub-samples: in "
                        "every sub-sample, then their combination)"}
            for stage in STAGES:
                b = ttk.Button(bar, text="\u25B6 Run " + STAGE_SHORT[stage], style="Run.TButton",
                               command=lambda s=stage: self.run_stage(s))
                b.pack(side=tk.LEFT, padx=(0 if stage == EVENTS else 4, 0))
                ToolTip(b, tips[stage])
                self.run_buttons[stage] = b
            self.run_all_button = ttk.Button(bar, text="\u25B6\u25B6 Run all", style="Run.TButton", command=self.run_all)
            self.run_all_button.pack(side=tk.LEFT, padx=(4, 0))
            ToolTip(self.run_all_button, "Run the stages that have tasks, one after the other: basic, derived, balance "
                                         "functions (with sub-samples: all of them in every sub-sample, then the "
                                         "combination; on Slurm: submitted as a job array)")
            ttk.Separator(bar, orient=tk.VERTICAL).pack(side=tk.LEFT, fill=tk.Y, padx=10)
            buttons = [("Save\u2026", self.save_workflow, "Save the workflow (the three stages, the filters and the run "
                                                          "options) to an XML file"),
                       ("Load\u2026", self.load_workflow, "Load a workflow XML file saved earlier"),
                       ("Clear", self.clear_workflow, "Start a new, empty workflow: no tasks, the default filters pane "
                                                      "(one event, one particle database)")]
            for text, command, tip in buttons:
                b = ttk.Button(bar, text=text, command=command)
                b.pack(side=tk.LEFT, padx=(4, 0))
                ToolTip(b, tip)
            ttk.Separator(bar, orient=tk.VERTICAL).pack(side=tk.LEFT, fill=tk.Y, padx=10)
            for text, command, tip in [("Save log\u2026", self.save_log, "Save the output below to a log file"),
                                       ("Clear log", self.clear_log, "Clear the output below")]:
                b = ttk.Button(bar, text=text, command=command)
                b.pack(side=tk.LEFT, padx=(4, 0))
                ToolTip(b, tip)
            self.kill_button = ttk.Button(bar, text="\u25A0 Kill", command=self.kill, state=tk.DISABLED)
            self.kill_button.pack(side=tk.LEFT, padx=(12, 0))
            ToolTip(self.kill_button, "Stop the running job")
            ToolTip(ttk.Button(bar, text="Exit", command=self.exit), "Close RunDatum (asks to kill a running job, or to "
                    "save a changed workflow)").widget.pack(side=tk.LEFT, padx=(12, 0))

        def _set_run_buttons(self, state):
            """Run buttons off while a job runs; on again (those of the stages that can run) when it ends."""
            self._running = state == tk.DISABLED
            for b in list(self.run_buttons.values()) + [self.run_all_button]:
                b.configure(state=state)
            if state == tk.NORMAL:
                self._update_stages()

        # ---------------------------------------------------------------------------------------------- tasks
        def _make_selection(self, parent):
            parent.columnconfigure(0, weight=2)
            parent.columnconfigure(2, weight=3)
            parent.rowconfigure(1, weight=1)

            head = ttk.Frame(parent)
            head.grid(row=0, column=0, sticky="ew", pady=(4, 2))
            ttk.Label(head, text="Available tasks", style="Section.TLabel").pack(side=tk.LEFT)
            refresh = ttk.Button(head, text="Refresh", width=8, command=lambda: self.generate_templates(True))
            refresh.pack(side=tk.RIGHT)
            ToolTip(refresh, "Regenerate the task templates from bin/Datum (bin/Datum --xml-templates)")
            self.filter = tk.StringVar()
            self.filter.trace_add("write", lambda *a: self._fill_available())
            filter_entry = ttk.Entry(head, textvariable=self.filter, width=14)
            filter_entry.pack(side=tk.RIGHT, padx=4)
            ttk.Label(head, text="Filter:").pack(side=tk.RIGHT)

            box = ttk.Frame(parent)
            box.grid(row=1, column=0, sticky="nsew")
            self.available = tk.Listbox(box, selectmode=tk.EXTENDED, exportselection=False, activestyle="none",
                                        font=("TkDefaultFont", 12))
            sb = ttk.Scrollbar(box, orient=tk.VERTICAL, command=self.available.yview)
            self.available.configure(yscrollcommand=sb.set)
            self.available.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
            sb.pack(side=tk.RIGHT, fill=tk.Y)
            self.available.bind("<<ListboxSelect>>", self._on_available_select)
            self.available.bind("<Double-Button-1>", lambda e: self.add_tasks())
            self.available.bind("<Return>", lambda e: self.add_tasks())
            self.available_classes = []

            arrows = ttk.Frame(parent)
            arrows.grid(row=1, column=1, padx=10)
            self.right_arrow = ArrowButton(arrows, "right", self.add_tasks, self.background)
            self.right_arrow.pack(pady=(0, 14))
            self.left_arrow = ArrowButton(arrows, "left", self.remove_tasks, self.background)
            self.left_arrow.pack()
            ToolTip(self.right_arrow, "Add the selected tasks to the workflow")
            ToolTip(self.left_arrow, "Remove the selected tasks from the workflow")

            head = ttk.Frame(parent)
            head.grid(row=0, column=2, sticky="ew", pady=(4, 2))
            ttk.Label(head, text="Workflow", style="Section.TLabel").pack(side=tk.LEFT)
            self.workflow_hint = ttk.Label(head, text="", foreground="gray40")
            self.workflow_hint.pack(side=tk.LEFT, padx=10)
            # three tabs, one per stage, sharing the tree of the tasks (shown in the page of the tab selected)
            self.stage_tabs = ttk.Notebook(parent)
            self.stage_tabs.grid(row=1, column=2, sticky="nsew")
            self.stage_pages = {}
            for stage in STAGES:
                page = ttk.Frame(self.stage_tabs)
                self.stage_tabs.add(page, text=STAGE_TAB_TITLES[stage])
                self.stage_pages[stage] = page
            self.stage_tabs.bind("<<NotebookTabChanged>>", self._on_tab_changed)
            box = ttk.Frame(parent)
            box.pack(in_=self.stage_pages[EVENTS], fill=tk.BOTH, expand=True)
            box.lift()
            self.tree_box = box
            self.tree = ttk.Treeview(box, columns=("class", "run"), selectmode="extended")
            self.tree.heading("#0", text="Task")
            self.tree.heading("class", text="Class")
            self.tree.heading("run", text="Run")
            self.tree.column("#0", width=230, stretch=True)
            self.tree.column("class", width=230, stretch=True)
            self.tree.column("run", width=50, stretch=False, anchor="center")
            self.tree.tag_configure("unknown", foreground="firebrick")
            self.tree.tag_configure("off", foreground="gray55")
            self.tree.bind("<Button-1>", self._on_tree_click, add="+")
            sb = ttk.Scrollbar(box, orient=tk.VERTICAL, command=self.tree.yview)
            self.tree.configure(yscrollcommand=sb.set)
            self.tree.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
            sb.pack(side=tk.RIGHT, fill=tk.Y)
            self.tree.bind("<<TreeviewSelect>>", self._on_tree_select)
            self.tree.bind("<Delete>", lambda e: self.remove_tasks())
            self.tree.bind("<BackSpace>", lambda e: self.remove_tasks())
            self.tree.bind("<Double-Button-1>", self._on_tree_double_click)

            moves = ttk.Frame(parent)
            moves.grid(row=2, column=2, sticky="w", pady=(4, 0))
            for text, command, tip in [
                    ("\u25B2 Up", lambda: self.move(-1), "Move the selected task up"),
                    ("\u25BC Down", lambda: self.move(1), "Move the selected task down"),
                    ("\u21E5 Nest", self.nest, "Make the selected task a subtask of the task above it (e.g. "
                                               "analyzers inside an EventIterator, which runs them for every event)"),
                    ("\u21E4 Unnest", self.unnest, "Move the selected task out of its parent task")]:
                b = ttk.Button(moves, text=text, command=command, width=9)
                b.pack(side=tk.LEFT, padx=(0, 4))
                ToolTip(b, tip)
            self.count_label = ttk.Label(moves, text="", foreground="gray40")
            self.count_label.pack(side=tk.LEFT, padx=8)

        def _fill_available(self):
            text = self.filter.get().strip().lower()
            self.available.delete(0, tk.END)
            self.available_classes = []
            creators = {filters.CREATOR_CLASS} | {cls for _, cls in filters.CREATORS.values()}
            for cls in sorted(self.templates, key=lambda c: short_class_name(c).lower()):
                if cls in creators:
                    continue            # FilterCreator is written from the Filters pane
                if cls == WRAPPER_CLASS:
                    continue            # the base class Task: only the stage wrappers (Workflow, ...) are Tasks
                name = short_class_name(cls)
                if text and text not in name.lower():
                    continue
                self.available.insert(tk.END, name)
                self.available_classes.append(cls)
            self._update_arrows()

        def _on_available_select(self, _event=None):
            if self.available.curselection() and self.tree.selection():
                self.tree.selection_remove(self.tree.selection())
            self._update_arrows()

        def _on_tree_select(self, _event=None):
            if self.tree.selection() and self.available.curselection():
                self.available.selection_clear(0, tk.END)
            self._update_arrows()

        def _on_tree_double_click(self, event):
            item = self.tree.identify_row(event.y)
            if item:
                self.configure_task(item)
                return "break"          # no open/close of the subtasks

        def _update_arrows(self):
            self.right_arrow.set_enabled(bool(self.available.curselection()))
            self.left_arrow.set_enabled(bool(self.tree.selection()))

        def _workflow_items(self, parent=""):
            """Workflow items in run order (depth first)."""
            out = []
            for item in self.tree.get_children(parent):
                out.append(item)
                out += self._workflow_items(item)
            return out

        def _used_names(self):
            return {self.items[i].name for i in self._workflow_items()}

        def _insert_task(self, parent, task, index=tk.END):
            tags = (() if task.known else ("unknown",)) + (() if is_enabled(task) else ("off",))
            run = "" if self.stage == EVENTS or parent else ("\u2611" if is_enabled(task) else "\u2610")
            item = self.tree.insert(parent, index, text=task.name, values=(task.cls, run), open=True, tags=tags)
            self.items[item] = task
            for child in task.children:
                self._insert_task(item, child)
            task.children = []
            return item

        def add_tasks(self):
            selected = [self.available_classes[i] for i in self.available.curselection()]
            if not selected:
                return
            if self.stage != BF and any(BF_CLASS.search(cls) for cls in selected):
                self.show_stage(BF)                    # tasks of balance functions belong to their stage
            new = []
            for cls in selected:
                task = new_task(cls, self.templates, self._used_names())
                filters.default_choices(task, self.library, self.templates)    # the first event and database
                filters.default_histogram_settings(task, self.templates)       # histograms used, created, exported
                filters.default_event_settings(task, self.templates)           # events created (generators) or used
                new.append(self._insert_task("", task))
            self.tree.see(new[-1])
            self._changed("Added %s; double-click a task to configure it."
                          % ", ".join(self.items[i].name for i in new))

        def remove_tasks(self):
            selected = [i for i in self.tree.selection() if self.tree.exists(i)]
            if not selected:
                return
            if self.stage != EVENTS:
                # the calculators of the analyzers of the basic stage are made again by the set-up of the stages:
                # removing one switches it off (it stays, not run)
                analyzers = {t.name for t in all_tasks(self.stage_tasks(EVENTS))}
                auto = [i for i in selected if not self.tree.parent(i) and source_of(self.items[i]) in analyzers]
                if auto:
                    for i in auto:
                        self._set_enabled(i, False)
                    selected = [i for i in selected if i not in auto]
                    self._changed("Switched off %s: the calculators of the analyzers of the basic stage stay in the "
                                  "workflow, not run (tick Run to run them again)."
                                  % ", ".join(self.items[i].name for i in auto))
                    if not selected:
                        return
            names = []
            for item in selected:
                if not self.tree.exists(item):
                    continue       # child of a task removed before
                for sub in [item] + self._workflow_items(item):
                    names.append(self.items[sub].name)
                    self._close_dialogs([sub])
                    self.items.pop(sub, None)
                self.tree.delete(item)
            self._changed("Removed %s." % ", ".join(names))

        def _selected_one(self):
            selection = self.tree.selection()
            if len(selection) != 1:
                self.status.set("Select one task of the workflow.")
                return None
            return selection[0]

        def move(self, step):
            item = self._selected_one()
            if not item:
                return
            parent = self.tree.parent(item)
            index = self.tree.index(item)
            # Moving an item to a higher index within the same parent is interpreted differently by Tk versions
            # (some count the item itself, which makes it a no-op), so a move down is done by moving the next
            # sibling up: moves to a lower index behave the same in all versions.
            if step < 0 and index > 0:
                self.tree.move(item, parent, index - 1)
            elif step > 0 and self.tree.next(item):
                self.tree.move(self.tree.next(item), parent, index)
            else:
                return
            self.tree.selection_set(item)
            self.tree.see(item)
            self._changed()

        def nest(self):
            item = self._selected_one()
            if not item:
                return
            above = self.tree.prev(item)
            if not above:
                self.status.set("There is no task above %s at its level to nest it into." % self.items[item].name)
                return
            self.tree.move(item, above, tk.END)
            self.tree.item(above, open=True)
            self.tree.see(item)
            self._changed("%s is now a subtask of %s." % (self.items[item].name, self.items[above].name))

        def unnest(self):
            item = self._selected_one()
            if not item:
                return
            parent = self.tree.parent(item)
            if not parent:
                return
            self.tree.move(item, self.tree.parent(parent), self.tree.index(parent) + 1)
            self.tree.see(item)
            self._changed()

        def workflow(self):
            """Top-level TaskConfigs, with their children set from the tree."""
            def build(item):
                t = self.items[item]
                t.children = [build(c) for c in self.tree.get_children(item)]
                return t
            return [build(i) for i in self.tree.get_children("")]

        def set_workflow(self, tasks):
            self._close_dialogs()
            self.items.clear()
            self.tree.delete(*self.tree.get_children(""))
            for t in tasks:
                self._insert_task("", t)
            self._update_summary()

        # ---------------------------------------------------------------------------------------------- parameters
        def _make_run_panel(self, parent):
            """Under the toolbar: the files of the jobs and how the workflow is run (one job per stage, or
            sub-samples, here or on a Slurm cluster, in pT-hat bins)."""
            self.job_vars = {}
            self.job_entries = {}

            def entry(line, name, text, tip, width):
                label = ttk.Label(line, text=text)
                label.pack(side=tk.LEFT, padx=(12, 4))
                ToolTip(label, tip)
                var = tk.StringVar(self.root, value=self.library.job.get(name, ""))
                widget = ttk.Entry(line, textvariable=var, width=width)
                widget.pack(side=tk.LEFT)
                var.trace_add("write", lambda *a, n=name, v=var: self._set_job(n, v.get().strip()))
                self.job_vars[name] = var
                self.job_entries[name] = widget

            def directory(line, var, text, tip, browse):
                label = ttk.Label(line, text=text, width=16)
                label.pack(side=tk.LEFT, padx=(0, 4))
                ToolTip(label, tip)
                ttk.Entry(line, textvariable=var, width=46).pack(side=tk.LEFT)
                ToolTip(ttk.Button(line, text="Browse\u2026", width=8, command=browse),
                        "Choose the directory in a dialog").widget.pack(side=tk.LEFT, padx=(4, 0))

            head = ttk.Frame(parent)
            head.pack(fill=tk.X, pady=(0, 2))
            self.name_label = ttk.Label(head, text="", style="Section.TLabel")
            self.name_label.pack(side=tk.LEFT)
            self.name_tip = ToolTip(self.name_label, "")
            ttk.Label(head, text="Datum: " + DATUM_DIR, foreground="gray40").pack(side=tk.RIGHT)
            frame = ttk.LabelFrame(parent, text=" Files and run options ", padding=(8, 2, 8, 4))
            frame.pack(fill=tk.X)
            line = ttk.Frame(frame)
            line.pack(fill=tk.X, pady=(0, 2))
            self.output_dir = tk.StringVar(value=self.settings["output_dir"])
            directory(line, self.output_dir, "Output directory:", "Directory of the files of the jobs (last argument "
                      "of bin/Datum); the jobs run in this directory. Sub-samples and pT-hat bins go to <output "
                      "directory>/<output file without extension>", self._browse_output)
            entry(line, "OUTPUT_FILE", "Output file:", "File where the basic stage writes the histograms of all its "
                  "tasks (a folder per task, holding a folder per combination of filters); the derived stage and the "
                  "balance functions write <name>Derived.datum and <name>BF.datum", 26)
            self.files_label = ttk.Label(line, text="", foreground="gray40")
            self.files_label.pack(side=tk.LEFT, padx=10)
            self.files_tip = ToolTip(self.files_label, "")
            line = ttk.Frame(frame)
            line.pack(fill=tk.X, pady=(0, 2))
            self.input_dir = tk.StringVar(self.root, value=self.library.job.get("INPUT_PATH", ""))
            self.input_dir.trace_add("write", lambda *a: self._set_job("INPUT_PATH", self.input_dir.get().strip()))
            self.job_vars["INPUT_PATH"] = self.input_dir
            directory(line, self.input_dir, "Input directory:", "Only to read the histograms of a production made "
                      "elsewhere: the directory of the input file of the stage of the tab shown (empty: the output "
                      "directory)", self._browse_input)
            entry(line, "INPUT_FILE", "Input file:", "File the stage of the tab shown reads its histograms from: the "
                  "output file of the stage before it (set automatically, unless an input directory is given)", 26)
            self.input_note = ttk.Label(line, text="", foreground="gray40")
            self.input_note.pack(side=tk.LEFT, padx=10)
            self.subsample_bar = subsamples.make_bar(frame, self, self.subsamples, sys.modules[__name__], ToolTip)
            self.subsample_bar.pack(fill=tk.X, pady=(2, 0))

        def _make_parameters(self, parent):
            """The task list: one line per task of the stage shown, with its choices, folders and problems."""
            head = ttk.Frame(parent)
            head.pack(fill=tk.X, pady=(6, 2))
            ttk.Label(head, text="Tasks", style="Section.TLabel").pack(side=tk.LEFT)
            ttk.Label(head, text="of the stage shown, in run order. Double-click a task to configure it.",
                      foreground="gray40").pack(side=tk.LEFT, padx=10)
            box = ttk.Frame(parent)
            box.pack(fill=tk.BOTH, expand=True)
            columns = ("class", "events", "particles", "others", "folders", "problems")
            self.summary = ttk.Treeview(box, columns=columns, selectmode="browse")
            for column, text, width in (("#0", "Task (run order)", 200), ("class", "Class", 170),
                                        ("events", "Event filters", 150), ("particles", "Particle filters", 190),
                                        ("others", "Efficiencies, smearers", 150), ("folders", "Histogram folders", 120),
                                        ("problems", "Problems", 260)):
                self.summary.heading(column, text=text, anchor="w")
                self.summary.column(column, width=width, stretch=column in ("#0", "particles", "problems"))
            self.summary.tag_configure("problem", foreground="firebrick")
            self.summary.tag_configure("creator", foreground="gray40")
            bar = ttk.Scrollbar(box, orient=tk.VERTICAL, command=self.summary.yview)
            self.summary.configure(yscrollcommand=bar.set)
            self.summary.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
            bar.pack(side=tk.RIGHT, fill=tk.Y)
            self.summary.bind("<Double-Button-1>", lambda e: self.configure_task(self.summary.identify_row(e.y)))
            self.summary.bind("<Return>", lambda e: self.configure_task(self.summary.focus()))

        def _set_job(self, name, value):
            if self.library.job.get(name, "") != value:
                self.library.job[name] = value
                self._changed()

        def _show_job(self):
            """Show the files of the job of the library (after a load or a derived run)."""
            for name, var in self.job_vars.items():
                if var.get() != self.library.job.get(name, ""):
                    var.set(self.library.job.get(name, ""))
            self._update_job_entries()

        def _files_follow(self, stage=None):
            """The files of the job of a stage follow the output file of the first stage (chain_jobs()): a later stage
            with tasks and without input directory."""
            stage = stage or self.stage
            present = [s for s in STAGES if self.stage_tasks(s)]
            return (stage in present and stage != present[0]
                    and not (self.jobs.get(stage, {}).get("INPUT_PATH") or "").strip())

        def _update_job_entries(self):
            """The input and output files of a stage that follows the first one are set from its output file: shown,
            not edited."""
            entries = getattr(self, "job_entries", {})
            state = "readonly" if self._files_follow() else "normal"
            for name in ("INPUT_FILE", "OUTPUT_FILE"):
                if name in entries and str(entries[name].cget("state")) != state:
                    entries[name].configure(state=state)

        def _sync_stages(self, include_shown=False):
            """Keep the calculators of the later stages in line with the analyzers of event processing
            (sync_stages()). The stage shown, when it is a later stage, is being edited: it is synced only when asked
            (include_shown: before saving or running), or when another stage is shown. Returns the changes made."""
            if not include_shown and self.stage != EVENTS:
                return []
            stages = {EVENTS: self.stage_tasks(EVENTS), DERIVED: list(self.stage_tasks(DERIVED)),
                      BF: list(self.stage_tasks(BF))}
            changes = sync_stages(stages, self.templates, self.library)
            if changes:
                self.stages[DERIVED], self.stages[BF] = stages[DERIVED], stages[BF]
                if self.stage in (DERIVED, BF):
                    self.set_workflow(stages[self.stage])
            return changes

        def _chain_jobs(self):
            """Align the files of the later stages with the output file of the first stage (chain_jobs()); the fields
            of the stage shown are updated. Returns the changes made."""
            stages = self.all_stages()
            changes = chain_jobs(stages, self.jobs, default_output(stages, self.library, self.templates))
            if changes and hasattr(self, "job_vars"):
                self._show_job()
            else:
                self._update_job_entries()
            return changes

        def _browse_input(self):
            path = self._dialog("askdirectory", initialdir=self.input_dir.get() or self.output_dir.get() or DATUM_DIR)
            if path:
                self.input_dir.set(path)

        def _browse_output(self):
            path = self._dialog("askdirectory", initialdir=self.output_dir.get() or DATUM_DIR)
            if path:
                self.output_dir.set(path)

        def _update_summary(self):
            """One line per task of the workflow, in run order: its choices, folders and problems."""
            selected = self.summary.selection()
            self.summary.delete(*self.summary.get_children(""))
            counts = ["%d %s" % (len(self.library.objects[k]), filters.KIND_LABELS[k].lower())
                      for k in filters.CORRECTION_KINDS if self.library.objects[k]]
            self.summary.insert("", tk.END, iid="__creator__", text=filters.CREATOR_NAME + " (run first)",
                                tags=("creator",),
                                values=("FilterCreator", ", ".join(self.library.names("EVENT_FILTER")),
                                        ", ".join(self.library.names("PARTICLE_FILTER")), ", ".join(counts), "",
                                        "creates the filters of the Filters pane"))
            # problems of the whole workflow (a task's events are created by another task, an analyzer belongs in
            # an iterator, ...), then those of each task
            all_errors = filters.check_choices(self.workflow(), self.library, self.templates)
            for item in self._workflow_items():
                task = self.items[item]
                depth, p = 0, self.tree.parent(item)
                while p:
                    depth, p = depth + 1, self.tree.parent(p)
                choices = filters.choices(task)
                others = sum(len(choices.get(k, [])) for k in filters.CORRECTION_KINDS)
                folders = [f for f in filters.folders(task, self.templates) if filters.list_used(task, f.list)]
                errors = [e for e in all_errors if ("Task %s " % task.name) in e or ("Task %s:" % task.name) in e]
                self.summary.insert("", tk.END, iid=item, text="  " * depth + task.name, tags=("problem",) if errors else (),
                                    values=(short_class_name(task.cls), ", ".join(choices.get("EVENT_FILTER", [])),
                                            ", ".join(choices.get("PARTICLE_FILTER", [])), others or "",
                                            len(folders) if filters.histogram_layout(task, self.templates) else "",
                                            errors[0] if errors else ""))
            for item in selected:
                if self.summary.exists(item):
                    self.summary.selection_set(item)

        # ---------------------------------------------------------------------------------------------- stages
        def stage_tasks(self, stage):
            """Top-level tasks of a stage (those of the stage shown are in the tree)."""
            return self.workflow() if stage == self.stage else self.stages[stage]

        def all_stages(self):
            """{stage: top-level tasks} of all the stages."""
            return {s: self.stage_tasks(s) for s in STAGES}

        def _all_stage_tasks(self):
            return [t for s in STAGES for t in all_tasks(self.stage_tasks(s))]

        def _has_tasks(self):
            return any(self.stage_tasks(s) for s in STAGES)

        def _on_tab_changed(self, _event=None):
            stage = STAGES[self.stage_tabs.index(self.stage_tabs.select())]
            if stage != self.stage:
                self.show_stage(stage)

        def _on_tree_click(self, event):
            """A click in the Run column of a task of a later stage switches it on or off."""
            if self.stage == EVENTS or self.tree.identify_column(event.x) != "#2":
                return None
            item = self.tree.identify_row(event.y)
            if not item or self.tree.parent(item):
                return None
            self._set_enabled(item, not is_enabled(self.items[item]))
            self._changed("%s %s." % (self.items[item].name, "switched on" if is_enabled(self.items[item])
                                      else "switched off: it stays in the workflow, not run"))
            return "break"

        def _set_enabled(self, item, enabled):
            task = self.items[item]
            task.enabled = enabled
            tags = [t for t in self.tree.item(item, "tags") if t != "off"] + ([] if enabled else ["off"])
            self.tree.item(item, tags=tags, values=(task.cls, "\u2611" if enabled else "\u2610"))

        def _update_stages(self):
            """The tabs of the stages (with their numbers of tasks), the tab shown, the hint above the workflow,
            the files of the stages and the Run buttons (a stage without tasks switched on cannot run)."""
            for stage in STAGES:
                tasks = list(all_tasks(self.stage_tasks(stage)))
                on = [t for t in self.stage_tasks(stage) if is_enabled(t)]
                off = len(self.stage_tasks(stage)) - len(on)
                count = "%d" % len(tasks) + (", %d off" % off if off else "")
                self.stage_tabs.tab(self.stage_pages[stage], text="%s (%s)" % (STAGE_TAB_TITLES[stage], count))
            current = STAGES[self.stage_tabs.index(self.stage_tabs.select())]
            if current != self.stage:
                self.stage_tabs.select(self.stage_pages[self.stage])
            self.tree_box.pack_forget()
            self.tree_box.pack(in_=self.stage_pages[self.stage], fill=tk.BOTH, expand=True)
            self.tree_box.lift()
            self.workflow_hint.configure(text={
                EVENTS: "Basic stage, in run order: generators and analyzers (an analyzer brings its derived and "
                        "balance-function tasks)",
                DERIVED: "Derived histograms, from the output of the basic stage (untick Run to leave a task out)",
                BF: "Balance functions of the pair analyses, every pair of species (untick Run to leave a task out)"
            }[self.stage])
            present = runnable(self.all_stages())
            busy = getattr(self, "_running", False)
            for stage, b in self.run_buttons.items():
                b.configure(state=tk.NORMAL if stage in present and not busy else tk.DISABLED)
            self.run_all_button.configure(state=tk.NORMAL if present and not busy else tk.DISABLED)
            self._update_files_label()
            if getattr(self, "subsample_bar", None) is not None:
                self.subsample_bar.update_stages()

        def _update_files_label(self):
            if getattr(self, "files_label", None) is None:
                return
            present = runnable(self.all_stages())
            names = [self.jobs[s].get("OUTPUT_FILE") or "(default)" for s in present[1:]]
            self.files_label.configure(text="".join("\u2192 %s  " % n for n in names))
            self.files_tip.set_text("Output files of the later stages, named after that of the basic stage: "
                                    + ", ".join("%s: %s" % (STAGE_TAB_TITLES[s], self.jobs[s].get("OUTPUT_FILE") or
                                                            "(default)") for s in present[1:]))
            follows = self._files_follow()
            self.input_note.configure(text="(the output file of the stage before)" if follows else "")

        def show_stage(self, stage):
            """Show the tasks of a stage in its tab. The later stages are set up from the analyzers of the basic stage
            (sync_stages()) when they are shown."""
            if stage == self.stage:
                self._update_stages()
                return
            self.stages[self.stage] = self.workflow()
            synced = sync_stages(self.stages, self.templates, self.library)   # all the stages are stored here
            self.stage = stage
            self._chain_jobs()                       # the files of the stage follow those of the stage before it
            if synced:
                self.append("%s\n" % "; ".join(synced))
                self.dirty = True
            self.set_workflow(self.stages[stage])           # (the tree takes the subtasks)
            self.library.job = self.jobs[stage]
            self._show_job()
            self._update_title()
            self._update_summary()
            self.count_label.configure(text="%d task(s)" % len(self._workflow_items()))
            self._update_stages()
            self.status.set("%s: %d task(s)." % (STAGE_TAB_TITLES[stage], len(self._workflow_items())))

        def configure_task(self, item):
            """Open (or raise) the window of a task."""
            if item == "__creator__":
                self.show_filters()
                return
            if not item or item not in self.items:
                return
            dialog = self.dialogs.get(item)
            if dialog is not None and dialog.winfo_exists():
                dialog.deiconify()
                dialog.lift()
                return
            import RunDatumTaskDialog
            dialog = RunDatumTaskDialog.TaskDialog(
                self.root, self.items[item], self.templates, self.library,
                {"valid_value": valid_value, "partial_value": partial_value, "severities": SEVERITIES},
                rename=self._rename_task, changed=self._changed, show_filters=self.show_filters, workflow=self.workflow)
            self.dialogs[item] = dialog
            dialog.bind("<Destroy>", lambda e, i=item, d=dialog: self.dialogs.pop(i, None) if e.widget is d
                        and self.dialogs.get(i) is d else None, add="+")

        def _close_dialogs(self, items=None):
            for item in list(items if items is not None else self.dialogs):
                dialog = self.dialogs.pop(item, None)
                if dialog is not None and dialog.winfo_exists():
                    dialog.destroy()

        def _rename_task(self, task, new):
            """Rename a task (from its window). Returns None, or why the name is refused."""
            if not NAME_FULL.fullmatch(new):
                return "Invalid task name '%s': use letters, digits, _ . - (no spaces or colons)." % new
            if new in self._used_names() - {task.name}:
                return "Another task of the workflow is named %s." % new
            task.name = new
            for item, t in self.items.items():
                if t is task:
                    self.tree.item(item, text=new)
            self._changed()
            return None

        # ---------------------------------------------------------------------------------------------- output
        def _make_output(self, parent):
            header = ttk.Frame(parent)
            header.pack(fill=tk.X, pady=(4, 0))
            ttk.Label(header, text="Output", style="Section.TLabel").pack(side=tk.LEFT)
            self.autoscroll = tk.BooleanVar(value=True)
            ToolTip(ttk.Checkbutton(header, text="Follow output", variable=self.autoscroll),
                    "Keep the last line of the output in view while a job writes it").widget.pack(side=tk.RIGHT)
            self.output = ScrolledText(parent, wrap=tk.NONE, font=MONO, height=10, background="#1e1e1e",
                                       foreground="#d4d4d4", insertbackground="#d4d4d4")
            self.output.pack(fill=tk.BOTH, expand=True)
            hbar = ttk.Scrollbar(parent, orient=tk.HORIZONTAL, command=self.output.xview)
            hbar.pack(fill=tk.X)
            self.output.configure(xscrollcommand=hbar.set)
            self.output.tag_configure("command", foreground="#4fc1ff", font=MONO + ("bold",))
            self.output.tag_configure("error", foreground="#f48771")
            self.output.tag_configure("warning", foreground="#dcdcaa")
            self.output.tag_configure("success", foreground="#89d185", font=MONO + ("bold",))
            self.output.tag_configure("failure", foreground="#f48771", font=MONO + ("bold",))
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
            if "error" in low or "fatal" in low or "exception" in low or "failed" in low:
                return "error"
            if "warning" in low:
                return "warning"
            return None

        def clear_log(self):
            self.output.configure(state=tk.NORMAL)
            self.output.delete("1.0", tk.END)
            self.output.configure(state=tk.DISABLED)

        def save_log(self):
            base = os.path.splitext(os.path.basename(self.saved_path))[0] if self.saved_path else "Datum"
            directory = self.output_dir.get().strip()
            if not os.path.isdir(directory):
                directory = DATUM_DIR
            filename = self._dialog("asksaveasfilename", 
                title="Save the output", initialdir=directory,
                initialfile="%s_%s.log" % (base, datetime.datetime.now().strftime("%Y%m%d_%H%M%S")),
                defaultextension=".log", filetypes=[("Log files", "*.log"), ("Text files", "*.txt"), ("All files", "*")])
            if not filename:
                return
            try:
                with open(filename, "w") as f:
                    f.write(self.output.get("1.0", "end-1c"))
                self.status.set("Output saved to %s" % filename)
            except OSError as e:
                messagebox.showerror("Save log", "Cannot write %s:\n%s" % (filename, e))

        # ---------------------------------------------------------------------------------------------- files
        def _changed(self, message=None):
            self.dirty = True
            synced = self._sync_stages()             # analyzers added, removed or changed in event processing
            chained = self._chain_jobs()             # stages added or removed, output file renamed
            if (synced or chained) and not message:
                message = "; ".join(synced + chained)
            filters.update_iterator_events(self.workflow(), self.templates)    # the iterators reset the events
            self._update_title()
            self._update_summary()
            self.count_label.configure(text="%d task(s)" % len(self._workflow_items()))
            usage = [(t.name, sorted((k, tuple(v)) for k, v in filters.choices(t).items()))
                     for t in self._all_stage_tasks()]
            if usage != getattr(self, "_usage", None):        # tasks chose other objects: "used by" of the pane
                self._usage = usage                           # (only the labels: the editor keeps the field typed in)
                if self.filters_panel is not None:
                    self.filters_panel.refresh_users()
            self._update_arrows()
            self._update_stages()
            if message:
                self.status.set(message)

        def _update_title(self):
            name = os.path.basename(self.saved_path) if self.saved_path else "untitled"
            self.root.title("Datum Workflow \u2014 %s%s" % (name, " *" if self.dirty else ""))
            if getattr(self, "name_label", None) is not None:
                edited = self.dirty and (self.saved_path or self._has_tasks())
                self.name_label.configure(text="Workflow: %s%s" % (name if self.saved_path else "not saved",
                                                                   "  (edited)" if edited else ""),
                                          foreground="firebrick" if edited else "")
                self.name_tip.set_text((self.saved_path if self.saved_path else "The workflow has not been saved")
                                       + ("\nEdited since it was %s." % ("loaded or saved" if self.saved_path
                                                                         else "started") if edited else ""))

        def _check(self, title, run=False, stages=None):
            """Problems that prevent saving (the stages of the workflow, the library) or running stages (also the
            choices of the tasks and the files of their jobs)."""
            self.root.focus_set()           # commit a task name being edited
            self.root.update_idletasks()
            synced = self._sync_stages(include_shown=True)
            self._chain_jobs()
            if synced:
                self.append("Before running or saving: %s\n" % "; ".join(synced), "warning")
            stages = stages or [s for s in STAGES if self.stage_tasks(s)] or [self.stage]
            errors = []
            for stage in stages:
                tasks = self.stage_tasks(stage)
                prefix = "" if len(stages) == 1 else STAGE_TITLES[stage] + ": "
                more = check_workflow(tasks, stage)
                if run:
                    more += filters.check_choices(tasks, self.library, self.templates)
                    saved, self.library.job = self.library.job, self.jobs[stage]
                    try:
                        more += filters.check_job(tasks, self.library, self.templates)
                    finally:
                        self.library.job = saved
                errors += [prefix + e for e in more]
            if run:
                errors += check_sources(self.all_stages(), stages)
            else:
                errors += filters.check_library(self.library)
            if errors:
                more = "\n(and %d more)" % (len(errors) - 12) if len(errors) > 12 else ""
                messagebox.showerror(title, "\n".join(errors[:12]) + more)
                return False
            return True

        def save_workflow(self):
            if not self._check("Cannot save the workflow"):
                return False
            initial = self.saved_path or os.path.join(self.settings.get("workflow_dir") or DATUM_DIR, "workflow.xml")
            filename = self._dialog("asksaveasfilename", 
                title="Save the workflow", initialdir=os.path.dirname(initial), initialfile=os.path.basename(initial),
                defaultextension=".xml", filetypes=[("Datum workflow", "*.xml"), ("All files", "*")])
            if not filename:
                return False
            try:
                write_stages(filename, self.all_stages(), self.library, self.templates, self.jobs,
                             [self.subsamples.to_element()])
            except OSError as e:
                messagebox.showerror("Save workflow", "Cannot write %s:\n%s" % (filename, e))
                return False
            try:
                linked = filters.save_linked(self.library)
            except OSError as e:
                messagebox.showerror("Save workflow", "The workflow is saved, but a linked selection file could not "
                                                      "be written:\n%s" % e)
                linked = []
            self.saved_path = filename
            self.settings["last_workflow"] = filename
            self.settings["workflow_dir"] = os.path.dirname(filename)
            self.dirty = False
            self._update_title()
            self.status.set("Workflow saved to %s%s" % (filename, "; selection files written: " + ", ".join(
                os.path.basename(p) for p in linked) if linked else ""))
            return True

        def clear_workflow(self):
            """Start a new workflow: no tasks, the library of a new workflow, no file (the current one is offered to
            be saved first)."""
            if self.dirty and self._has_tasks():
                answer = messagebox.askyesnocancel("Clear workflow", "Save the changes made to the workflow first?")
                if answer is None or (answer and not self.save_workflow()):
                    return
            self.library = filters.FilterLibrary.with_defaults()
            self.stage = EVENTS
            self.stages = {s: [] for s in STAGES}
            self.jobs = {s: new_job() for s in STAGES}
            self.library.job = self.jobs[EVENTS]
            self.subsamples = subsamples.SubSampleSettings()
            self.subsample_bar.show(self.subsamples)
            self.set_workflow([])
            self.filters_panel.library = self.library
            self.filters_panel.refresh()
            self._show_job()
            self.saved_path = ""
            self.dirty = False
            self._update_title()
            self.count_label.configure(text="0 task(s)")
            self._update_stages()
            self.status.set("New workflow: add tasks with the right arrow.")

        def load_workflow(self, filename=None):
            if self.dirty and self._has_tasks() and not messagebox.askyesno(
                    "Load workflow", "Discard the changes made to the current workflow?"):
                return
            if not filename:
                filename = self._dialog("askopenfilename", 
                    title="Load a workflow", initialdir=self.settings.get("workflow_dir") or DATUM_DIR,
                    filetypes=[("Datum workflow", "*.xml"), ("All files", "*")])
            if not filename:
                return
            try:
                stages, library, jobs, warnings = load_stages_with_filters(filename, self.templates)
            except (ValueError, OSError) as e:
                messagebox.showerror("Load workflow", str(e))
                return
            self.library = library
            self.stages = {s: stages.get(s, []) for s in STAGES}
            self.jobs = jobs
            self.subsamples = subsamples.read_settings(filename)
            self.subsample_bar.show(self.subsamples)
            self.stage = next(s for s in STAGES if self.stages[s]) if any(self.stages.values()) else EVENTS
            self.library.job = self.jobs[self.stage]
            self.set_workflow(self.stages[self.stage])
            self._show_job()
            self.filters_panel.library = library
            self.filters_panel.refresh()
            self.saved_path = filename
            self.settings["last_workflow"] = filename
            self.settings["workflow_dir"] = os.path.dirname(filename)
            self.dirty = any(w.startswith((CHAIN_NOTE, SYNC_NOTE)) for w in warnings)   # changed: differ from the file
            self._update_title()
            self._update_job_entries()
            self.count_label.configure(text="%d task(s)" % len(self._workflow_items()))
            self._update_stages()
            loaded = ["%s (%d)" % (STAGE_TITLES[s], len(list(all_tasks(self.stages[s])))) for s in STAGES
                      if self.stages[s]]
            self.status.set("Workflow loaded from %s: %s" % (filename, ", ".join(loaded)))
            for w in warnings:
                self.append("Warning: %s\n" % w, "warning")
            if warnings:
                messagebox.showwarning("Load workflow", "%d warning(s), see the output." % len(warnings))

        # ---------------------------------------------------------------------------------------------- filters
        def _make_filters(self, parent):
            """The Filters pane: the filters of the workflow and its maps file (efficiencies and smearers), used by the
            tasks by name."""
            import RunDatumFiltersGui
            head = ttk.Frame(parent)
            head.pack(fill=tk.X, pady=(6, 0))
            ttk.Label(head, text="Filters", style="Section.TLabel").pack(side=tk.LEFT)
            ttk.Label(head, text="defined once, used by name by the tasks (double-click a task to choose them)",
                      foreground="gray40").pack(side=tk.LEFT, padx=10)
            self.filters_panel = RunDatumFiltersGui.FiltersPanel(
                parent, self.library, on_change=self._library_changed, on_rename=self._rename_object,
                on_remove=self._remove_objects, users=self._object_users,
                directory=lambda: os.path.dirname(self.saved_path) if self.saved_path
                else self.settings.get("workflow_dir") or DATUM_DIR)
            self.filters_panel.configure(padding=(0, 4, 0, 0))
            self.filters_panel.pack(fill=tk.BOTH, expand=True)

        def show_filters(self, kind=None):
            """Bring the main window forward with the Filters pane at the tab of a kind."""
            if kind:
                self.filters_panel.select(kind)
            self.root.deiconify()
            self.root.lift()

        def _library_changed(self):
            self._changed()
            for dialog in list(self.dialogs.values()):
                if dialog.winfo_exists():
                    dialog.library_changed()

        def _object_users(self, kind, name):
            """Names of the tasks of the workflow that use an object of the library."""
            return [t.name for t in self._all_stage_tasks()
                    if any(name in filters.choices(t).get(k, []) for k in filters.lists_of_kind(kind))]

        def _rename_object(self, kind, old, new):
            if kind == "PARTICLE_FILTER":           # the event filters testing its selection
                filters.rename_selection(self.library, old, new)
            for t in list(self.items.values()) + [t for s in STAGES if s != self.stage for t in all_tasks(self.stages[s])]:
                for list_kind in filters.lists_of_kind(kind):        # e.g. particle filters chosen as POI filters
                    names = filters.choices(t).get(list_kind)
                    if names:
                        filters.choices(t)[list_kind] = [new if n == old else n for n in names]
                options = getattr(t, "histograms", None)
                if options is not None and kind in filters.CONDITION_KINDS:      # binning per combination of names
                    options.binning = {tuple(new if n == old else n for n in combo): values
                                       for combo, values in options.binning.items()}

        def _remove_objects(self, kind, names):
            for t in list(self.items.values()) + [t for s in STAGES if s != self.stage for t in all_tasks(self.stages[s])]:
                if kind in filters.MAPS_KINDS:                  # a grid keeps its size
                    filters.remove_maps_names(t, kind, names, self.library)
                elif filters.choices(t).get(kind):
                    before = filters.filter_grid(t)
                    filters.choices(t)[kind] = [n for n in filters.choices(t)[kind] if n not in names]
                    filters.regrid_maps(t, before)
                for alias in filters.lists_of_kind(kind)[1:]:       # e.g. particle filters chosen as POI filters
                    if filters.choices(t).get(alias):
                        filters.choices(t)[alias] = [n for n in filters.choices(t)[alias] if n not in names]
                options = getattr(t, "histograms", None)
                if options is not None and kind in filters.CONDITION_KINDS:
                    options.binning = {combo: values for combo, values in options.binning.items()
                                       if not set(combo) & set(names)}

        # ---------------------------------------------------------------------------------------------- run
        def _busy(self):
            return self.worker is not None and self.worker.is_alive()

        def run_stage(self, stage):
            """Run one stage: one Datum job or, with sub-samples, the stage in every sub-sample (here, or on the Slurm
            cluster) and their combination."""
            if self.subsamples.enabled:
                if self.subsamples.where == subsamples.SLURM:
                    self.slurm_action("submit", [stage])
                else:
                    self.run_subsamples([stage])
                return
            self._run_stages([stage])

        def run(self):
            """Run the stage shown."""
            self.run_stage(self.stage)

        def run_all(self):
            """Run the stages that have tasks switched on, in order (one Datum job each; a job starts when the
            previous succeeded); with sub-samples, all of them in every sub-sample (here, or on the Slurm cluster), then
            their combination."""
            present = runnable(self.all_stages())
            if self.subsamples.enabled:
                if self.subsamples.where == subsamples.SLURM:
                    self.slurm_action("submit", present)
                else:
                    self.run_subsamples(present)
                return
            self._run_stages(present)

        # ------------------------------------------------------------------------------------------- sub-samples
        def present_stages(self):
            return runnable(self.all_stages())

        def pthat_models(self):
            """The generators of event processing that produce events in pT-hat bins (the bins are offered only then)."""
            return subsamples.pthat_generators(self.stage_tasks(EVENTS))

        def subsamples_changed(self, dirty=True):
            self.subsample_bar.update_stages()
            if dirty:
                self._changed()

        def _production(self, title, write=True, run=None):
            """Write the files of the sub-samples in <output directory>/<output file stem> (production_directory(),
            RunDatumSubSamples.write_production()), for the stages run (default: all those switched on).
            Returns the production, or None (error shown)."""
            if self._busy():
                return None
            stages = runnable(self.all_stages())
            if not stages:
                messagebox.showerror(title, "The workflow has no task.")
                return None
            self._sync_stages(include_shown=True)
            self._chain_jobs()
            if write and not self._check("Cannot run the sub-samples", run=True, stages=stages):
                return None
            output_dir = self.output_dir.get().strip()
            if not output_dir:
                messagebox.showerror(title, "Enter the output directory.")
                return None
            try:
                production = subsamples.write_production(production_directory(output_dir, self.jobs), self.subsamples,
                                                         sys.modules[__name__], enabled_stages(self.all_stages()),
                                                         self.library, self.templates, self.jobs,
                                                         subsample_files=write, run=run)
            except (ValueError, OSError) as e:
                messagebox.showerror(title, str(e))
                return None
            self.settings["output_dir"] = output_dir
            save_settings(self.settings)
            return production

        def _announce(self, title, production):
            stamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            self.append("\n=== %s (%s) ===\n" % (title, stamp), "command")
            self.append("%d sub-samples (%s), stages %s, %s; files in %s\n" % (
                self.subsamples.count, subsamples.MODE_TITLES[self.subsamples.mode],
                ", ".join(STAGE_TITLES[s] for s in production.stages),
                ("seeds: " + ", ".join(production.seeds)) if production.seeds else
                "no Seed parameter in the tasks (only gRandom differs)", production.directory))

        def run_subsamples(self, run=None):
            """Run the stages run (default: all those switched on) in the sub-samples here (several at once), then
            combine them."""
            if not os.path.exists(DATUM_EXE):
                messagebox.showerror("Run", "%s does not exist: build and install Datum first (BuildDatum.py)." % DATUM_EXE)
                return
            production = self._production("Run sub-samples", run=run)
            if production is None:
                return
            self._announce("Sub-samples", production)
            api = sys.modules[__name__]
            sequences = [(subsamples.directory_name(self.subsamples, k),
                          subsamples.subsample_commands(production, self.subsamples, api, k))
                         for k in range(self.subsamples.njobs())] if production.stages else []
            final = [subsamples.combine_command(production, api)] if production.combines else []
            if not production.combines:
                self.append("Jackknife through stages: the sub-samples run the basic stage; Run Derived or Run BF "
                            "then computes the later stages on every replica and combines them.\n")
            runner = subsamples.ParallelRunner(sequences, self.subsamples.parallel, job_environment(), self.queue.put,
                                               final)
            self._start_runner(runner)

        def combine_subsamples(self):
            """Combine the sub-samples of the output directory (run elsewhere, e.g. on a cluster)."""
            if not os.path.exists(DATUM_EXE):
                messagebox.showerror("Combine", "%s does not exist: build and install Datum first (BuildDatum.py)." % DATUM_EXE)
                return
            production = self._production("Combine", write=False)
            if production is None:
                return
            self._announce("Combining the sub-samples", production)
            runner = subsamples.ParallelRunner([], 1, job_environment(), self.queue.put,
                                               [subsamples.combine_command(production, sys.modules[__name__])])
            self._start_runner(runner)

        def slurm_action(self, kind, run=None):
            """Submit the sub-samples to the Slurm cluster (the stages run, default: all those switched on), show their
            status, or fetch their outputs."""
            if kind != "submit" and not self.subsamples.slurm.host.strip():
                messagebox.showerror("Slurm", "Enter the login host of the cluster (Slurm\u2026).")
                return
            production = self._production("Slurm", write=(kind == "submit"), run=run)
            if production is None:
                return
            if kind == "submit" and not production.stages:
                self.append("The sub-samples run the basic stage only (%s): the later stages are computed when they "
                            "are combined. Fetch the outputs, then Combine.\n" % subsamples.MODE_TITLES[self.subsamples.mode])
                return
            if kind == "submit":
                self._announce("Sub-samples on %s" % self.subsamples.slurm.host, production)
                self.append("sbatch script: %s\n" % production.sbatch)
                commands = subsamples.submit_commands(production, self.subsamples)
            elif kind == "status":
                commands = subsamples.status_commands(production, self.subsamples)
            else:
                commands = subsamples.fetch_commands(production, self.subsamples)
            runner = subsamples.ParallelRunner([("", commands)], 1, job_environment(), self.queue.put)
            self._start_runner(runner, {"submit": "array submitted", "status": "status shown",
                                        "fetch": "outputs fetched (Combine to combine them)"}[kind])

        def _start_runner(self, runner, success=None):
            self.kill_requested = False
            self.dropped_lines = 0
            self.start_time = time.time()
            self._set_run_buttons(tk.DISABLED)
            self.kill_button.configure(state=tk.NORMAL)
            self.runner = runner

            def work():
                ok, message = runner.run()
                self.runner = None
                self.queue.put(("done", "job", ok, success if ok and success else message))
            self.worker = threading.Thread(target=work, daemon=True)
            self.worker.start()

        def _run_stages(self, stages):
            if self._busy():
                return
            if not os.path.exists(DATUM_EXE):
                messagebox.showerror("Run", "%s does not exist: build and install Datum first (BuildDatum.py)." % DATUM_EXE)
                return
            if not stages or stages[0] not in runnable(self.all_stages()):
                messagebox.showerror("Run", "The stage %s has no task to run." % STAGE_TAB_TITLES[stages[0] if stages
                                                                                                else self.stage])
                return
            if not self._check("Cannot run " + ", ".join(STAGE_TITLES[s] for s in stages), run=True, stages=stages):
                return
            output_dir = self.output_dir.get().strip()
            if not output_dir:
                messagebox.showerror("Run", "Enter the output directory.")
                return
            try:
                os.makedirs(output_dir, exist_ok=True)
                if self.saved_path and not self.dirty:
                    path = self.saved_path
                    names = {s: run_root_name(self.stage_tasks(s), self.library, self.templates, s) for s in stages}
                else:
                    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
                    fd, path = tempfile.mkstemp(prefix="RunDatum_%s_" % stamp, suffix=".xml")
                    os.close(fd)
                    names = write_stages(path, self.all_stages(), self.library, self.templates, self.jobs,
                                         [self.subsamples.to_element()])
            except OSError as e:
                messagebox.showerror("Run", str(e))
                return
            self.settings["output_dir"] = output_dir
            save_settings(self.settings)
            stamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            self.append("\n=== Datum job%s %s (%s) ===\n" % ("s" if len(stages) > 1 else "",
                                                          ", ".join(STAGE_TITLES[s] for s in stages), stamp), "command")
            if path != self.saved_path:
                self.append("Workflow not saved since the last change: running the temporary file %s\n" % path)
            self._start([("Running Datum: %s" % STAGE_TITLES[s], run_command(path, names[s], output_dir), output_dir)
                         for s in stages], "job")

        def generate_templates(self, force=False):
            if self._busy():
                return
            if not os.path.exists(DATUM_EXE):
                self.status.set("bin/Datum not found: build Datum first. Available tasks come from %s" % TEMPLATES_DIR)
                return
            if not force and not templates_outdated():
                return
            os.makedirs(TEMPLATES_DIR, exist_ok=True)
            try:
                prepare_template_staging()
            except OSError as e:
                self.status.set("Cannot prepare %s: %s" % (TEMPLATES_STAGING, e))
                return
            self.append("\n=== Task templates (bin/Datum or the libraries changed) ===\n", "command")
            self._start([("Writing the task templates", template_command(), DATUM_DIR),
                         ("Writing the function catalog", catalog_command(), DATUM_DIR)], "templates")

        def _start(self, commands, kind):
            self.kill_requested = False
            self.dropped_lines = 0
            self.start_time = time.time()
            self._set_run_buttons(tk.DISABLED)
            self.kill_button.configure(state=tk.NORMAL)
            env = job_environment()
            self.worker = threading.Thread(target=self._run_commands, args=(commands, env, kind), daemon=True)
            self.worker.start()

        def _run_commands(self, commands, env, kind):
            for description, cmd, cwd in commands:
                if self.kill_requested:                 # Kill between two commands
                    self.queue.put(("done", kind, False, "killed by the user"))
                    return
                self.queue.put(("status", description + "\u2026"))
                self.queue.put(("text", "$ %s\n" % shell_text(cmd), "command"))
                try:
                    self.process = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE,
                                                    stderr=subprocess.STDOUT, text=True, bufsize=1,
                                                    errors="replace", start_new_session=True)
                except OSError as e:
                    self.queue.put(("done", kind, False, "cannot run %s: %s" % (cmd[0], e)))
                    return
                if self.kill_requested:                 # Kill while the process was starting
                    self._signal(self.process, signal.SIGKILL)
                for line in self.process.stdout:
                    self.queue.put(("line", line))
                code = self.process.wait()
                self.process = None
                if self.kill_requested:
                    self.queue.put(("done", kind, False, "killed by the user"))
                    return
                if code != 0:
                    self.queue.put(("done", kind, False, "%s failed (exit code %d)" % (description.lower(), code)))
                    return
            self.queue.put(("done", kind, True, "job completed" if kind == "job" else "templates written"))

        @staticmethod
        def _signal(process, sig):
            """Send a signal to a process and its group (its children: start_new_session)."""
            try:
                os.killpg(process.pid, sig)
            except (OSError, AttributeError):
                try:
                    process.send_signal(sig)
                except OSError:
                    pass

        def kill(self):
            """Stop the running job: SIGTERM to its process group, SIGKILL 3 s later if it is still there. The output
            still queued is not shown (a verbose job can have printed far more than the log could display yet), so
            that the end of the job shows at once."""
            if str(self.kill_button.cget("state")) == "disabled":
                return
            self.kill_requested = True
            self._discard_output()
            self.append("=== Kill requested ===\n", "warning")
            runner = self.runner
            if runner is not None:
                runner.kill(signal.SIGTERM)
                self.status.set("Killing the jobs\u2026")
                self.root.after(3000, lambda: runner.kill(signal.SIGKILL))
                return
            process = self.process
            self.status.set("Killing the job\u2026")
            if process and process.poll() is None:
                self._signal(process, signal.SIGTERM)

                def force():
                    if process.poll() is None:
                        self._signal(process, signal.SIGKILL)
                self.root.after(3000, force)

        def _discard_output(self):
            """Drop the lines of output waiting in the queue (the other messages are kept, in order)."""
            kept = []
            try:
                while True:
                    item = self.queue.get_nowait()
                    if item[0] == "line":
                        self.dropped_lines += 1
                    else:
                        kept.append(item)
            except queue.Empty:
                pass
            for item in kept:
                self.queue.put(item)

        def _poll_queue(self):
            lines = []
            try:
                while True:
                    item = self.queue.get_nowait()
                    if item[0] == "line":
                        if self.kill_requested:           # output of a killed job: not shown
                            self.dropped_lines += 1
                            continue
                        lines.append(item[1])
                        if len(lines) >= 2000:
                            break
                        continue
                    self._flush(lines)
                    lines = []
                    if item[0] == "text":
                        self.append(item[1], item[2])
                    elif item[0] == "status":
                        self.status.set(item[1])
                    elif item[0] == "done":
                        self._finished(*item[1:])
            except queue.Empty:
                pass
            self._flush(lines)
            self.root.after(50, self._poll_queue)

        MAX_LOG_LINES = 100000      # older lines are removed from the log window (Save log saves what is shown)

        def _flush(self, lines):
            if not lines:
                return
            self.output.configure(state=tk.NORMAL)
            # consecutive lines of the same tag in one insert: much faster for verbose jobs
            run, tag = [], None
            for line in lines:
                t = self.line_tag(line)
                if run and t != tag:
                    self.output.insert(tk.END, "".join(run), tag)
                    run = []
                run.append(line)
                tag = t
            if run:
                self.output.insert(tk.END, "".join(run), tag)
            excess = int(self.output.index("end-1c").split(".")[0]) - self.MAX_LOG_LINES
            if excess > 0:
                self.output.delete("1.0", "%d.0" % (excess + 1))
            self.output.configure(state=tk.DISABLED)
            if self.autoscroll.get():
                self.output.see(tk.END)

        def _finished(self, kind, ok, message):
            if self.dropped_lines:
                self.append("(%d lines of output after the kill not shown)\n" % self.dropped_lines, "warning")
                self.dropped_lines = 0
            elapsed = time.time() - (self.start_time or time.time())
            text = "%s (%dm%02ds)" % (message[0].upper() + message[1:], elapsed // 60, elapsed % 60)
            self.append("=== %s ===\n" % text, "success" if ok else "failure")
            self.status.set(text)
            self.kill_button.configure(state=tk.DISABLED)
            self._set_run_buttons(tk.NORMAL)
            if kind == "templates":
                if ok:
                    try:
                        removed = install_templates()
                        if removed is None:
                            self.append("bin/Datum wrote no template: the previous templates are kept.\n", "failure")
                        else:
                            if removed:
                                self.append("Not in the last build (removed from the available tasks): %s\n"
                                            % ", ".join(removed), "warning")
                            with open(TEMPLATES_STAMP, "w") as f:
                                f.write(datetime.datetime.now().isoformat() + "\n")
                    except OSError as e:
                        self.append("Cannot update %s: %s\n" % (TEMPLATES_DIR, e), "failure")
                self.reload_templates()

        def reload_templates(self):
            filters.set_function_catalog(None)           # read again (written with the templates)
            if self.filters_panel is not None:
                self.filters_panel.refresh()
            self.templates = load_templates()
            self._fill_available()
            if not self.templates:
                self.status.set("No task templates in %s: build Datum, then click Refresh." % TEMPLATES_DIR)
            else:
                self.status.set("%d task classes available." % len(self.templates))
            for task in [t for s in STAGES if s != self.stage for t in all_tasks(self.stages[s])]:
                task.known = task.cls in self.templates or task.cls == WRAPPER_CLASS
            for item, task in self.items.items():      # tasks of the workflow whose class appeared or disappeared
                known = task.cls in self.templates or task.cls == WRAPPER_CLASS
                if known != task.known:
                    task.known = known
                    self.tree.item(item, tags=() if known else ("unknown",))

        def _startup(self, initial_file):
            self.reload_templates()
            if initial_file:
                self.load_workflow(initial_file)
            if templates_outdated():
                self.generate_templates()
            elif not os.path.exists(DATUM_EXE) and not self.templates:
                self.append("bin/Datum was not found: build Datum with BuildDatum.py, then click Refresh.\n", "warning")

        def exit(self):
            if self._busy():
                if not messagebox.askyesno("Exit", "A job is running. Kill it and exit?"):
                    return
                self.kill()
            elif self.dirty and self._has_tasks():
                answer = messagebox.askyesnocancel("Exit", "Save the changes made to the workflow before exiting?")
                if answer is None or (answer and not self.save_workflow()):
                    return
            self.settings["output_dir"] = self.output_dir.get().strip() or self.settings["output_dir"]
            self.settings["geometry"] = self.root.winfo_geometry()
            save_settings(self.settings)
            self.root.destroy()

    root = tk.Tk()
    app = RunDatumApp(root)
    if hook:
        hook(app, root)
    root.mainloop()


# ------------------------------------------------------------------------------------------------------------------
# Command line
# ------------------------------------------------------------------------------------------------------------------

def production_directory(output_dir, jobs):
    """Directory of the sub-samples (and pT-hat bins) of a workflow: <output dir>/<output file of event processing
    without its extension> (that of the first stage with an output file; WRAPPER_NAME by default), so the folders of
    the sub-runs of different outputs do not mix. jobs: the files of the job of each stage."""
    output = next((jobs[s].get("OUTPUT_FILE", "").strip() for s in STAGES
                   if jobs.get(s) and jobs[s].get("OUTPUT_FILE", "").strip()), "")
    name = os.path.splitext(os.path.basename(output))[0] if output else ""
    return os.path.join(output_dir, name or WRAPPER_NAME)


def subsamples_main(args):
    """--subsamples FILE [DIR]: write the files of the sub-samples of the workflow FILE in DIR (by default the output
    directory of the settings) and print the commands that run them (with Slurm, the sbatch script to submit);
    --combine FILE [DIR]: combine the sub-samples of DIR (run here, or elsewhere and copied there)."""
    if len(args) < 2:
        print("Usage: RunDatum.py %s workflow.xml [output directory]" % args[0], file=sys.stderr)
        return 2
    templates = load_templates()
    try:
        stages, library, jobs, warnings = load_stages_with_filters(args[1], templates)
    except (ValueError, OSError) as e:
        print(e, file=sys.stderr)
        return 1
    settings = subsamples.read_settings(args[1])
    directory = production_directory(args[2] if len(args) > 2 else load_settings()["output_dir"], jobs)
    api = sys.modules[__name__]
    try:
        production = subsamples.write_production(directory, settings, api, stages, library, templates, jobs,
                                                 subsample_files=(args[0] == "--subsamples"))
    except (ValueError, OSError) as e:
        print(e, file=sys.stderr)
        return 1
    if args[0] == "--subsamples":
        print("%d sub-samples (%s) in %s" % (settings.count, subsamples.MODE_TITLES[settings.mode], directory))
        if production.sbatch:
            print("Slurm: copy %s/*.xml and %s to %s on the cluster, then: sbatch %s"
                  % (production.directory, subsamples.SBATCH_FILE, settings.slurm.directory, subsamples.SBATCH_FILE))
        else:
            for k in range(settings.njobs()):
                for _, cmd, cwd in subsamples.subsample_commands(production, settings, api, k):
                    print("(cd %s && %s)" % (shell_text([cwd]), shell_text(cmd)))
        print("Then combine with: %s" % shell_text(subsamples.combine_command(production, api)[1]))
        return 0
    _, cmd, cwd = subsamples.combine_command(production, api)
    print("$ " + shell_text(cmd))
    return subprocess.call(cmd, cwd=cwd, env=job_environment())


def main(args=None):
    args = sys.argv[1:] if args is None else args
    if "-h" in args or "--help" in args:
        print(__doc__)
        return 0
    if args and args[0] in ("--subsamples", "--combine"):
        return subsamples_main(args)
    if args and args[0] in ("--check", "--print-command"):
        if len(args) < 2:
            print("Usage: RunDatum.py %s workflow.xml" % args[0], file=sys.stderr)
            return 2
        templates = load_templates()
        try:
            stages, library, jobs, warnings = load_stages_with_filters(args[1], templates)
        except (ValueError, OSError) as e:
            print(e, file=sys.stderr)
            return 1
        if args[0] == "--print-command":
            for stage in STAGES:
                if stages.get(stage):
                    print(shell_text(run_command(args[1], run_root_name(stages[stage], library, templates, stage),
                                                 load_settings()["output_dir"])))
            return 0
        for w in warnings:
            print("warning: " + w)
        errors, count = [], 0
        for stage in STAGES:
            tasks = stages.get(stage)
            if not tasks:
                continue
            count += len(list(all_tasks(tasks)))
            library.job = jobs[stage]
            errors += ["%s: %s" % (STAGE_TITLES[stage], e) for e in check_workflow(tasks, stage)
                       + filters.check_choices(tasks, library, templates) + filters.check_job(tasks, library, templates)]
        errors += check_sources(stages)
        for e in errors:
            print("error: " + e)
        print("%d task(s), %d warning(s), %d error(s)" % (count, len(warnings), len(errors)))
        return 1 if errors else 0
    try:
        import tkinter  # noqa: F401
    except ImportError:
        print("RunDatum.py needs tkinter (macOS with Homebrew Python: brew install python-tk; "
              "Debian/Ubuntu: apt install python3-tk).", file=sys.stderr)
        return 1
    try:
        import faulthandler      # a crash of Tk itself leaves the Python stack in <Datum>/.RunDatum.crash.log
        faulthandler.enable(open(os.path.join(DATUM_DIR, ".RunDatum.crash.log"), "w"))
    except OSError:
        pass
    run_gui(args[0] if args else None)
    return 0


if __name__ == "__main__":
    sys.exit(main())
